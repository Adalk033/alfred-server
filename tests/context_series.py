"""Isolated CUDA context probes. Never start a second benchmark concurrently."""
import argparse
import hashlib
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
p.add_argument('--samples', type=int, default=3)
p.add_argument('--compare-schema', action='store_true')
p.add_argument('--flash', type=int, default=-1, choices=[-1,0,1])
p.add_argument('--kind', choices=['retrieval','code','summary','instructions'], default='retrieval')
p.add_argument('--budget', type=int, default=512)
args = p.parse_args()
if args.output.exists():
    raise FileExistsError(args.output)
args.server, args.gguf = args.server.resolve(strict=True), args.gguf.resolve(strict=True)
args.backend, args.profile, args.thinking, args.reasoning_effort = 'cuda','auto','off',None
args.gpu_layers, args.flash_attn = args.layers,args.flash
args.batch, args.ubatch, args.threads, args.threads_batch = 512,256,0,0
args.timeout, args.max_tokens = 1200,args.budget
args.cache_k = args.cache_v = args.cache
report = dict(binary=sha256(args.server), model=args.gguf.name, gguf=sha256(args.gguf),
              commit=subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),
              workload=args.kind, seed=1234, temperature=0, budget=args.budget, cache=args.cache, cases=[])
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
                for i in range((args.samples+1)*len(formats)):
                    extra = formats[i//(args.samples+1)]
                    # Independent auth scopes force separate cold starts on one allocation.
                    if i % (args.samples+1) == 0:
                        key = s.key('case-'+str(i))['key'] if args.compare_schema else None
                    sample = s.generate(prompt,expected,preflight,key=key,**extra)
                    metrics = sample.get('engine_metrics',{})
                    case['runs'].append(dict(fill=fill, warmup=i%(args.samples+1)==0, quality=sample['quality'],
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
            s.stop()
            save()
        if args.fill != [0] and ('error' in case or any(r['quality']['status']!='PASS' for r in case['runs'])):
            break
