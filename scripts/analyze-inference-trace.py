"""Attribute CUDA work to fixed Alfred NVTX phases by launch correlation, not GPU wall time."""
import argparse
import collections
import hashlib
import json
import sqlite3
from pathlib import Path

PHASES = {'alfred.model_load', 'alfred.prefill', 'alfred.decode'}
SYNC_APIS = ('cudaStreamSynchronize', 'cudaEventSynchronize', 'cudaDeviceSynchronize', 'cudaThreadSynchronize')


def interval_union_ns(intervals):
    """Elapsed coverage of a set of intervals, without counting overlaps twice."""
    total = 0
    previous_end = None
    for start, end in sorted(intervals):
        if end < start:
            raise ValueError('Trace interval ends before it starts')
        if previous_end is None:
            total += end - start
        elif end > previous_end:
            total += end - max(start, previous_end)
        previous_end = max(end, previous_end) if previous_end is not None else end
    return total


def analyze(connection):
    connection.row_factory = sqlite3.Row
    tables = {row[0] for row in connection.execute("SELECT name FROM sqlite_master WHERE type='table'")}
    required = {'NVTX_EVENTS', 'StringIds', 'CUPTI_ACTIVITY_KIND_RUNTIME'}
    if not required <= tables:
        raise ValueError('Trace lacks required NVTX/CUDA runtime tables')
    strings = dict(connection.execute('SELECT id,value FROM StringIds'))
    phases = []
    for event in connection.execute('SELECT start,end,text,textId,globalTid FROM NVTX_EVENTS ORDER BY start'):
        name = event['text'] or strings.get(event['textId'])
        if name in PHASES and event['end'] is not None and event['globalTid'] is not None:
            phases.append(dict(phase=name, start_ns=event['start'], end_ns=event['end'],
                thread=event['globalTid'], api=collections.defaultdict(lambda: [0, 0]),
                host_api_intervals=[], host_sync_intervals=[], kernel_intervals=[], copy_intervals=[],
                graphs=[0, 0],
                kernels=collections.defaultdict(lambda: [0, 0]), copies=collections.defaultdict(lambda: [0, 0, 0])))
    if not phases:
        raise ValueError('No fixed Alfred phase ranges: cannot infer decode from a global trace')
    correlations = {}
    for api in connection.execute('SELECT start,end,globalTid,correlationId,nameId FROM CUPTI_ACTIVITY_KIND_RUNTIME'):
        matches = [p for p in phases if p['thread'] == api['globalTid'] and p['start_ns'] <= api['start'] < p['end_ns']]
        if not matches:
            continue
        phase = min(matches, key=lambda p: p['end_ns'] - p['start_ns'])
        api_name = strings.get(api['nameId'], 'unknown')
        stats = phase['api'][api_name]
        stats[0] += 1; stats[1] += api['end'] - api['start']
        interval = (api['start'], min(api['end'], phase['end_ns']))
        phase['host_api_intervals'].append(interval)
        if api_name.startswith(SYNC_APIS):
            phase['host_sync_intervals'].append(interval)
        # Nsight Systems globalTid has its process key above the low 24 thread bits.
        key = (api['globalTid'] & ~0xffffff, api['correlationId'])
        if api['correlationId'] is not None:
            correlations[key] = phase
    unmatched = collections.Counter()
    if 'CUPTI_ACTIVITY_KIND_GRAPH_TRACE' in tables:
        for graph in connection.execute('SELECT start,end,globalPid,correlationId FROM CUPTI_ACTIVITY_KIND_GRAPH_TRACE'):
            phase = correlations.get((graph['globalPid'], graph['correlationId']))
            if phase is None:
                unmatched['graph_events'] += 1; continue
            phase['graphs'][0] += 1
            phase['graphs'][1] += graph['end'] - graph['start']
    if 'CUPTI_ACTIVITY_KIND_KERNEL' in tables:
        for kernel in connection.execute('SELECT start,end,globalPid,correlationId,demangledName FROM CUPTI_ACTIVITY_KIND_KERNEL'):
            phase = correlations.get((kernel['globalPid'], kernel['correlationId']))
            if phase is None:
                unmatched['kernel_events'] += 1; continue
            stats = phase['kernels'][strings.get(kernel['demangledName'], 'unknown')]
            stats[0] += 1; stats[1] += kernel['end'] - kernel['start']
            phase['kernel_intervals'].append((kernel['start'], kernel['end']))
    if 'CUPTI_ACTIVITY_KIND_MEMCPY' in tables:
        for copy in connection.execute('SELECT start,end,globalPid,correlationId,bytes,copyKind FROM CUPTI_ACTIVITY_KIND_MEMCPY'):
            phase = correlations.get((copy['globalPid'], copy['correlationId']))
            if phase is None:
                unmatched['copy_events'] += 1; continue
            stats = phase['copies'][str(copy['copyKind'])]
            stats[0] += 1; stats[1] += copy['end'] - copy['start']; stats[2] += copy['bytes']
            phase['copy_intervals'].append((copy['start'], copy['end']))
    result = []
    for phase in phases:
        host_union = interval_union_ns(phase['host_api_intervals'])
        result.append(dict(phase=phase['phase'], cpu_range_ns=phase['end_ns']-phase['start_ns'],
            timeline_coverage=dict(
                host_cuda_api_union_ns=host_union,
                host_synchronization_api_union_ns=interval_union_ns(phase['host_sync_intervals']),
                host_range_outside_cuda_api_ns=phase['end_ns']-phase['start_ns']-host_union,
                attributed_kernel_gpu_union_ns=interval_union_ns(phase['kernel_intervals']),
                attributed_copy_gpu_union_ns=interval_union_ns(phase['copy_intervals']),
                attributed_kernel_or_copy_gpu_union_ns=interval_union_ns(phase['kernel_intervals']+phase['copy_intervals'])),
            graphs=dict(instances=phase['graphs'][0],gpu_duration_sum_ns=phase['graphs'][1]),
            flash_attention_kernel_observed=True if any('flash_attn' in name and stats[1]>0
                for name,stats in phase['kernels'].items()) else None,
            cuda_api={k:dict(calls=v[0], host_duration_ns=v[1]) for k,v in phase['api'].items()},
            kernels={k:dict(instances=v[0], gpu_duration_sum_ns=v[1]) for k,v in phase['kernels'].items()},
            copies={k:dict(events=v[0], gpu_duration_sum_ns=v[1], bytes=v[2]) for k,v in phase['copies'].items()}))
    return dict(schema=2, attribution='same-thread CUDA runtime launch correlation within fixed NVTX range',
        phases=result, unattributed=dict(unmatched), limitations=[
            'GPU activities are attributed by launch correlation even when execution crosses a CPU phase boundary.',
            'GPU duration sums can overlap and are not wall-clock latency or PCIe bandwidth.',
            'Host API coverage is clipped to its NVTX range. Time outside APIs is not CPU busy or CPU-exclusive time.',
            'Synchronization API duration includes host/driver execution and waiting; it is not pure GPU wait time.',
            'GPU interval unions include correlated work beyond the host range and are not device utilization or decode percentages.',
            'Graph ranges and their node activities overlap: never add graph duration to kernel/copy duration.',
            'Graph-level capture omits internal kernels/copies; use node capture for their breakdown.',
            'Uncorrelated work, other worker threads and unsupported graph correlations remain unattributed.',
            'Flash Attention observation is true only for a correlated executed CUDA kernel; absence remains unknown.',
            'Profiling overhead prevents using this artifact as an uninstrumented performance benchmark.'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('sqlite', type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    if args.output.exists(): parser.error('Use a new output file')
    with sqlite3.connect(args.sqlite.resolve().as_uri()+'?mode=ro', uri=True) as db:
        report = analyze(db)
    def digest(path):
        with path.open('rb') as file:
            return hashlib.file_digest(file, 'sha256').hexdigest()
    report['trace_sqlite_sha256'] = digest(args.sqlite)
    report['analyzer_sha256'] = digest(Path(__file__))
    args.output.write_text(json.dumps(report, indent=2)+'\n', encoding='utf8')
    print(json.dumps({'ranges':len(report['phases']), 'unattributed':report['unattributed']}))


if __name__ == '__main__': main()
