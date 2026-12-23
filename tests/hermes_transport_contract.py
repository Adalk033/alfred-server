"""Optional installed Hermes AIAgent component probe; static loopback, no inference."""
import argparse,json,os,subprocess,tempfile,threading,urllib.request,urllib.error
from contextlib import ExitStack
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from advanced_inference_validation import sha256,atomic_write_evidence

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--python',type=Path,required=True);p.add_argument('--source',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
 p.add_argument('--server',type=Path,help='Opt in to temporary real CUDA Server inference; run with no other GPU workload')
 p.add_argument('--gguf',type=Path,help='Native effort-capable model for real inference (for example GPT-OSS)')
 a=p.parse_args()
 if a.output.exists():p.error('New output required')
 if bool(a.server)!=bool(a.gguf):p.error('--server and --gguf must be used together')
 experiment=None
 report=dict(scope='installed AIAgent component, not full CLI or inference',usual_profile_modified=False,requests=[],
  status='RUNNING',harness_sha256=sha256(Path(__file__)),agent_source_sha256=sha256(a.source/'run_agent.py'))
 class Handler(BaseHTTPRequestHandler):
  def log_message(self,*args):pass
  def do_POST(self):
   body=json.loads(self.rfile.read(int(self.headers['Content-Length'])))
   assistants=[m for m in body.get('messages',[]) if m.get('role')=='assistant']
   report['requests'].append(dict(path=self.path,fields=sorted(body),reasoning_effort=body.get('reasoning_effort'),tools_count=len(body.get('tools',[])),assistant_fields=[sorted(m) for m in assistants],aliases_equal=[m.get('reasoning')==m.get('reasoning_content') for m in assistants if 'reasoning' in m and 'reasoning_content' in m]))
   if experiment is not None:
    request=urllib.request.Request(experiment.base+self.path,json.dumps(body).encode(),{'Authorization':'Bearer '+inference_key,'Content-Type':'application/json'})
    try:response=urllib.request.urlopen(request,timeout=240)
    except urllib.error.HTTPError as error:response=error
    with response:
     report['requests'][-1]['upstream_status']=response.code
     self.send_response(response.code);self.send_header('Content-Type',response.headers.get('Content-Type','application/json'));self.end_headers()
     tail=b''
     while block:=response.read1(8192):
      self.wfile.write(block);self.wfile.flush()
      tail=(tail+block)[-128:]
      if body.get('stream') and b'data: [DONE]' in tail:break
    return
   message=dict(role='assistant',content='READY',reasoning_content='Public synthetic fixture reasoning.')
   self.send_response(200)
   if body.get('stream'):
    self.send_header('Content-Type','text/event-stream');self.end_headers()
    for delta,finish in [(message,None),({},'stop')]:
     self.wfile.write(('data: '+json.dumps(dict(id='public-fixture',object='chat.completion.chunk',created=0,model='public-fixture',choices=[dict(index=0,delta=delta,finish_reason=finish)]))+'\n\n').encode())
    self.wfile.write(b'data: [DONE]\n\n');self.wfile.flush()
   else:
    data=json.dumps(dict(id='public-fixture',object='chat.completion',created=0,model='public-fixture',choices=[dict(index=0,message=message,finish_reason='stop')],usage=dict(prompt_tokens=20,completion_tokens=4,total_tokens=24))).encode()
    self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
 server=ThreadingHTTPServer(('127.0.0.1',0),Handler);threading.Thread(target=server.serve_forever,daemon=True).start()
 try:
  with ExitStack() as cleanup:
   folder=cleanup.enter_context(tempfile.TemporaryDirectory(prefix='alfred-hermes-wire-'))
   root=Path(folder);home=root/'profiles'/'fixture';home.mkdir(parents=True)
   (home/'config.yaml').write_text('model:\n  provider: custom\n  default: public-fixture\nagent:\n  max_turns: 2\n')
   env={k:v for k,v in os.environ.items() if not any(s in k.upper() for s in ['API_KEY','AUTH_TOKEN','HERMES','OPENAI','OPENROUTER','ANTHROPIC'])}
   env.update(HERMES_HOME=str(home),CUDA_VISIBLE_DEVICES='',HF_HUB_OFFLINE='1',TRANSFORMERS_OFFLINE='1',DO_NOT_TRACK='1')
   model='public-fixture'
   if a.server:
    from types import SimpleNamespace
    from advanced_inference_validation import Experiment
    settings=SimpleNamespace(server=a.server.resolve(strict=True),gguf=a.gguf.resolve(strict=True),backend='cuda',profile='auto',gpu_layers=-1,batch=512,ubatch=256,threads=0,threads_batch=0,flash_attn=-1,cache_k='f16',cache_v='f16',context_limit=8192,timeout=240,max_tokens=512,thinking='on',reasoning_effort='low')
    experiment=Experiment(settings,root/'server','hermes-public-fixture')
    cleanup.callback(experiment.stop)
    experiment.start(8192)
    model=experiment.model_id
    inference_key=experiment.api('/api/v1/keys',dict(name='Hermes temporary inference fixture',scopes=['inference:execute'],allowed_models=[model],concurrency=1,rpm=20),expected=201)['key']
    experiment.secrets.append(inference_key)
    report.update(scope='installed AIAgent component with real isolated Server inference; not full CLI',binary_sha256=sha256(settings.server),model_sha256=sha256(settings.gguf),runtime_identity=experiment.api('/api/v1/system/status'),plan=experiment.plan)
   # Guard every Python socket connection before importing production code.
   script='''import sys,socket,json,threading,asyncio
sys.path.insert(0,sys.argv[1])
port=int(sys.argv[2]); original=socket.socket.connect
original_ex=socket.socket.connect_ex
original_pair=socket.socketpair
pair_scope=threading.local()
def allowed(address):
 return isinstance(address,tuple) and address[0] in ('127.0.0.1','localhost','::1') and (address[1]==port or getattr(pair_scope,'internal',False))
def connect(sock,address):
 if not allowed(address):raise RuntimeError('Non-fixture network denied')
 return original(sock,address)
def connect_ex(sock,address):
 if not allowed(address):raise RuntimeError('Non-fixture network denied')
 return original_ex(sock,address)
def socketpair(*args,**kwargs):
 previous=getattr(pair_scope,'internal',False);pair_scope.internal=True
 try:return original_pair(*args,**kwargs)
 finally:pair_scope.internal=previous
socket.socket.connect=connect
socket.socket.connect_ex=connect_ex
socket.socketpair=socketpair
# Windows asyncio creates a private loopback socket pair for its self-pipe.
# Only the standard-library pair construction gets this scoped exception.
loop=asyncio.new_event_loop();loop.close()
from run_agent import AIAgent
agent=AIAgent(base_url=f'http://127.0.0.1:{port}/v1',api_key='public-fixture-only',provider='custom',model=sys.argv[4],enabled_toolsets=[],max_iterations=2,max_tokens=int(sys.argv[5]),reasoning_config={'enabled':True,'effort':'low'},quiet_mode=True,skip_context_files=True,skip_memory=True,skip_background_review=True,load_soul_identity=False,save_trajectories=False,cwd=sys.argv[3])
first=agent.run_conversation('Return exactly READY as the complete visible answer. No punctuation, quotes, markdown or other words.',system_message='Public transport fixture.')
second=agent.run_conversation('Again return exactly READY as the complete visible answer. No punctuation, quotes, markdown or other words.',system_message='Public transport fixture.',conversation_history=first['messages'])
verdict=[]
for result in (first,second):
 visible=result.get('final_response') or ''
 verdict.append(dict(result_fields=sorted(result),visible_characters=len(visible),visible_exact=isinstance(visible,str) and visible.strip()=='READY',
  completed=result.get('completed') is True,failed=result.get('failed') is True,partial=result.get('partial') is True,interrupted=result.get('interrupted') is True))
print('PUBLIC_RESULT_METADATA '+json.dumps(verdict))
assert all(row['visible_exact'] and row['completed'] and not (row['failed'] or row['partial'] or row['interrupted']) for row in verdict),'Visible response or completion contract did not match'
print('PUBLIC_FIXTURE_PASS')
'''
   child=root/'probe.py';child.write_text(script)
   run=subprocess.run([str(a.python.resolve()),'-I','-B',str(child),str(a.source.resolve()),str(server.server_port),str(root),model,'512' if a.server else '64'],env=env,cwd=root,capture_output=True,text=True,timeout=600 if a.server else 90)
   report.update(exit_code=run.returncode,component_pass='PUBLIC_FIXTURE_PASS' in run.stdout)
   for line in run.stdout.splitlines():
    if line.startswith('PUBLIC_RESULT_METADATA '):report['turn_results']=json.loads(line[len('PUBLIC_RESULT_METADATA '):])
   # Only exception class/module metadata; never publish raw client output.
   if run.returncode:
    import re
    report['exception_types']=re.findall(r'^([A-Za-z_][A-Za-z_0-9.]*(?:Error|Exception))(?::|$)',run.stderr,re.M)
    report['exception_frames']=[dict(module=Path(file).name,line=int(line),function=function) for file,line,function in re.findall(r'File "([^"]+)", line (\d+), in ([A-Za-z_<>.]+)',run.stderr)][-12:]
    report['missing_attributes']=re.findall(r"'([A-Za-z_0-9.]+)' object has no attribute '([A-Za-z_0-9]+)'",run.stderr)
   report['status']='PASS' if run.returncode==0 and len(report['requests'])>=2 and all(r['tools_count']==0 for r in report['requests']) and any(any(r['aliases_equal']) for r in report['requests']) else 'FAIL'
 except Exception as error:
  report.update(status='FAIL',error_type=type(error).__name__)
  raise
 finally:
  if experiment is not None:experiment.stop()
  server.shutdown();server.server_close();atomic_write_evidence(a.output,report)
 print(json.dumps(report,indent=2))
 if report['status']!='PASS':raise SystemExit(1)
if __name__=='__main__':main()
