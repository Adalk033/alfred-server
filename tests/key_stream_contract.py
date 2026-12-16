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
            if server.api('/api/v1/system/status').get('model_configuration_api',0)>=2:
                configuration=server.api(server.route+'/configuration')
                assert configuration['configuration']['n_ctx']['effective'] is None
                report['active_inference_configuration_unknown']=True
                request=urllib.request.Request(server.base+server.route+'/settings',
                    json.dumps(dict(if_revision=configuration['revision'],n_batch=128)).encode(),
                    {'Authorization':'Bearer '+server.admin,'Content-Type':'application/json'},method='PATCH')
                with urllib.request.urlopen(request,timeout=15) as changed:json.load(changed)
                report['active_inference_preference_saved']=True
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
            tail=response.read()
            report['stream_finished'] = b'[DONE]' in tail
            connection.close()
            second_result=pending.result()
            report['second_finished'] = bool(second_result.get('choices'))
            if report.get('active_inference_preference_saved'):
                frames=[json.loads(line[5:]) for line in tail.splitlines() if line.startswith(b'data:') and b'[DONE]' not in line]
                first_trace=next(frame['alfred']['configuration'] for frame in frames if 'alfred' in frame)
                assert first_trace['n_batch']['effective']==512
                assert second_result['alfred']['configuration']['n_batch']['effective']==128
                report['inflight_kept_old_config_next_request_applied_new']=True
            assert report['stream_finished'] and report['second_finished'] and active==2
            assert edit(dict(revision=3,suspended=False,scopes=['models:read']))==200
            server.api('/v1/chat/completions',second,client['key'],expected=403)
            report['removed_scope_denied'] = True
            assert edit(dict(revision=4, allowed_models=[])) == 200
            assert server.api('/v1/models', key=client['key'])['data'] == []
            report['empty_acl'] = True
            assert edit(dict(revision=5, scopes=['models:read','inference:execute','usage:read'],
                             allowed_models=[server.model_id], max_generation_tokens=5)) == 200
            for revision, field, code in (
                (6,'max_generation_tokens','generation_limit_exceeded'),
                (7,'tokens_per_request','request_token_limit_exceeded'),
                (8,'tokens_per_minute','minute_quota_exceeded'),
                (9,'tokens_per_month','monthly_quota_exceeded'),
                (10,'tokens_per_day','token_quota_exceeded')):
                rejected=server.api('/v1/chat/completions',second,client['key'],expected=429)
                assert rejected['error']['code']==code
                report[field]=True
                next_limit={6:'tokens_per_request',7:'tokens_per_minute',8:'tokens_per_month',9:'tokens_per_day'}.get(revision)
                patch={'revision':revision,field:0}
                if next_limit:
                    patch[next_limit]=1
                assert edit(patch)==200
            totals=server.api(route+'/quota',key=client['key'])
            assert totals['day']>0 and totals['month']>=totals['day']
            replacement=server.api(route+'/rotate',{})
            server.secrets.append(replacement['key'])
            new_route='/api/v1/keys/'+replacement['id']
            after=server.api(new_route+'/quota',key=replacement['key'])
            assert after['month']==totals['month']
            server.api(route+'/quota',key=replacement['key'],expected=403)
            server.api('/v1/models',key=client['key'],expected=401)
            report['rotation_kept_charges']=True
    finally:
        server.stop()
        args.output.write_text(json.dumps(report,indent=2))
