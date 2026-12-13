"""One real Server, three independent clients/keys. Explicit executable paths; no sibling dependency."""
from client_placement import configure_fixture
from model_paths import existing_models_dir
import argparse, concurrent.futures, json, os, socket, subprocess, tempfile, time, urllib.request, urllib.error
from pathlib import Path
from openai import OpenAI

parser=argparse.ArgumentParser();parser.add_argument('--server',required=True,type=Path);parser.add_argument('--cli',required=True,type=Path)
parser.add_argument('--desktop-contract',required=True,type=Path);parser.add_argument('--output',required=True,type=Path)
args=parser.parse_args();exe=args.server.resolve();output=args.output.resolve();root=Path(tempfile.mkdtemp(prefix='alfred-cross-client-'))
env=dict(os.environ);env['PATH']='C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;'+env['PATH']
backend=os.environ.get('ALFRED_TEST_BACKEND','cuda')
admin=json.loads(subprocess.check_output([str(exe),'keys','bootstrap','--data-dir',str(root)],env=env,text=True))
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
base=f'http://127.0.0.1:{port}';models={'local/inkling-cross':'Inkling-2-Mini-UD-IQ1_S.gguf','local/qwen-cross':'Qwen3.5-9B-Q5_K_M.gguf'}
weights=existing_models_dir();report={'backend':backend,'cases':[]};child=None
log=open(str(output)+'.server.log','w',encoding='utf8')
configure_fixture(exe, root, env, report)
def api(path,key,body=None,method=None,expected=200):
    request=urllib.request.Request(base+path,data=None if body is None else json.dumps(body).encode(),method=method,
        headers={'Authorization':'Bearer '+key,'Content-Type':'application/json'})
    try:response=urllib.request.urlopen(request,timeout=240)
    except urllib.error.HTTPError as error:response=error
    with response:
        value=json.load(response);assert response.status==expected,(path,response.status,value);return value
