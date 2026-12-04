"""Headless console/API smoke using a standalone binary and isolated state."""
from model_paths import existing_models_dir
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.request
import urllib.error

source=Path(sys.argv[1]).resolve();output=Path(sys.argv[2]).resolve()
root=Path(tempfile.mkdtemp(prefix='alfred-console-contract-'));binary=root/'bin';binary.mkdir()
exe=binary/source.name;shutil.copy2(source,exe);data=root/'data'
env=dict(os.environ);env['PATH']='C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;'+env['PATH']
env.pop('ALFRED_API_KEY',None);env.pop('ALFRED_SERVER_CONFIG',None);env.pop('ALFRED_SERVER_PORT',None);env.pop('ALFRED_SERVER_OFFLINE',None)
report={'cases':[]};secrets=[];admin=None;child=None;reader=None;imported=None
output.parent.mkdir(parents=True,exist_ok=True);log=open(str(output)+'.server.log','w',encoding='utf8')
with socket.socket() as listener:listener.bind(('127.0.0.1',0));port=listener.getsockname()[1]
base=f'http://127.0.0.1:{port}';models=existing_models_dir()

def command(args,key=None,ok=True):
    local=dict(env)
    if key:local['ALFRED_API_KEY']=key
    result=subprocess.run([str(exe),*args,'--data-dir',str(data)],cwd=binary,env=local,capture_output=True,text=True,timeout=180)
    if ok:
        assert result.returncode==0,(args,result.returncode,result.stderr)
        return json.loads(result.stdout)
    assert result.returncode!=0,(args,'unexpected success')
    assert not any(secret in result.stdout+result.stderr for secret in secrets)
    return result.returncode

def api(path,body=None,key=None,expected=200):
    request=urllib.request.Request(base+path,data=None if body is None else json.dumps(body).encode(),headers={'Authorization':'Bearer '+(key or admin['key']),'Content-Type':'application/json'})
    try:
        with urllib.request.urlopen(request,timeout=180) as response:status=response.status;value=json.loads(response.read())
    except urllib.error.HTTPError as error:status=error.code;value=json.loads(error.read())
    assert status==expected,(status,expected,value)
    return value

