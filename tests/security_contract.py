"""No-network security E2E. All keys live only in memory; output is sanitized."""
from model_paths import existing_models_dir
import json
import os
from pathlib import Path
import socket
import sqlite3
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

exe=Path(sys.argv[1]).resolve()
os.environ['PATH']='C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;'+os.environ['PATH']
output=Path(sys.argv[2]).resolve()
root=Path(tempfile.mkdtemp(prefix='alfred-security-contract-'))
admin=json.loads(subprocess.check_output([str(exe),'keys','bootstrap','--data-dir',str(root)],text=True))
secrets=[admin['key']]
with socket.socket() as listener:
    listener.bind(('127.0.0.1',0));port=listener.getsockname()[1]
base=f'http://127.0.0.1:{port}'
report={'cases':[]}
output.parent.mkdir(parents=True,exist_ok=True)
log=open(str(output)+'.server.log','w',encoding='utf8')
child=None

def launch():
    args=[str(exe),'serve','--data-dir',str(root),'--port',str(port),'--backend','cpu']
    models=existing_models_dir()
    args+=['--model','local/one='+str(models/'Inkling-2-Mini-UD-IQ1_S.gguf'),'--model','local/two='+str(models/'Qwen3.5-9B-Q5_K_M.gguf')]
    process=subprocess.Popen(args,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    for _ in range(100):
        if process.poll() is not None: raise RuntimeError('Server failed to start')
        try:
            with urllib.request.urlopen(base+'/health',timeout=1): return process
        except OSError: time.sleep(.1)
    raise RuntimeError('Startup timed out')

def api(path,token=None,body=None,method=None,expected=200):
    headers={'Content-Type':'application/json'}
    if token:headers['Authorization']='Bearer '+token
    req=urllib.request.Request(base+path,data=None if body is None else json.dumps(body).encode(),headers=headers,method=method)
    try:
        with urllib.request.urlopen(req,timeout=10) as response:
            status=response.status;data=json.loads(response.read())
    except urllib.error.HTTPError as error:
        status=error.code;data=json.loads(error.read())
    assert status==expected,(path,status,expected,data)
    if status>=400:assert isinstance(data.get('error'),dict) and data['error'].get('code')
    return data

def run(name,work):
    try:work();report['cases'].append({'case':name,'status':'PASS'})
    except Exception as error:
        message=str(error)
        for secret in secrets:message=message.replace(secret,'[redacted]')
        report['cases'].append({'case':name,'status':'FAIL','error':message})
    output.write_text(json.dumps(report,indent=2),encoding='utf8')

def create(name,scopes,**settings):
    result=api('/api/v1/keys',admin['key'],{'name':name,'scopes':scopes,**settings},expected=201)
    secrets.append(result['key']);return result

try:
    child=launch()
    run('health-public-ready-protected',lambda:(api('/health'),api('/ready',expected=401)))
    run('invalid-token',lambda:api('/v1/models','invalid',expected=401))
    client=create('local client',['models:read','inference:execute'],allowed_models=['local/one'])
    readonly=create('catalog reader',['models:read'])
    def models():
        assert [m['id'] for m in api('/v1/models',client['key'])['data']]==['local/one']
        api('/v1/models/local/two',client['key'],expected=404)
        api('/v1/chat/completions',client['key'],{'model':'local/two','messages':[{'role':'user','content':'hello'}]},expected=403)
        api('/v1/chat/completions',client['key'],{'model':'local/two','messages':[{'role':'user','content':'hello'}],'stream':True},expected=403)
    run('model-visibility-and-access',models)
    run('readonly-cannot-infer',lambda:api('/v1/chat/completions',readonly['key'],{'model':'local/one','messages':[{'role':'user','content':'hello'}]},expected=403))
    def denied_admin():
        api('/api/v1/keys',client['key'],expected=403)
        api('/api/v1/keys',client['key'],{'name':'escalate','scopes':['keys:manage']},expected=403)
        api('/api/v1/keys/'+admin['id']+'/revoke',client['key'],{},expected=403)
    run('client-cannot-administer',denied_admin)
    def no_secret():
        data=json.dumps(api('/api/v1/keys',admin['key']))
        assert not any(secret in data for secret in secrets)
        for item in api('/api/v1/keys',admin['key'])['data']:
            assert 'key' not in item and 'verifier' not in item
    run('key-list-never-reveals-secrets',no_secret)
    def rotate_revoke():
        result=api('/api/v1/keys/'+client['id']+'/rotate',admin['key'],{})
        secrets.append(result['key'])
        api('/v1/models',client['key'],expected=401)
        assert len(api('/v1/models',result['key'])['data'])==1
        api('/api/v1/keys/'+result['id']+'/revoke',admin['key'],{})
        api('/v1/models',result['key'],expected=401)
        api('/v1/models',readonly['key'])
    run('rotation-revocation-isolated',rotate_revoke)
    rate=create('rate limit',['models:read'],rpm=1)
    run('per-key-rpm',lambda:(api('/v1/models',rate['key']),api('/v1/models',rate['key'],expected=429)))
    expired=create('short lived',['models:read'],expires_at=int(time.time())+2)
    def expiry():
        api('/v1/models',expired['key'])
        while int(time.time())<expired['expires_at']:time.sleep(.1)
        api('/v1/models',expired['key'],expected=401)
    run('expiry',expiry)
    def bootstrap_once():
        result=subprocess.run([str(exe),'keys','bootstrap','--data-dir',str(root)],text=True,capture_output=True)
        assert result.returncode!=0 and 'afk_' not in result.stdout
    run('bootstrap-only-on-empty-store',bootstrap_once)
    child.terminate();child.wait(timeout=10);child=launch()
    run('restart-preserves-key-and-scopes',lambda:api('/v1/models',readonly['key']))
    def stored():
        with sqlite3.connect(root/'server.db') as db:
            rows=db.execute('SELECT verifier,metadata FROM api_keys').fetchall()
            assert rows and all(len(v)==64 and not any(s in v+m for s in secrets) for v,m in rows)
        for path in root.glob('server.db*'):
            raw=path.read_bytes()
            assert not any(secret.encode() in raw for secret in secrets)
        log.flush();raw=Path(str(output)+'.server.log').read_text(encoding='utf8')
        assert not any(secret in raw for secret in secrets)
    run('database-and-logs-contain-no-secrets',stored)
    def remote_bind():
        result=subprocess.run([str(exe),'serve','--data-dir',str(root),'--host','0.0.0.0'],text=True,capture_output=True,timeout=10)
        assert result.returncode!=0
    run('remote-cleartext-bind-rejected',remote_bind)
finally:
    if child is not None:child.terminate();child.wait(timeout=10)
    log.close();output.write_text(json.dumps(report,indent=2),encoding='utf8')
print(json.dumps({'pass':sum(x['status']=='PASS' for x in report['cases']),'fail':sum(x['status']=='FAIL' for x in report['cases'])}))
sys.exit(1 if any(x['status']=='FAIL' for x in report['cases']) else 0)
