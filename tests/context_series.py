"""Isolated CUDA context probes. Never start a second benchmark concurrently."""
import argparse
import hashlib
import os
import json
import subprocess
import tempfile
from pathlib import Path
from advanced_inference_validation import Experiment, fixture, sha256, build_counted_fixture

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('server', type=Path)
p.add_argument('gguf', type=Path)
p.add_argument('output', type=Path)
p.add_argument('--contexts', type=int, nargs='+', required=True)
p.add_argument('--fill', type=float, nargs='+', default=[0])
p.add_argument('--cache', default='f16')
p.add_argument('--layers', type=int, default=-1)
p.add_argument('--ubatch', type=int, default=256, choices=range(1,513),metavar='1..512')
p.add_argument('--samples', type=int, default=3)
p.add_argument('--warm-budgets', type=int, nargs='+', help='Interleave output caps on one warmed prefix')
p.add_argument('--compare-schema', action='store_true')
p.add_argument('--flash', type=int, default=-1, choices=[-1,0,1])
p.add_argument('--kind', choices=['retrieval','code','summary','instructions'], default='retrieval')
p.add_argument('--budget', type=int, default=512)
args = p.parse_args()
if args.samples < 1 or not 1 <= args.budget <= 8192 or any(not 0 <= x < 1 for x in args.fill):
    p.error('Use positive repetitions, valid output budget and occupancy below one')
if args.warm_budgets and (args.compare_schema or any(not 1 <= n <= 8192 for n in args.warm_budgets)):
    p.error('Warm budget sweeps require unstructured output and caps in 1..8192')
if args.output.exists():
    raise FileExistsError(args.output)
args.server, args.gguf = args.server.resolve(strict=True), args.gguf.resolve(strict=True)
args.backend, args.profile, args.thinking, args.reasoning_effort = 'cuda','auto','off',None
args.gpu_layers, args.flash_attn = args.layers,args.flash
args.batch, args.ubatch, args.threads, args.threads_batch = 512,args.ubatch,0,0
args.timeout, args.max_tokens = 1200,args.budget
args.cache_k = args.cache_v = args.cache
report = dict(binary=sha256(args.server), model=args.gguf.name, gguf=sha256(args.gguf),
              commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),
              batch=args.batch, ubatch=args.ubatch, requested_flash=args.flash_attn, workload=args.kind, seed=1234, temperature=0, budget=args.budget, cache=args.cache, cases=[])
report['runtime_environment'] = {k:os.environ.get(k) for k in ('GGML_OP_OFFLOAD_MIN_BATCH','GGML_CUDA_CUBLAS_COMPUTE_TYPE')}
def save():
    args.output.write_text(json.dumps(report, indent=2)+'\n')
for ctx in args.contexts:
    with tempfile.TemporaryDirectory() as root:
        s = Experiment(args, Path(root)/'server', 'audit')
        case = dict(requested=ctx, layers=args.layers, runs=[])
        report['cases'].append(case)
        try:
            result = s.start(ctx)
            case['controls'] = result['native_controls']
            case['gpu'] = subprocess.check_output(['nvidia-smi','--query-gpu=name,driver_version,memory.free',
                '--format=csv,noheader'], text=True).strip()
            case['plan'] = s.plan
            case['hardware_after_load'] = result['hardware']
            case['capabilities'] = result['capabilities']
            save()
            for fill in args.fill:
                if fill:
                    prompt, expected, preflight, recipe = build_counted_fixture(
                        s.count, s.context, fill, args.budget, args.kind)
                else:
                    prompt, expected = fixture(50,args.kind)
                    preflight = s.count(prompt)
                formats = [{}]
                if args.compare_schema:
                    schema = dict(type='object', properties={k:dict(type='string') for k in expected},
                                  required=list(expected), additionalProperties=False)
                    formats.append(dict(response_format=dict(type='json_schema',
                        json_schema=dict(name='retrieval',strict=True,schema=schema))))
                steps = [(i==0, args.budget, extra) for extra in formats for i in range(args.samples+1)]
                if args.warm_budgets:
                    steps = [(True,args.budget,{})] + [
                        (False,cap,{}) for j in range(args.samples)
                        for cap in (args.warm_budgets if j%2==0 else reversed(args.warm_budgets))]
                for i,(warmup,cap,extra) in enumerate(steps):
                    if preflight['prompt_tokens'] + cap > s.context:
                        raise ValueError('Output budget exceeds remaining context')
                    # Independent auth scopes force separate cold starts on one allocation.
                    if warmup:
                        key = s.key('case-'+str(i))['key'] if args.compare_schema else None
                    sample = s.generate(prompt,expected,preflight,key=key,max_tokens=cap,**extra)
                    metrics = sample.get('engine_metrics',{})
                    message = sample.get('response',{}).get('choices',[{}])[0].get('message',{})
                    # The fixtures contain synthetic data only. Preserve visible output verbatim.
                    visible = message.get('content') or ''
                    failure = None
                    if sample['quality']['status'] != 'PASS':
                        failure = ('request_or_runtime' if sample['protocol_status'] != 'PASS' else
                                   'budget' if sample['quality'].get('finish_reason') == 'length' else
                                   'empty' if not visible.strip() else
                                   'markdown' if visible.lstrip().startswith('```') else
                                   'invalid_json' if sample['quality'].get('json_parse_error') else 'wrong_values')
                    case['runs'].append(dict(content=visible, failure=failure, fill=fill, warmup=warmup, budget=cap, quality=sample['quality'],
                        configuration=sample.get('response',{}).get('alfred',{}).get('configuration'),
                        structured=bool(extra), prompt_sha256=hashlib.sha256(prompt.encode()).hexdigest(),
                        protocol=sample['protocol_status'], error=sample.get('error','')[:180],
                        ms=sample['client_http_ms'], metrics={k:metrics.get(k) for k in
                        ('prompt_tokens','cached_prompt_tokens','completion_tokens','prefill_tokens_per_second',
                         'decode_tokens_per_second','engine_ttft_ms','resource_planning_ms')}))
                    print(ctx,fill,i,sample['quality']['status'],flush=True)
                    save()
                if any(r['quality']['status']!='PASS' for r in case['runs']):
                    break
        except Exception as exc:
            case['error'] = s.redact(str(exc))[:300]
            print(ctx,case['error'],flush=True)
        finally:
            if hasattr(s, 'route'):
                try:
                    case['hardware_after_requests'] = s.api('/api/v1/system/resources')
                    s.api(s.route+'/unload', {})
                    case['hardware_after_unload'] = s.api('/api/v1/system/resources')
                except Exception as exc:
                    case['unload_observation_error'] = s.redact(str(exc))[:180]
            s.stop()
            save()
        if args.fill != [0] and ('error' in case or any(r['quality']['status']!='PASS' for r in case['runs'])):
            break
