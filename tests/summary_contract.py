"""Exercise synthetic client history replacement, trimming and isolation."""
import argparse
import json
import tempfile
from pathlib import Path

from advanced_inference_validation import Experiment, sha256

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('server', type=Path)
parser.add_argument('gguf', type=Path)
parser.add_argument('output', type=Path)
parser.add_argument('--backend', choices=['cpu','cuda'], default='cpu')
args = parser.parse_args()
if args.output.exists():
    parser.error('Use a new output path')
args.server = args.server.resolve(strict=True)
args.gguf = args.gguf.resolve(strict=True)
args.profile, args.thinking, args.reasoning_effort = 'manual','off',None
args.gpu_layers, args.flash_attn = (0 if args.backend=='cpu' else 99),-1
args.batch, args.ubatch, args.threads, args.threads_batch = 512,256,0,0
args.max_tokens, args.timeout = 256,180
args.cache_k = args.cache_v = 'f16'
report = dict(binary_sha256=sha256(args.server), backend=args.backend, model=args.gguf.name)
with tempfile.TemporaryDirectory() as root:
    server = Experiment(args,Path(root)/'server','summary')
    try:
        server.start(4096)
        a = server.key('summary A')['key']
        b = server.key('summary B')['key']
        cases = report['cases'] = {}
        def chat(label, key, messages, expected=200):
            data = server.api('/v1/chat/completions',dict(model=server.model_id,messages=messages,
                              temperature=0,seed=42,max_tokens=16),key=key,expected=expected)
            if expected!=200:
                cases[label]=data['error']['code']
                assert cases[label]=='context_length_exceeded'
                return
            usage = data['usage']
            cases[label]=dict(input=usage['prompt_tokens'],cached=usage['prompt_tokens_details']['cached_tokens'],
                              finish=data['choices'][0]['finish_reason'])
            return data['choices'][0]['message']['content']
        def turn(text,role='user'):
            return dict(role=role,content=text)
        last = turn('Reply with only the current number, 43.')
        history = [turn('Initial number 19. '+'Old entry. '*80),turn('19','assistant'),last]
        summary = [turn('Summary: the previous number was 19.'),turn('OK','assistant'),last]
        chat('original',a,history)
        chat('repeat',a,history)
        changed = chat('summary',a,summary)
        fresh = chat('other_scope',b,summary)
        assert changed==fresh and cases['other_scope']['cached']==0
        assert cases['repeat']['cached']>0
        assert cases['summary']['input']<cases['original']['input']
        chat('trimmed',b,[last])
        chat('overflow',b,[turn('Old entry. '*3000)],400)
        assert chat('recovery',a,summary)==fresh
        report['matches_fresh_scope']=True
    finally:
        server.stop()
        args.output.write_text(json.dumps(report,indent=2))
