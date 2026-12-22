"""Temporary visual QA session. All credentials remain in memory/DPAPI, original profile untouched."""
import argparse, json, os, socket, subprocess, tempfile, time, urllib.request
from pathlib import Path
parser=argparse.ArgumentParser();parser.add_argument('--server',type=Path,required=True);parser.add_argument('--desktop',type=Path,required=True)
parser.add_argument('--contract',type=Path,required=True);parser.add_argument('--info',type=Path,required=True);parser.add_argument('--stop-file',type=Path,required=True)
parser.add_argument('--gguf',type=Path)
parser.add_argument('--second-gguf',type=Path,help='Existing secondary model for editing resources independently of the selected chat')
parser.add_argument('--key-catalog',type=int,choices=range(501),metavar='0..500',default=0)
parser.add_argument('--key-reader',action='store_true',help='Connect as a model reader without credential access')
parser.add_argument('--offline-client',action='store_true',help='Stop only this temporary server before opening Desktop')
parser.add_argument('--backend',choices=('cuda','cpu'),default='cuda')
args=parser.parse_args();root=Path(tempfile.mkdtemp(prefix='alfred-visual-qa-'));env=dict(os.environ)
env['PATH']='C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;'+env['PATH']
admin=json.loads(subprocess.check_output([str(args.server.resolve()),'keys','bootstrap','--data-dir',str(root/'server')],env=env,text=True))
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
base=f'http://127.0.0.1:{port}';model='local/visual-model';weights=(args.gguf or Path(os.environ['APPDATA'])/'Alfred/models/Qwen3.5-9B-Q5_K_M.gguf').resolve(strict=True)
def api(route,body=None):
    request=urllib.request.Request(base+route,data=None if body is None else json.dumps(body).encode(),headers={'Authorization':'Bearer '+admin['key'],'Content-Type':'application/json'})
    with urllib.request.urlopen(request,timeout=180) as response:return json.load(response)
models={model:weights}
if args.second_gguf:
    second=args.second_gguf.resolve(strict=True)
    if second==weights:parser.error('Secondary model must be a distinct existing file')
    models['local/visual-secondary']=second
command=[str(args.server.resolve()),'serve','--data-dir',str(root/'server'),'--port',str(port),'--backend',args.backend,'--offline']
for model_id,path in models.items():command+=['--model',model_id+'='+str(path)]
log=open(str(args.info)+'.log','w',encoding='utf8');desktop=None
server=subprocess.Popen(command,env=env,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
report={'isolated_profile':True,'original_profile_used':False,'base_url':base,'server_pid':server.pid,'root':str(root),'cases':[]}
report['registered_models']={model_id:path.name for model_id,path in models.items()}
report['initial_chat_model']=model
try:
    for _ in range(600):
        try:api('/v1/models');break
        except OSError:time.sleep(.1)
    permissions=['inference:execute','models:read','models:manage','models:download','models:delete',
                 'system:read','system:manage','keys:manage','usage:read','calibration:manage']
    ui_key=api('/api/v1/keys',{'name':'visual QA','scopes':['models:read'] if args.key_reader else permissions,'rpm':600})
    for i in range(args.key_catalog):
        row=api('/api/v1/keys',dict(name=f'Cliente {i+1:03}',application='SDK' if i%2 else 'CLI',
                scopes=['inference:execute','models:read'],allowed_models=[model],tokens_per_month=100000,
                tokens_per_day=5000,tokens_per_minute=1200,expires_at=int(time.time())+3600 if i%4==0 else 0))
        path='/api/v1/keys/'+row['id']
        if i%4==1:
            api(path+'/revoke',{})
        elif i%4==2:
            req=urllib.request.Request(base+path,method='PATCH',data=b'{"revision":1,"suspended":true}',
                headers={'Authorization':'Bearer '+admin['key'],'Content-Type':'application/json'})
            with urllib.request.urlopen(req,timeout=15) as response:
                assert json.load(response)['suspended']
    report.update(synthetic_clients=args.key_catalog,reader_only=args.key_reader,disconnected=args.offline_client)
    env.update({'ALFRED_DESKTOP_DATA_DIR':str(root/'desktop'),'ALFRED_TEST_URL':base+'/v1','ALFRED_TEST_MODEL':model,'ALFRED_TEST_DESKTOP_KEY':ui_key['key']})
    env.pop('ALFRED_API_KEY',None)
    prepared=subprocess.run(['dotnet',str(args.contract.resolve()),'prepare-ui'],env=env,capture_output=True,text=True)
    assert prepared.returncode==0,'Could not prepare isolated UI profile'
    env.pop('ALFRED_TEST_DESKTOP_KEY',None)
    if args.offline_client:
        api('/api/v1/system/stop',{})
        server.wait(timeout=20)
    desktop=subprocess.Popen([str(args.desktop.resolve())],env=env,stdout=log,stderr=log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    report['desktop_pid']=desktop.pid;report['running']=True
    args.info.write_text(json.dumps(report,indent=2),encoding='utf8');print('Isolated UI and Server started.',flush=True)
    deadline=time.monotonic()+7200
    while not args.stop_file.exists() and desktop.poll() is None and time.monotonic()<deadline:time.sleep(.2)
    if desktop.poll() is None:desktop.terminate();desktop.wait(timeout=10)
    if not args.offline_client: report['cases'].append({'case':'closing-desktop-leaves-server-alive','status':'PASS' if api('/health')['status']=='healthy' else 'FAIL'})
finally:
    if desktop is not None and desktop.poll() is None:desktop.terminate();desktop.wait(timeout=10)
    if server.poll() is None:
        try:api('/api/v1/system/stop',{});server.wait(timeout=20)
        except Exception:server.terminate();server.wait(timeout=10)
    report['running']=False;args.info.write_text(json.dumps(report,indent=2),encoding='utf8');log.close()