def launch():
    process=subprocess.Popen([str(exe),'serve','--data-dir',str(data)],cwd=binary,env=env,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    for _ in range(300):
        if process.poll() is not None:raise RuntimeError('headless server exited')
        try:
            with urllib.request.urlopen(base+'/health',timeout=1):return process
        except OSError:time.sleep(.1)
    raise RuntimeError('startup timeout')

def run(name,work):
    started=time.perf_counter()
    try:detail=work();report['cases'].append({'case':name,'status':'PASS','detail':detail,'elapsed_ms':(time.perf_counter()-started)*1000})
    except Exception as error:
        message=str(error)
        for secret in secrets:message=message.replace(secret,'[redacted]')
        report['cases'].append({'case':name,'status':'FAIL','error':message})
    output.write_text(json.dumps(report,indent=2),encoding='utf8')

try:
    def configuration():
        result=command(['config','init','--port',str(port),'--offline','--backend','cuda','--import-root',str(models)])
        assert result['created'];assert command(['config','validate'])['valid']
        value=command(['config','show']);assert value['port']==port and value['network']['offline']
        command(['config','init'],ok=False);command(['serve','--host','0.0.0.0'],ok=False)
        assert not list(binary.glob('*pdfium*')) and not list(binary.glob('*Alfred.UI*'))
    run('standalone-bin-config-init-and-validation',configuration)
    admin=command(['keys','bootstrap']);secrets.append(admin['key'])
    child=launch()
    def status():
        value=command(['status'],admin['key']);assert value['process_id']==child.pid and value['offline'] and value['state']=='idle';return {'pid_matches':True,'offline':True}
    run('authenticated-status-reads-persisted-config',status)
    def lock():
        with socket.socket() as listener:listener.bind(('127.0.0.1',0));another=listener.getsockname()[1]
        command(['serve','--port',str(another)],ok=False);assert child.poll() is None
    run('exclusive-data-directory-across-processes',lock)
    run('missing-key-exits-with-authentication-code',lambda:None if command(['status'],ok=False)==3 else (_ for _ in ()).throw(AssertionError('wrong exit code')))
    reader=command(['keys','create','--name','inference client','--scopes','inference:execute,models:read'],admin['key']);secrets.append(reader['key'])
    def scoped():
        assert command(['models','list'],reader['key'])['data']==[]
        assert command(['stop'],reader['key'],ok=False)==3 and child.poll() is None
    run('client-cannot-stop-shared-server',scoped)
    def offline():
        value=api('/api/v1/catalog/search?query=fixture',expected=503);assert value['error']['code']=='network_disabled'
        command(['models','pull','--repo','fixture/repo','--file','fixture.gguf','--id','local/fixture'],admin['key'],ok=False)
        assert api('/api/v1/downloads')['data']==[]
    run('offline-policy-blocks-hf-before-network',offline)
    def importing():
        global imported
        imported=command(['models','import',str(models/'Qwen3.5-9B-Q5_K_M.gguf'),'--id','local/qwen-console'],admin['key'])
        assert imported['id']=='local/qwen-console' and imported['managed'] is False
        assert len(command(['models','list'],reader['key'])['data'])==1
    run('console-import-without-duplicating-weights',importing)
    def inference():
        command(['models','load','local/qwen-console'],admin['key'])
        result=api('/v1/chat/completions',{'model':'local/qwen-console','messages':[{'role':'user','content':'Reply with the single word ready.'}],'seed':0,'temperature':0,'max_completion_tokens':64},reader['key'])
        assert result['choices'][0]['finish_reason']=='stop' and result['usage']['completion_tokens']>0
        command(['models','unload','local/qwen-console'],admin['key'])
        assert command(['status'],admin['key'])['state']=='idle'
    run('headless-local-chat-load-unload',inference)
    def diagnostics():
        assert command(['hardware'])['logical_processors']>0
        assert command(['doctor'])['network_diagnostics_performed'] is False
    run('doctor-and-hardware-are-local-json',diagnostics)
    def key_lifecycle():
        assert 'key' not in command(['keys','inspect',reader['id']],admin['key'])
        rotated=command(['keys','rotate',reader['id']],admin['key']);secrets.append(rotated['key'])
        command(['models','list'],reader['key'],ok=False)
        assert command(['models','list'],rotated['key'])['data']
        command(['keys','revoke',rotated['id']],admin['key']);command(['models','list'],rotated['key'],ok=False)
        assert all('key' not in key for key in command(['keys','list'],admin['key'])['data'])
    run('console-key-inspect-rotate-revoke',key_lifecycle)
    def stop():
        assert command(['stop'],admin['key'])['stopping'];child.wait(timeout=20)
        assert child.returncode==0,{'stage':'authenticated-graceful-stop','exit_code':child.returncode}
    run('authenticated-graceful-stop',stop)
    if child.poll() is None:child.terminate();child.wait(timeout=10)
    child=launch()
    def restart():
        assert len(command(['models','list'],admin['key'])['data'])==1
        assert command(['status'],admin['key'])['offline']
        assert command(['stop'],admin['key'])['stopping'];child.wait(timeout=20)
        assert child.returncode==0,{'stage':'restart-graceful-stop','exit_code':child.returncode}
    run('restart-preserves-keys-models-and-offline-policy',restart)
    def privacy():
        log.flush()
        for path in [data/'server.json',*list((data/'logs').glob('*'))]:
            content=path.read_bytes();assert not any(secret.encode() in content for secret in secrets)
        assert list((data/'models').rglob('*.gguf'))==[]
    run('configuration-and-logs-do-not-store-secrets',privacy)
finally:
    if child is not None and child.poll() is None:child.terminate();child.wait(timeout=15)
    log.close();output.write_text(json.dumps(report,indent=2),encoding='utf8')
print(json.dumps({'pass':sum(x['status']=='PASS' for x in report['cases']),'fail':sum(x['status']=='FAIL' for x in report['cases'])}))
sys.exit(1 if any(x['status']=='FAIL' for x in report['cases']) else 0)
