"""Measure actual repeated loads, never confuse an HTTP estimate hit with allocation."""
import argparse
import json
import tempfile
import time
from pathlib import Path
from advanced_inference_validation import Experiment, fixture, sha256

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('server', type=Path)
p.add_argument('gguf', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--backend', choices=['cpu', 'cuda'], default='cuda')
p.add_argument('--context', type=int, default=4096)
p.add_argument('--ubatch', type=int, default=256)
p.add_argument('--samples', type=int, default=5)
args = p.parse_args()
if args.output.exists() or args.samples < 1:
    p.error('Use a new output and positive sample count')
args.server, args.gguf = args.server.resolve(strict=True), args.gguf.resolve(strict=True)
args.profile, args.gpu_layers = 'auto', -1 if args.backend == 'cuda' else 0
args.batch, args.threads, args.threads_batch, args.flash_attn = 512, 0, 0, -1
args.cache_k = args.cache_v = 'f16'
args.timeout, args.max_tokens, args.thinking, args.reasoning_effort = 240, 512, 'off', 'none'
report = dict(binary_sha256=sha256(args.server), gguf_sha256=sha256(args.gguf),
              model=args.gguf.name, context=args.context, ubatch=args.ubatch, loads=[])
def save():
    args.output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf8')
with tempfile.TemporaryDirectory(prefix='alfred-placement-') as root:
    s = Experiment(args, Path(root)/'server', 'placement')
    try:
        fresh = s.start(args.context, plan_only=True)
        report['fresh_estimate'] = fresh
        for sample in range(args.samples + 1):
            start = time.perf_counter()
            s.api(s.route + '/load', {})
            elapsed = (time.perf_counter() - start) * 1000
            plan = s.api(s.route + '/plan')
            assert plan['allocation_verified'] and plan['allocated_context_length'] >= args.context
            assert plan['effective']['n_ubatch'] == args.ubatch
            row = dict(warmup=sample == 0, client_load_ms=elapsed, plan=plan)
            report['loads'].append(row)
            if sample in (0, args.samples):
                s.context, s.native_options = plan['allocated_context_length'], {}
                caps = s.api('/v1/models/' + s.model_id)['alfred']['capabilities']['controls']
                if caps.get('enable_thinking', {}).get('supported'):
                    s.native_options = dict(enable_thinking=False)
                elif caps.get('reasoning_effort', {}).get('supported'):
                    s.native_options = dict(reasoning_effort='none')
                prompt, expected = fixture(50, 'retrieval')
                result = s.generate(prompt, expected, s.count(prompt))
                row['quality'] = result['quality']
                row['protocol_status'] = result['protocol_status']
                assert result['protocol_status'] == 'PASS' and result['quality']['status'] == 'PASS'
            row['resources_loaded'] = s.api('/api/v1/system/resources')
            s.api(s.route + '/unload', {})
            row['resources_unloaded'] = s.api('/api/v1/system/resources')
            save()
        hits = [r for r in report['loads'] if r['plan']['placement_cache']['hit']]
        assert hits, 'No revalidated placement reached a real allocation'
        assert all(r['plan']['planning_metrics']['fit_calls'] == 0 and
                   r['plan']['planning_metrics']['measure_calls'] == 1 for r in hits)
        report['status'] = 'PASS'
    finally:
        save()
        s.stop()
print(report.get('status', 'FAIL'), 'loads', len(report['loads']))
