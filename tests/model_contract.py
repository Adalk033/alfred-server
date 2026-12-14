"""Real installed GGUF + administrative API E2E; never downloads model weights."""
from model_paths import existing_models_dir
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

exe=Path(sys.argv[1]).resolve();output=Path(sys.argv[2]).resolve()
os.environ['PATH']='C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;'+os.environ['PATH']
root=Path(tempfile.mkdtemp(prefix='alfred-model-contract-'))
admin=json.loads(subprocess.check_output([str(exe),'keys','bootstrap','--data-dir',str(root)],text=True))
models=existing_models_dir()
names={'local/inkling-2-mini-ud-iq1-s':'Inkling-2-Mini-UD-IQ1_S.gguf','local/qwen3.5-9b-q5-k-m':'Qwen3.5-9B-Q5_K_M.gguf'}
hashes={'Inkling-2-Mini-UD-IQ1_S.gguf':'17a7ff34acb0e1fe878309962458e0633172c7f93ffe3b1c4f5f6b317dc317db','Qwen3.5-9B-Q5_K_M.gguf':'dc2a39aef291f91a9116ad214058da0d86eb648743a124bd8c333787c4b9c91c'}
before={name:((models/name).stat().st_size,(models/name).stat().st_mtime_ns) for name in names.values()}
with socket.socket() as listener:listener.bind(('127.0.0.1',0));port=listener.getsockname()[1]
base=f'http://127.0.0.1:{port}';report={'cases':[]};records={};child=None
output.parent.mkdir(parents=True,exist_ok=True);log=open(str(output)+'.server.log','w',encoding='utf8')

def api(path,body=None,method=None,expected=200,token=None):
    req=urllib.request.Request(base+path,data=None if body is None else json.dumps(body).encode(),headers={'Content-Type':'application/json','Authorization':'Bearer '+(token or admin['key'])},method=method)
    try:
        with urllib.request.urlopen(req,timeout=180) as response:status=response.status;data=json.loads(response.read())
    except urllib.error.HTTPError as error:status=error.code;data=json.loads(error.read())
    assert status==expected,(path,status,expected,data)
    return data

def start(with_roots):
    args=[str(exe),'serve','--data-dir',str(root),'--port',str(port),'--backend','cuda']
    if with_roots:args+=['--import-root',str(models)]
    process=subprocess.Popen(args,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    for _ in range(1200):
        if process.poll() is not None:raise RuntimeError('Server exited')
        try:
            with urllib.request.urlopen(base+'/health',timeout=1):return process
        except OSError:time.sleep(.1)
    raise RuntimeError('Server startup timeout')

def run(name,work):
    try:detail=work();report['cases'].append({'case':name,'status':'PASS','detail':detail})
    except Exception as error:report['cases'].append({'case':name,'status':'FAIL','error':str(error).replace(admin['key'],'[redacted]')})
    output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')

try:
    child=start(True)
    def import_all():
        assert api('/v1/models')['data']==[]
        for model_id,name in names.items():
            value=api('/api/v1/models/import',{'id':model_id,'path':str(models/name)},expected=201)
            assert value['sha256']==hashes[name] and value['managed'] is False and value['installed'] is True
            assert 'path' not in value and all('path' not in file for file in value['files'])
            same=api('/api/v1/models/import',{'id':model_id,'path':str(models/name)},expected=201)
            assert same['admin_id']==value['admin_id'];records[model_id]=value
        assert len(api('/v1/models')['data'])==2
        return [{'id':m['id'],'sha256':m['sha256'],'architecture':m['metadata']['architecture']} for m in records.values()]
    run('register-both-originals-offline-without-copying',import_all)
    def load_all():
        for model_id,value in records.items():
            api('/api/v1/models/'+value['admin_id']+'/load',{})
            assert api('/api/v1/models')['runtime']['loaded_model']==model_id
            detail=api('/api/v1/models/'+value['admin_id']);assert detail['capabilities']['has_chat_template']
            api('/api/v1/models/'+value['admin_id']+'/unload',{})
            assert api('/api/v1/models')['runtime']['loaded_model'] is None
    run('load-and-unload-both-by-api',load_all)
    def deny_delete():
        for value in records.values():api('/api/v1/models/'+value['admin_id']+'?delete_file=true',method='DELETE',expected=403)
        assert all((models/name).is_file() for name in names.values())
    run('cannot-delete-imported-originals',deny_delete)
    def parameters():
        value=next(reversed(records.values()));route='/api/v1/models/'+value['admin_id']+'/settings'
        configured=api(route,{'temperature':0,'seed':0,'max_completion_tokens':128},method='PATCH')
        assert configured['defaults']['seed']==0
        # Zero clears a fixed context under Auto. Positive windows start at 512.
        assert api(route,{'n_ctx':0},method='PATCH')['resources']['n_ctx']==0
        api(route,{'n_ctx':511},method='PATCH',expected=400)
        result=api('/v1/chat/completions',{'model':value['id'],'messages':[{'role':'user','content':'Say ready.'}],'temperature':.2,'max_completion_tokens':32})
        assert result['usage']['prompt_tokens']>0
        assert api('/api/v1/models/'+value['admin_id'])['defaults']['temperature']==0
    run('model-defaults-and-request-overrides-isolated',parameters)
    def negative():
        api('/api/v1/models/import',{'id':'local/unsafe','path':str(root/'../outside.gguf')},expected=400)
        api('/api/v1/models/download',{'id':'local/unsafe','url':'http://169.254.169.254/latest/meta-data'},expected=400)
        reader=api('/api/v1/keys',{'name':'inference only','scopes':['inference:execute','models:read']},expected=201)
        api('/api/v1/models/import',{'id':'local/unsafe','path':str(models/next(iter(names.values())))},token=reader['key'],expected=403)
        api('/api/v1/catalog/search?query=fixture',token=reader['key'],expected=403)
    run('path-ssrf-and-administration-denials',negative)
    child.terminate();child.wait(timeout=15);child=start(False)
    def persistent():
        assert {m['id'] for m in api('/v1/models')['data']}==set(names)
        for value in records.values():assert api('/api/v1/models/'+value['admin_id'])['sha256']==value['sha256']
        assert api('/v1/chat/completions',{'model':next(reversed(names)),'messages':[{'role':'user','content':'Say ready.'}],'max_completion_tokens':32})['choices']
    run('restart-preserves-models-roots-and-keys',persistent)
    def originals():
        for name,identity in before.items():assert ((models/name).stat().st_size,(models/name).stat().st_mtime_ns)==identity
        assert list((root/'models').rglob('*.gguf'))==[]
    run('originals-intact-no-duplicate-weights',originals)
    if os.environ.get('ALFRED_TEST_HF')=='1':
        def live_catalog():
            result=api('/api/v1/catalog/search?query=Qwen3.5');assert result['data'];return {'repositories':len(result['data']),'downloaded_weights':False}
        run('hf-live-catalog-metadata-only',live_catalog)
finally:
    if child is not None:child.terminate();child.wait(timeout=15)
    log.close();output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
print(json.dumps({'pass':sum(x['status']=='PASS' for x in report['cases']),'fail':sum(x['status']=='FAIL' for x in report['cases'])}))
sys.exit(1 if any(x['status']=='FAIL' for x in report['cases']) else 0)
