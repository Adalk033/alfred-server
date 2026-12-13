"""Synthetic keys, one live SSE stream and a competing request. No prompts in evidence."""
import argparse
import concurrent.futures
import http.client
import json
import tempfile
import time
import urllib.error
import urllib.request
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
    server = Experiment(args,Path(root)/'server','stream')
    try:
        server.start(4096)
        client = server.key('stream test')
        route = '/api/v1/keys/'+client['id']
        def edit(patch):
            request = urllib.request.Request(server.base+route,json.dumps(patch).encode(),
                {'Authorization':'Bearer '+server.admin,'Content-Type':'application/json'},method='PATCH')
            try:
                with urllib.request.urlopen(request,timeout=30) as response:
                    return response.status
            except urllib.error.HTTPError as error:
                return error.code
        with concurrent.futures.ThreadPoolExecutor(2) as pool:
            report['concurrent_edits'] = sorted(pool.map(edit,[dict(revision=1,name='A'),dict(revision=1,name='B')]))
            assert report['concurrent_edits']==[200,409]
            connection = http.client.HTTPConnection('127.0.0.1',server.port,timeout=180)
            body = server.body('List the integers from 1 to 500, one per line.',stream=True)
            connection.request('POST','/v1/chat/completions',json.dumps(body),
                {'Authorization':'Bearer '+client['key'],'Content-Type':'application/json'})
            response = connection.getresponse()
            assert response.status==200
            while True:
                line = response.readline()
                assert line and b'[DONE]' not in line
                if line.startswith(b'data:') and json.loads(line[5:])['choices'][0]['delta'].get('content'):
                    break
            second = server.body('Say hello.',max_tokens=12)
            pending = pool.submit(server.api,'/v1/chat/completions',second,client['key'])
            deadline = time.monotonic()+5
            while time.monotonic()<deadline:
                active = server.api('/api/v1/usage?key_id='+client['id'])['summary']['active']
                if active==2 or pending.done():
                    break
                time.sleep(.025)
            report['active_before_suspend'] = active
            assert edit(dict(revision=2,suspended=True))==200
            server.api('/v1/models',key=client['key'],expected=401)
            report['new_request_rejected'] = True
            report['stream_finished'] = b'[DONE]' in response.read()
            connection.close()
            report['second_finished'] = bool(pending.result().get('choices'))
            assert report['stream_finished'] and report['second_finished'] and active==2
            assert edit(dict(revision=3,suspended=False,scopes=['models:read']))==200
            server.api('/v1/chat/completions',second,client['key'],expected=403)
            report['removed_scope_denied'] = True
    finally:
        server.stop()
        args.output.write_text(json.dumps(report,indent=2))
