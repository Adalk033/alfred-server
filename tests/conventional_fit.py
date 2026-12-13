"""Compare auto placement with reference_fit.py on the same 50-line retrieval fixture."""
import argparse
import json
import tempfile
import urllib.request
from pathlib import Path
from advanced_inference_validation import Experiment, fixture, sha256, build_counted_fixture

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('server',type=Path)
parser.add_argument('model_dir',type=Path)
parser.add_argument('output',type=Path)
mode = parser.add_mutually_exclusive_group()
mode.add_argument('--matrix',action='store_true')
mode.add_argument('--high',action='store_true',help='One 95%% recovery at Auto, then 50%% at 65536 when Auto passed')
parser.add_argument('--only', choices=['Qwen4*00001','gpt-oss','Inkling','Qwen3.5','Llama','gemma','Mistral'])
parser.add_argument('--max-tokens', type=int, default=192)
args = parser.parse_args()
if not 1 <= args.max_tokens <= 8192:
    parser.error('Output budget must be between 1 and 8192 tokens')
if args.output.exists():
    parser.error("Use a new output path")
args.server = args.server.resolve(strict=True)
args.backend, args.profile, args.thinking, args.reasoning_effort = 'cuda','auto','off',None
args.gpu_layers, args.flash_attn = -1,-1
args.batch, args.ubatch, args.threads, args.threads_batch = 512,256,0,0
args.timeout = 600
report = dict(binary_sha256=sha256(args.server), max_tokens=args.max_tokens, measurements=[])
patterns = ['Qwen4*00001','gpt-oss','Inkling','Qwen3.5','Llama','gemma','Mistral']
for pattern in [args.only] if args.only else patterns[:2] if args.matrix or args.high else patterns:
    args.gguf, = args.model_dir.rglob(pattern + '*.gguf')
    args.gguf = args.gguf.resolve()
    contexts = [4096,8192,16384,32768,49152,65536,98304,131072,196608,262144] if args.matrix else [0,65536] if args.high else [0]
    args.cache_k = args.cache_v = 'f16'
    with tempfile.TemporaryDirectory() as root:
        server = Experiment(args,Path(root)/'server','audit')
        native = None
        try:
            for context in contexts:
                if native and context > native:
                    break
                row = dict(model=args.gguf.name, requested=context)
                report['measurements'].append(row)
                if context > 131072:
                    row['blocked'] = 'model settings limit 131072'
                    continue
                if context == contexts[0] or args.high:
                    if context != contexts[0]:
                        server.stop()
                        server = Experiment(args,Path(root)/'long','audit')
                    result = server.start(context,plan_only=args.matrix)
                    plan = result if args.matrix else server.plan
                else:
                    request = urllib.request.Request(server.base+server.route+'/settings',
                        json.dumps(dict(n_ctx=context)).encode(), method='PATCH',
                        headers={'Authorization':'Bearer '+server.admin,'Content-Type':'application/json'})
                    with urllib.request.urlopen(request,timeout=args.timeout) as response:
                        response.read()
                    plan = server.api(server.route+'/plan')
                    assert plan['requested_context_length'] == context
                native = plan.get('native_context_length')
                row['plan'] = plan
                if not args.matrix:
                    if args.high:
                        prompt,expected,budget,recipe = build_counted_fixture(
                            server.count,server.context,.95 if context==0 else .5,args.max_tokens,'retrieval')
                        row['fixture'] = recipe
                    else:
                        prompt, expected = fixture(50,'retrieval')
                        budget = server.count(prompt)
                    sample = server.generate(prompt,expected,budget)
                    row['quality'] = sample['quality']['status']
                    row['finish_reason'] = sample['quality'].get('finish_reason')
                    row['latency_ms'] = sample['client_http_ms']
                    metrics = sample.get('engine_metrics',{})
                    row['metrics'] = {k:metrics.get(k) for k in ('prompt_tokens','completion_tokens',
                        'prefill_tokens_per_second','decode_tokens_per_second','engine_ttft_ms')}
                print(pattern,context,row.get('quality'),plan.get('status'),flush=True)
                args.output.write_text(json.dumps(report,indent=2))
                if not args.matrix and row.get('quality') != 'PASS':
                    break
                if plan.get('status') not in ('estimated_fit','allocated'):
                    break
        except Exception as exc:
            row['error'] = server.redact(str(exc))
        finally:
            server.stop()
        args.output.write_text(json.dumps(report,indent=2))
