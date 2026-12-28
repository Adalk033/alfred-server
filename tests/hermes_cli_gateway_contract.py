"""Installed Hermes CLI + foreground gateway, isolated loopback inference only.

No tools, plugins, cron, messaging adapters, usual profiles or saved reasoning.
Both Hermes processes belong to this bank and are stopped before deleting data.
"""
import argparse,json,os,socket,subprocess,tempfile,threading,time,urllib.request,urllib.error
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from types import SimpleNamespace
from contextlib import ExitStack
from advanced_inference_validation import Experiment,sha256,atomic_write_evidence


def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ['python','source','server','gguf','output']:p.add_argument('--'+name,type=Path,required=True)
 a=p.parse_args()
 if a.output.exists():p.error('New output required')
 report=dict(status='RUNNING',scope='Installed full CLI and own foreground sessions-only gateway; synthetic two-turn text fixture',
  harness_sha256=sha256(Path(__file__)),agent_source_sha256=sha256(a.source/'run_agent.py'),
  binary_sha256=sha256(a.server),model_sha256=sha256(a.gguf),usual_profile_modified=False,requests=[],turns=[])
 report['agent_source_revision']=subprocess.check_output(['git','-C',str(a.source),'rev-parse','HEAD'],text=True).strip()
 report['agent_source_tracked_clean']=not bool(subprocess.check_output(['git','-C',str(a.source),'status','--porcelain','--untracked-files=no'],text=True).strip())
 if os.name=='nt':
  import ctypes
  report['windows_elevated']=bool(ctypes.windll.shell32.IsUserAnAdmin())
 experiment=None;gateway=None;proxy=None
 def stop_tree(process,label):
  if process is None or process.poll() is not None:return
  if os.name=='nt':
   # Windows venv python.exe can launch a second interpreter. Terminating only
   # its parent leaves the actual gateway alive. The root PID is our still-live
   # Popen child, never a PID discovered from the user's installed gateway.
   stopped=subprocess.run(['taskkill','/PID',str(process.pid),'/T','/F'],capture_output=True,timeout=15)
   report[label+'_tree_stop_exit_code']=stopped.returncode
  else:process.terminate()
  try:process.wait(timeout=15)
  except subprocess.TimeoutExpired:process.kill();process.wait(timeout=5)
 try:
  with ExitStack() as cleanup:
   folder=cleanup.enter_context(tempfile.TemporaryDirectory(prefix='alfred-hermes-cli-'))
   root=Path(folder);home=root/'home';home.mkdir()
   env={k:v for k,v in os.environ.items() if not any(s in k.upper() for s in ['API_KEY','AUTH_TOKEN','HERMES','OPENAI','OPENROUTER','ANTHROPIC'])}
   env.update(HERMES_HOME=str(home),CUDA_VISIBLE_DEVICES='',HF_HUB_OFFLINE='1',TRANSFORMERS_OFFLINE='1',DO_NOT_TRACK='1',PYTHONDONTWRITEBYTECODE='1')
   # Reserve a loopback listener address without inspecting another gateway.
   with socket.socket() as bound:
    bound.bind(('127.0.0.1',0));gateway_port=bound.getsockname()[1]
   (home/'config.yaml').write_text('webapp:\n  host: 127.0.0.1\n  port: '+str(gateway_port)+'\nagent:\n  max_turns: 2\n',encoding='utf-8')
   settings=SimpleNamespace(server=a.server.resolve(strict=True),gguf=a.gguf.resolve(strict=True),backend='cuda',profile='auto',gpu_layers=-1,batch=512,ubatch=256,threads=0,threads_batch=0,flash_attn=-1,cache_k='f16',cache_v='f16',context_limit=32768,timeout=240,max_tokens=512,thinking='on',reasoning_effort='low')
   experiment=Experiment(settings,root/'server','hermes-cli-public-fixture')
   cleanup.callback(experiment.stop)
   try:
    experiment.start(32768)
   except Exception:
    # Before inference no generated reasoning exists. Preserve only bounded
    # resource/load diagnostics from this owned fixture before cleanup.
    import re
    experiment.log.flush()
    lines=(experiment.state/'server.log').read_text(errors='replace').splitlines()
    report['last_advisory_plan']=getattr(experiment,'plan',None)
    report['resource_diagnostic']=[experiment.redact(line)[:600] for line in lines if re.search('failed|error|allocat|buffer size|memory|offload|n_ctx',line,re.I)][-65:]
    raise
   key=experiment.api('/api/v1/keys',dict(name='Hermes CLI temporary fixture',scopes=['inference:execute'],allowed_models=[experiment.model_id],concurrency=1,rpm=20),expected=201)['key'];experiment.secrets.append(key)
   report.update(runtime_identity=experiment.api('/api/v1/system/status'),plan=experiment.plan)
   class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args):pass
    def do_POST(self):
     body=json.loads(self.rfile.read(int(self.headers['Content-Length'])))
     assistants=[m for m in body.get('messages',[]) if m.get('role')=='assistant']
     row=dict(path=self.path,fields=sorted(body),tools_count=len(body.get('tools',[])),reasoning_effort=body.get('reasoning_effort'),temperature=body.get('temperature'),
      assistant_fields=[sorted(m) for m in assistants],aliases_equal=[m.get('reasoning')==m.get('reasoning_content') for m in assistants if 'reasoning' in m and 'reasoning_content' in m])
     report['requests'].append(row)
     if body.get('tools'):
      row['blocked_tools']=True;self.send_error(400);return
     request=urllib.request.Request(experiment.base+self.path,json.dumps(body).encode(),{'Authorization':'Bearer '+key,'Content-Type':'application/json'})
     try:response=urllib.request.urlopen(request,timeout=240)
     except urllib.error.HTTPError as error:response=error
     with response:
      row['upstream_status']=response.code
      self.send_response(response.code);self.send_header('Content-Type',response.headers.get('Content-Type','application/json'));self.end_headers()
      tail=b''
      while block:=response.read1(8192):
       self.wfile.write(block);self.wfile.flush();tail=(tail+block)[-128:]
       if body.get('stream') and b'data: [DONE]' in tail:break
   proxy=ThreadingHTTPServer(('127.0.0.1',0),Handler);threading.Thread(target=proxy.serve_forever,daemon=True).start()
   # Both foreground gateway and CLI use this launcher. Only these two ports
   # are connectable; stdlib socketpair has a scoped Windows asyncio exception.
   launcher=root/'launch.py';launcher.write_text('''import sys,socket,threading,runpy,os
source,ports=os.environ['ALFRED_PROBE_SOURCE'],{int(p) for p in os.environ['ALFRED_PROBE_PORTS'].split(',')}
sys.path.insert(0,source)
connect,connect_ex,pair=socket.socket.connect,socket.socket.connect_ex,socket.socketpair
scope=threading.local()
def allowed(address):
 return isinstance(address,tuple) and address[0] in ('127.0.0.1','localhost','::1') and (address[1] in ports or getattr(scope,'internal',False))
def guarded(sock,address):
 if not allowed(address):raise RuntimeError('Non-fixture network denied')
 return connect(sock,address)
def guarded_ex(sock,address):
 if not allowed(address):raise RuntimeError('Non-fixture network denied')
 return connect_ex(sock,address)
def socketpair(*args,**kwargs):
 previous=getattr(scope,'internal',False);scope.internal=True
 try:return pair(*args,**kwargs)
 finally:scope.internal=previous
socket.socket.connect=guarded;socket.socket.connect_ex=guarded_ex;socket.socketpair=socketpair
# Hermes may re-exec argv[0] during gateway startup. Keep this real launcher
# path so the restarted interpreter retains both the guard and normal CLI args.
sys.argv[0]=__file__
if 'gateway' in sys.argv[1:] and 'run' in sys.argv[1:]:
 import faulthandler
 # A bounded startup hang trace contains frames only, never locals, prompts,
 # model reasoning, credentials, tensors or KV data.
 faulthandler.dump_traceback_later(45,repeat=False)
runpy.run_module('hermes_cli.main',run_name='__main__')
''',encoding='utf-8')
   env.update(ALFRED_PROBE_SOURCE=str(a.source.resolve()),ALFRED_PROBE_PORTS=f'{proxy.server_port},{gateway_port}')
   command=[str(a.python.resolve()),'-I','-B','-u',str(launcher)]
   with (root/'gateway.log').open('w',encoding='utf-8') as log:
    gateway=subprocess.Popen([*command,'gateway','run','--sessions-only','--listen',f'127.0.0.1:{gateway_port}','--external-supervisor','--quiet'],cwd=root,env=env,stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
    try:
     gateway_started=time.monotonic();deadline=gateway_started+90
     while time.monotonic()<deadline:
      if gateway.poll() is not None:raise RuntimeError('Foreground gateway exited before listener readiness')
      try:
       with socket.create_connection(('127.0.0.1',gateway_port),timeout=0.2):break
      except OSError:time.sleep(0.2)
     else:raise TimeoutError('Foreground gateway listener deadline')
     report['gateway_ready_seconds']=time.monotonic()-gateway_started
     session=None
     for turn in range(2):
      args=['--cli','chat','--format','stream-json','--oneshot','-q','Return exactly READY as the complete visible answer. No punctuation, quotes, markdown or other words.']
      if session:args+=['--resume',session]
      else:args+=['--safe-mode','--provider','custom','--model',experiment.model_id,'--base-url',f'http://127.0.0.1:{proxy.server_port}/v1','--api-key','public-fixture-only','--reasoning','low','--toolsets','','--max-turns','2']
      client=subprocess.Popen([*command,*args],cwd=root,env=env,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True,encoding='utf-8',errors='replace',creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
      try:
       stdout,stderr=client.communicate(timeout=300)
      except subprocess.TimeoutExpired:
       stop_tree(client,'own_cli');client.communicate(timeout=5);raise TimeoutError('CLI deadline')
      finally:stop_tree(client,'own_cli')
      events=[]
      for line in stdout.splitlines():
       try:event=json.loads(line)
       except ValueError:continue
       if isinstance(event,dict):events.append(event)
      results=[event for event in events if event.get('type')=='result']
      result=results[0] if len(results)==1 else {}
      row=dict(exit_code=client.returncode,result_events=len(results),visible_exact=(result.get('text') or '').strip()=='READY',
       tools_observed=any(event.get('type') in ['tool_use','tool_result'] for event in events),
       session_present=bool(result.get('session_id')),session_reused=turn==0 or result.get('session_id')==session,error_present=bool(result.get('error')))
      report['turns'].append(row)
      if result.get('error') and not report['requests']:
       # Before any upstream call there can be no generated model reasoning.
       # This bounded startup diagnostic is still excluded from public evidence.
       report['startup_error']=experiment.redact(str(result['error']))[:800]
      if client.returncode:
       import re
       report['cli_exception_types']=re.findall(r'^([A-Za-z_][A-Za-z_0-9.]*(?:Error|Exception))(?::|$)',stderr,re.M)
      assert client.returncode==0 and result.get('exit_code')==0 and row['visible_exact'] and row['session_present'] and row['session_reused'] and not row['tools_observed'] and not row['error_present'],'CLI result contract failed'
      session=result['session_id']
     chats=[r for r in report['requests'] if r['path']=='/v1/chat/completions']
     assert len(chats)>=2 and all(r.get('upstream_status')==200 and r['tools_count']==0 and r['reasoning_effort']=='low' for r in chats)
     report['status']='PASS'
    finally:
     stop_tree(gateway,'own_gateway')
     report['own_gateway_stopped']=gateway.poll() is not None
     report['gateway_exit_code']=gateway.returncode
     gateway=None
     log.flush()
     # Retain exception class names only; never persist prompts or reasoning.
     import re
     report['gateway_exception_types']=re.findall(r'^([A-Za-z_][A-Za-z_0-9.]*(?:Error|Exception))(?::|$)',(root/'gateway.log').read_text(errors='replace'),re.M)
     diagnostic=(root/'gateway.log').read_text(errors='replace')
     if not any(row['path']=='/v1/chat/completions' for row in report['requests']):
      report['gateway_pre_inference_diagnostic']=[experiment.redact(line)[:600] for line in diagnostic.splitlines()[-50:]]
     report['gateway_exception_frames']=[dict(module=Path(file).name,line=int(line),function=function) for file,line,function in re.findall(r'File "([^"]+)", line (\d+), in ([A-Za-z_<>.]+)',diagnostic)][-12:]
     if not report['requests']:
      errors=re.findall(r'^[A-Za-z_][A-Za-z_0-9.]*(?:Error|Exception):[^\n]*',diagnostic,re.M)
      report['gateway_startup_error']=experiment.redact(errors[-1])[:800] if errors else None
 except Exception as error:
  report.update(status='FAIL',error_type=type(error).__name__,stage_error=str(error) if str(error) in ['Foreground gateway exited before listener readiness','Foreground gateway listener deadline','CLI result contract failed'] else 'Bank exception')
  import traceback
  report['bank_exception_frames']=[dict(module=Path(f.filename).name,line=f.lineno,function=f.name) for f in traceback.extract_tb(error.__traceback__)]
  if not report['requests'] and experiment is not None:
   report['pre_inference_error']=experiment.redact(str(error))[:1500]
 finally:
  stop_tree(gateway,'own_gateway')
  if experiment is not None:experiment.stop()
  if proxy is not None:proxy.shutdown();proxy.server_close()
  atomic_write_evidence(a.output,report)
 print(json.dumps(dict(status=report['status'],output=str(a.output),error_type=report.get('error_type'))))
 if report['status']!='PASS':raise SystemExit(1)


if __name__=='__main__':main()