def launch():
    command=[str(exe),'serve','--data-dir',str(root),'--port',str(port),'--backend',backend,'--offline']
    for model,name in models.items():command+=['--model',model+'='+str(weights/name)]
    process=subprocess.Popen(command,env=env,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    for _ in range(600):
        assert process.poll() is None,'Server stopped'
        try:
            with urllib.request.urlopen(base+'/health',timeout=1):return process
        except OSError:time.sleep(.1)
    raise AssertionError('Readiness timeout')
def record(name,work):
    started=time.perf_counter()
    try:detail=work();report['cases'].append({'case':name,'status':'PASS','detail':detail,'elapsed_ms':(time.perf_counter()-started)*1000})
    except Exception as error:report['cases'].append({'case':name,'status':'FAIL','error':str(error),'elapsed_ms':(time.perf_counter()-started)*1000})
    output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
def create(name):return api('/api/v1/keys',admin['key'],{'name':name,'scopes':['inference:execute','models:read','usage:read'],'rpm':600},expected=201)
try:
    child=launch();keys={name:create(name) for name in ['sdk','cli','desktop']}
    assert len({key['id'] for key in keys.values()})==3
    client=OpenAI(base_url=base+'/v1',api_key=keys['sdk']['key'],timeout=240,max_retries=0)
    defaults={model.id:model.alfred['defaults'] for model in client.models.list()}
    for model in models:
        def sdk(model=model):
            messages=[{'role':'system','content':'You are a neutral test assistant.'},{'role':'user','content':'Say ready briefly.'}]
            result=client.chat.completions.create(model=model,messages=messages,temperature=0,seed=123,max_tokens=48)
            assert result.usage.prompt_tokens>0 and result.choices[0].finish_reason in ['stop','length']
            counted=api('/api/v1/tokenize',keys['sdk']['key'],{'model':model,'messages':messages,'max_tokens':48})
            assert counted['available'] and counted['prompt_tokens']==result.usage.prompt_tokens
            return {'model':model,'usage':result.usage.model_dump(),'exact_preflight':True}
        record(model+'-external-official-sdk',sdk)
        def cli(model=model):
            cli_env={**env,'ALFRED_BASE_URL':base+'/v1','ALFRED_API_KEY':keys['cli']['key'],'ALFRED_MODEL':model,
                'ALFRED_CLI_STATE_DIR':str(root/'cli-state'),'ALFRED_TEMPERATURE':'0','ALFRED_SEED':'7','ALFRED_MAX_TOKENS':'512'}
            result=subprocess.run(['node',str(args.cli.resolve()),'run','--json','--mode','read-only','--','hola'],env=cli_env,text=True,encoding='utf8',capture_output=True,timeout=240)
            assert result.returncode==0,(result.returncode,result.stderr[-1000:])
            detail=json.loads(result.stdout);assert detail['scope']=='conversation' and detail['answer'].strip(),'No CLI reply'
            rows=api('/api/v1/usage',keys['cli']['key'])['data']
            assert any(row['model']==model and row['state']=='completed' for row in rows)
            return {'output':result.stdout[:1600],'stderr':result.stderr[-300:]}
        record(model+'-official-cli-standard-transport',cli)
        def desktop(model=model):
            desktop_env={**env,'ALFRED_DESKTOP_DATA_DIR':str(root/('desktop-'+model.split('/')[1])),
                'ALFRED_TEST_URL':base+'/v1','ALFRED_TEST_DESKTOP_KEY':keys['desktop']['key'],'ALFRED_TEST_MODEL':model}
            desktop_env.pop('ALFRED_API_KEY',None)
            result=subprocess.run(['dotnet',str(args.desktop_contract.resolve()),'live'],env=desktop_env,text=True,encoding='utf8',capture_output=True,timeout=300)
            detail=json.loads(result.stdout)
            assert result.returncode==0,detail
            assert all(item['status']=='PASS' for item in detail['cases'])
            return detail
        record(model+'-desktop-production-services',desktop)
    def unchanged():
        current={model.id:model.alfred['defaults'] for model in client.models.list()}
        assert current==defaults,'Client sampling persisted to Server defaults'
        return {'distinct_keys':3,'defaults_unchanged':True}
    record('client-parameters-and-identities-remain-isolated',unchanged)
    def isolation():
        for name,key in keys.items():
            usage=api('/api/v1/usage',key['key']);assert usage['data'] and all(row['key_id']==key['id'] for row in usage['data'])
            api('/api/v1/usage?view=all',key['key'],expected=403)
            api('/api/v1/system/stop',key['key'],{},expected=403)
        return {name:api('/api/v1/usage',key['key'])['summary'] for name,key in keys.items()}
    record('all-three-clients-own-usage-and-no-server-stop-permission',isolation)
    def management():
        resident = api('/api/v1/system/status', admin['key'])['loaded_model']
        assert resident in models
        other = next(name for name in models if name != resident)
        busy = api('/api/v1/models/estimate', admin['key'], {'model_id':other}, expected=409)
        assert busy['error']['code'] == 'engine_busy'
        assert api('/api/v1/system/status', admin['key'])['loaded_model'] == resident
        api('/api/v1/models/estimate',admin['key'],{'model_size_bytes':-1},expected=400)
        api('/api/v1/system/settings',keys['desktop']['key'],{'model_idle_timeout_seconds':1},method='PATCH',expected=403)
        api('/api/v1/system/settings',admin['key'],{'model_idle_timeout_seconds':1},method='PATCH')
        deadline=time.monotonic()+10
        while time.monotonic()<deadline:
            status=api('/api/v1/system/status',admin['key'])
            if status['loaded_model'] is None:break
            time.sleep(.1)
        assert status['loaded_model'] is None,'Idle policy did not unload'
        estimate=api('/api/v1/models/estimate',admin['key'],{'model_id':other})
        assert 'serialized_weights_only_not_total_memory' in estimate['estimate']['reason_codes']
        assert estimate['estimate']['assessment'] == 'unknown'
        assert estimate['resource_plan']['allocation_verified'] is False
        assert api('/api/v1/tokenize',keys['sdk']['key'],{'model':next(iter(models)),'messages':[{'role':'user','content':'draft'}]})['available'] is False
        api('/api/v1/system/settings',admin['key'],{'model_idle_timeout_seconds':0},method='PATCH')
        return {'weight_size_is_not_an_allocation':True,'busy_model_preserved':True,
                'idle_policy_unloaded':True,'unloaded_tokenizer_is_unavailable':True}
    record('administration-estimates-idle-policy-and-honest-token-meter',management)
    before={name:api('/api/v1/usage',key['key'])['summary'] for name,key in keys.items()}
    api('/api/v1/system/stop',admin['key'],{});child.wait(timeout=20);child=launch()
    def restart():
        after={name:api('/api/v1/usage',key['key'])['summary'] for name,key in keys.items()}
        assert before==after
        assert api('/api/v1/system/settings',admin['key'])['model_idle_timeout_seconds']==0
        return {'all_keys_and_usage_survived':True}
    record('restart-preserves-all-clients-and-policy',restart)
finally:
    if child is not None:
        try:api('/api/v1/system/stop',admin['key'],{});child.wait(timeout=20)
        except Exception:child.terminate();child.wait(timeout=15)
    log.close();output.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf8')
print(json.dumps({'pass':sum(row['status']=='PASS' for row in report['cases']),'fail':sum(row['status']=='FAIL' for row in report['cases'])}))
sys_exit=1 if any(row['status']=='FAIL' for row in report['cases']) else 0
raise SystemExit(sys_exit)
