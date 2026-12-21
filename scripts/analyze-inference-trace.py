"""Attribute CUDA work to fixed Alfred NVTX phases by launch correlation, not GPU wall time."""
import argparse
import collections
import json
import sqlite3
from pathlib import Path

PHASES = {'alfred.model_load', 'alfred.prefill', 'alfred.decode'}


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
        stats = phase['api'][strings.get(api['nameId'], 'unknown')]
        stats[0] += 1; stats[1] += api['end'] - api['start']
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
    if 'CUPTI_ACTIVITY_KIND_MEMCPY' in tables:
        for copy in connection.execute('SELECT start,end,globalPid,correlationId,bytes,copyKind FROM CUPTI_ACTIVITY_KIND_MEMCPY'):
            phase = correlations.get((copy['globalPid'], copy['correlationId']))
            if phase is None:
                unmatched['copy_events'] += 1; continue
            stats = phase['copies'][str(copy['copyKind'])]
            stats[0] += 1; stats[1] += copy['end'] - copy['start']; stats[2] += copy['bytes']
    result = []
    for phase in phases:
        result.append(dict(phase=phase['phase'], cpu_range_ns=phase['end_ns']-phase['start_ns'],
            graphs=dict(instances=phase['graphs'][0],gpu_duration_sum_ns=phase['graphs'][1]),
            flash_attention_kernel_observed=True if any('flash_attn' in name and stats[1]>0
                for name,stats in phase['kernels'].items()) else None,
            cuda_api={k:dict(calls=v[0], host_duration_ns=v[1]) for k,v in phase['api'].items()},
            kernels={k:dict(instances=v[0], gpu_duration_sum_ns=v[1]) for k,v in phase['kernels'].items()},
            copies={k:dict(events=v[0], gpu_duration_sum_ns=v[1], bytes=v[2]) for k,v in phase['copies'].items()}))
    return dict(schema=1, attribution='same-thread CUDA runtime launch correlation within fixed NVTX range',
        phases=result, unattributed=dict(unmatched), limitations=[
            'GPU activities are attributed by launch correlation even when execution crosses a CPU phase boundary.',
            'GPU duration sums can overlap and are not wall-clock latency or PCIe bandwidth.',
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
    args.output.write_text(json.dumps(report, indent=2)+'\n', encoding='utf8')
    print(json.dumps({'ranges':len(report['phases']), 'unattributed':report['unattributed']}))


if __name__ == '__main__': main()
