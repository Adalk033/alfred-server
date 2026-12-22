"""Reconcile immutable capacity banks after interruption; never edits or promotes source evidence."""
import argparse
import json
import statistics
from datetime import datetime, timezone
from pathlib import Path
from advanced_inference_validation import atomic_write_evidence, sha256


def summarize(sources, contexts):
    if not contexts or contexts != sorted(set(contexts)) or any(c not in (32768, 65536, 98304, 131072) for c in contexts):
        raise ValueError('Increasing supported context windows required')
    report = dict(schema=1, status='PARTIAL', iteration_status='PARTIAL', promotion=False,
                  cold_scope='fresh credential and zero prefix cache; model loaded; OS file cache not flushed', windows=[], sources=[],
                  limitations=['Five cold samples describe a fixed 16384-token input, not the full window.',
                               'High occupancy has one independent quality probe, not general quality certification.',
                               'Resumed probes have separate allocations; their timings are never pooled.',
                               'Context quality across Auto placements does not validate a single configuration for Registry.',
                               'An interrupted raw bank remains interrupted; no raw evidence is rewritten.'])
    identity = None
    reference_prompt = None
    windows = {c: dict(context=c, cold_samples=[], fixed_held_out=[], high_occupancy=[], failures=[]) for c in contexts}
    for path, data in sources:
        runtime = data['runtime_identity']
        current = (data['binary_sha256'], data['model_identity']['sha256'],
                   runtime['source_revision'], runtime['llama_commit'], runtime['backend'],
                   data['model_identity']['metadata']['template_sha256'])
        if runtime['binary_sha256'] != current[0]:
            raise ValueError('Runtime/bank executable identity mismatch')
        if identity is None:
            identity = current
            report['identity'] = dict(binary_sha256=current[0], model_sha256=current[1],
                compiled_source=current[2], llama_commit=current[3], backend=current[4], template_sha256=current[5])
        if identity != current:
            raise ValueError('Cannot reconcile different runtime, model or template identities')
        ctx = data['context']
        if ctx not in windows:
            raise ValueError('Unexpected context')
        if data['plan']['allocated_context_length'] != ctx:
            raise ValueError('Allocated window changed')
        params = data['parameters']
        expected = dict(profile='auto', gpu_layers=-1, batch=512, ubatch=128, cache_k='f16',
                        cache_v='f16', threads=12, threads_batch=8, flash=-1,
                        offload_threshold='native', op_offload='native')
        if params != expected or (data['seed'], data['temperature'], data['generation_budget'],
                data['requested_reasoning'], data['requested_thinking'], data['structured']) != (1234, 0, 512, 'low', 'on', True):
            raise ValueError('Capacity controls changed')
        source = dict(path=str(path), sha256=sha256(path) if path.is_file() else None,
                      raw_status=data['status'], context=ctx, effective=data['plan']['effective'],
                      allocated_memory=data['plan']['allocated_memory'])
        report['sources'].append(source)
        window = windows[ctx]
        rows = [r for case in data['cases'] for r in case['runs']]
        measurements = [r for r in rows if r['stage'] == 'measurement']
        if measurements and len(measurements) != 5:
            raise ValueError('Interrupted or wrong cold sample count; cannot pool partial cohorts')
        if measurements and len([r for r in rows if r['stage'] == 'warmup']) != 1:
            raise ValueError('Exactly one recorded warmup required for a cold cohort')
        if measurements and window['cold_samples']:
            raise ValueError('Ambiguous duplicate cold cohort')
        if measurements:
            window['cold_source'] = str(path)
        for row in rows:
            if row.get('protocol') == 'RUNNING' and row['stage'] == 'held_out' and data['status'] == 'in_progress':
                source['interrupted_held_out'] = True
                continue
            good = (row.get('quality') == row.get('protocol') == 'PASS' and
                    row.get('finish_reason') == 'stop' and row.get('exact_values') is True)
            if not good:
                window['failures'].append(dict(source=str(path), stage=row['stage']))
                continue
            if row['timings']['cached_n'] != 0:
                raise ValueError('Cold/held-out request reused cached input')
            tokens = row['native_preflight']['prompt_tokens']
            if tokens + 512 > ctx:
                raise ValueError('Input exceeds allocated budget')
            if row['stage'] == 'measurement':
                if tokens != 16384:
                    raise ValueError('Fixed input token count changed')
                if reference_prompt is None:
                    reference_prompt = row['prompt_sha256']
                if row['prompt_sha256'] != reference_prompt:
                    raise ValueError('Fixed input prompt changed across contexts')
                window['cold_samples'].append(dict(prompt_tokens=tokens, timings=row['timings']))
            elif row['stage'] == 'held_out':
                key = 'fixed_held_out' if tokens == 16384 else 'high_occupancy'
                if key == 'high_occupancy' and tokens != ctx // 2:
                    raise ValueError('Unexpected high occupancy input')
                window[key].append(dict(source=str(path), prompt_tokens=tokens, prompt_sha256=row['prompt_sha256']))
        if data['status'] not in ('PASS', 'in_progress'):
            window['failures'].append(dict(source=str(path), raw_status=data['status']))
    for window in windows.values():
        cold = window.pop('cold_samples')
        window['cold_sample_count'] = len(cold)
        if cold:
            cold_effective = next(s['effective'] for s in report['sources'] if s['path'] == window['cold_source'])
            for probe in window['fixed_held_out']:
                held_effective = next(s['effective'] for s in report['sources'] if s['path'] == probe['source'])
                probe['effective_matches_cold'] = cold_effective == held_effective
            window['configuration_matched_held_out'] = any(p['effective_matches_cold'] for p in window['fixed_held_out'])
            window['fixed_prompt_sha256'] = reference_prompt
            window['medians'] = {k: statistics.median(r['timings'][k] for r in cold)
                for k in ('prompt_per_second', 'predicted_per_second', 'first_token_ms')}
            window['completion_tokens'] = sorted({r['timings']['predicted_n'] for r in cold})
        passed = (len(cold) == 5 and window['fixed_held_out'] and
                  (window['context'] == 32768 or window['high_occupancy']))
        window['status'] = 'FAILED' if window['failures'] else 'PASS' if passed else 'PARTIAL'
        report['windows'].append(window)
    if any(w['status'] == 'FAILED' for w in report['windows']):
        report['status'] = 'STOPPED_AT_FAILED_GATE'
    elif all(w['status'] == 'PASS' for w in report['windows']):
        report['status'] = 'COMPLETE_NOT_PROMOTED'
    return report


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--bank', type=Path, action='append', required=True)
    p.add_argument('--output', type=Path, required=True)
    p.add_argument('--contexts', type=int, nargs='+', default=[32768, 65536, 98304, 131072])
    a = p.parse_args()
    if a.output.exists() or len({p.resolve() for p in a.bank}) != len(a.bank):
        p.error('New output and distinct input banks required')
    result = summarize([(path, json.loads(path.read_text(encoding='utf8'))) for path in a.bank], a.contexts)
    result['reconciliation_harness_sha256'] = sha256(Path(__file__))
    result['generated_at_utc'] = datetime.now(timezone.utc).isoformat()
    atomic_write_evidence(a.output, result)
    print(result['status'])


if __name__ == '__main__':
    main()
