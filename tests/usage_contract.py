"""Real local tokenizer/stream usage and authenticated quota integration. No network upstream."""
from model_paths import existing_models_dir
import json, os, socket, sqlite3, subprocess, sys, tempfile, time, urllib.request, urllib.error
from pathlib import Path
exe=Path(sys.argv[1]).resolve(); output=Path(sys.argv[2]).resolve()
root=Path(tempfile.mkdtemp(prefix='alfred-usage-'))
env=dict(os.environ); env['PATH']='C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;'+env['PATH']
admin=json.loads(subprocess.check_output([str(exe),'keys','bootstrap','--data-dir',str(root)],env=env,text=True))
with socket.socket() as listener: listener.bind(('127.0.0.1',0));port=listener.getsockname()[1]
base=f'http://127.0.0.1:{port}'; model='local/qwen-test'
weights=existing_models_dir()/'Qwen3.5-9B-Q5_K_M.gguf'
report={'cases':[]}; log=open(str(output)+'.server.log','w',encoding='utf8'); child=None
def api(path,key,body=None,expected=200,stream=False):
    request=urllib.request.Request(base+path,data=None if body is None else json.dumps(body).encode(),
        headers={'Authorization':'Bearer '+key,'Content-Type':'application/json'})
    try: response=urllib.request.urlopen(request,timeout=180)
    except urllib.error.HTTPError as error: response=error
    assert response.status==expected,(path,response.status,response.read().decode())
    if stream:return response
    with response:return json.load(response)
def launch():
    process=subprocess.Popen([str(exe),'serve','--data-dir',str(root),'--port',str(port),'--backend','cuda','--offline',
        '--model',model+'='+str(weights)],env=env,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    for _ in range(300):
        assert process.poll() is None,'server stopped'
        try:
            with urllib.request.urlopen(base+'/health',timeout=1):return process
        except OSError:time.sleep(.1)
    raise AssertionError('readiness timeout')
def run(name,work):
    try:detail=work();report['cases'].append({'case':name,'status':'PASS','detail':detail})
    except Exception as error:report['cases'].append({'case':name,'status':'FAIL','error':str(error)})
    output.write_text(json.dumps(report,indent=2),encoding='utf8')
def create(name,scopes=None,**limits):
    return api('/api/v1/keys',admin['key'],{'name':name,'scopes':scopes or ['inference:execute','models:read','usage:read'],
        'allowed_models':[model],'rpm':600,**limits},201)
def body(tokens=64,stream=False):return {'model':model,'messages':[{'role':'user','content':'Private usage fixture: count from one to ten.'}],
    'temperature':0,'seed':0,'max_tokens':tokens,'stream':stream,**({'stream_options':{'include_usage':True}} if stream else {})}
def records(key):return api('/api/v1/usage',key['key'])['data']
try:
    child=launch();one=create('usage-one',concurrency=1);two=create('usage-two');tiny=create('tiny-quota',tokens_per_day=1)
    def json_counts():
        result=api('/v1/chat/completions',one['key'],body())
        row=next(row for row in records(one) if row['request_id']==result['id'])
        assert row['state']=='completed' and row['metrics']['usage_status']=='complete'
        for field in ['prompt_tokens','completion_tokens','total_tokens']:assert row['metrics'][field]==result['usage'][field]
        assert row['charged_tokens']==result['usage']['total_tokens']>0
        assert row['upstream_cost'] is None and row['cost_status']=='not_applicable'
        assert row['metrics']['queue_ms']>=0 and row['metrics']['model_load_ms']>0
        assert row['metrics']['decode_ms']>=0 and row['metrics']['processed_prompt_tokens']>=0
        return result['usage']
    run('actual-tokenizer-json-and-metrics',json_counts)
    def stream_counts():
        frames=[]
        with api('/v1/chat/completions',two['key'],body(stream=True),stream=True) as response:
            for line in response:
                if line.startswith(b'data: ') and line.strip()!=b'data: [DONE]':frames.append(json.loads(line[6:]))
        final=next(frame for frame in frames if frame.get('usage'))
        row=next(row for row in records(two) if row['request_id']==final['id'])
        assert row['metrics']['total_tokens']==final['usage']['total_tokens']==row['charged_tokens']
        assert len([row for row in records(two) if row['request_id']==final['id']])==1
        return final['usage']
    run('sse-settles-once-with-real-token-counts',stream_counts)
    def quota():
        result=api('/v1/chat/completions',tiny['key'],body(),429)
        assert result['error']['code']=='token_quota_exceeded'
        row=records(tiny)[0];assert row['charged_tokens']==0 and row['metrics']['usage_status']=='not_started'
    run('daily-reserve-rejects-before-generation',quota)
    def concurrency():
        response=api('/v1/chat/completions',one['key'],body(1500,True),stream=True)
        try:
            assert response.readline().startswith(b'data: ')
            result=api('/v1/chat/completions',one['key'],body(),429)
            assert result['error']['code']=='concurrency_limit_exceeded'
        finally:response.close()
        deadline=time.monotonic()+30
        while time.monotonic()<deadline:
            rows=records(one)
            if not any(row['state']=='active' for row in rows):break
            time.sleep(.1)
        assert not any(row['state']=='active' for row in rows)
        return {'released_after_disconnect':True}
    run('same-key-concurrency-and-disconnect-release',concurrency)
    def isolation():
        api('/api/v1/usage?key_id='+two['id'],one['key'],expected=403)
        api('/api/v1/usage?view=all',one['key'],expected=403)
        no_scope=create('no-usage',['models:read'])
        api('/api/v1/usage',no_scope['key'],expected=403)
        assert all(row['key_id']==one['id'] for row in records(one))
        assert api('/api/v1/usage?view=all',admin['key'])['summary']['requests']>=4
        api('/api/v1/usage?from=invalid',one['key'],expected=400)
    run('usage-ownership-admin-and-filter-validation',isolation)
    def privacy():
        with sqlite3.connect(root/'server.db') as database:
            stored=''.join(str(row) for row in database.execute('SELECT * FROM usage_records'))
        assert 'Private usage fixture' not in stored
        assert all(key['key'] not in stored for key in [admin,one,two,tiny])
    run('usage-contains-neither-content-nor-key-secrets',privacy)
    previous=api('/api/v1/usage',two['key'])['summary']
    api('/api/v1/system/stop',admin['key'],{});child.wait(timeout=15);child=launch()
    run('restart-preserves-accounting',lambda: previous==api('/api/v1/usage',two['key'])['summary'] or (_ for _ in ()).throw(AssertionError('usage changed')))
finally:
    if child is not None:
        try:api('/api/v1/system/stop',admin['key'],{});child.wait(timeout=15)
        except Exception:child.terminate();child.wait(timeout=15)
    log.close();output.write_text(json.dumps(report,indent=2),encoding='utf8')
print(json.dumps({'pass':sum(row['status']=='PASS' for row in report['cases']),'fail':sum(row['status']=='FAIL' for row in report['cases'])}))
sys.exit(int(any(row['status']=='FAIL' for row in report['cases'])))
