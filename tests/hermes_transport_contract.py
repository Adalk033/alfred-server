"""Optional installed Hermes AIAgent component probe; static loopback, no inference."""
import argparse,json,os,subprocess,tempfile,threading
from pathlib import Path
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--python',type=Path,required=True);p.add_argument('--source',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
 a=p.parse_args()
 if a.output.exists():p.error('New output required')
 report=dict(scope='installed AIAgent component, not full CLI or inference',usual_profile_modified=False,requests=[])
 class Handler(BaseHTTPRequestHandler):
  def log_message(self,*args):pass
  def do_POST(self):
   body=json.loads(self.rfile.read(int(self.headers['Content-Length'])))
   assistants=[m for m in body.get('messages',[]) if m.get('role')=='assistant']
   report['requests'].append(dict(path=self.path,fields=sorted(body),reasoning_effort=body.get('reasoning_effort'),tools_count=len(body.get('tools',[])),assistant_fields=[sorted(m) for m in assistants],aliases_equal=[m.get('reasoning')==m.get('reasoning_content') for m in assistants if 'reasoning' in m and 'reasoning_content' in m]))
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
  with tempfile.TemporaryDirectory(prefix='alfred-hermes-wire-') as folder:
   root=Path(folder);home=root/'profiles'/'fixture';home.mkdir(parents=True)
   (home/'config.yaml').write_text('model:\n  provider: custom\n  default: public-fixture\nagent:\n  max_turns: 2\n')
   env={k:v for k,v in os.environ.items() if not any(s in k.upper() for s in ['API_KEY','AUTH_TOKEN','HERMES','OPENAI','OPENROUTER','ANTHROPIC'])}
   env.update(HERMES_HOME=str(home),CUDA_VISIBLE_DEVICES='',HF_HUB_OFFLINE='1',TRANSFORMERS_OFFLINE='1',DO_NOT_TRACK='1')
   # Guard every Python socket connection before importing production code.
   script='''import sys,socket,json
sys.path.insert(0,sys.argv[1])
port=int(sys.argv[2]); original=socket.socket.connect
def connect(sock,address):
 if not isinstance(address,tuple) or address[0] not in ('127.0.0.1','localhost') or address[1]!=port:raise RuntimeError('Non-fixture network denied')
 return original(sock,address)
socket.socket.connect=connect
from run_agent import AIAgent
agent=AIAgent(base_url=f'http://127.0.0.1:{port}/v1',api_key='public-fixture-only',provider='custom',model='public-fixture',enabled_toolsets=[],max_iterations=2,max_tokens=64,reasoning_config={'enabled':True,'effort':'low'},quiet_mode=True,skip_context_files=True,skip_memory=True,skip_background_review=True,load_soul_identity=False,save_trajectories=False,cwd=sys.argv[3])
first=agent.run_conversation('Reply READY.',system_message='Public transport fixture.')
second=agent.run_conversation('Reply READY again.',system_message='Public transport fixture.',conversation_history=first['messages'])
assert first.get('final_response')=='READY' and second.get('final_response')=='READY'
print('PUBLIC_FIXTURE_PASS')
'''
   child=root/'probe.py';child.write_text(script)
   run=subprocess.run([str(a.python.resolve()),'-I','-B',str(child),str(a.source.resolve()),str(server.server_port),str(root)],env=env,cwd=root,capture_output=True,text=True,timeout=90)
   report.update(exit_code=run.returncode,component_pass='PUBLIC_FIXTURE_PASS' in run.stdout)
   # Only exception class/module metadata; never publish raw client output.
   if run.returncode:
    import re
    report['exception_types']=re.findall(r'^([A-Za-z_][A-Za-z_0-9.]*(?:Error|Exception)):',run.stderr,re.M)
   report['status']='PASS' if run.returncode==0 and len(report['requests'])>=2 and all(r['tools_count']==0 for r in report['requests']) and any(any(r['aliases_equal']) for r in report['requests']) else 'FAIL'
 finally:
  server.shutdown();server.server_close();a.output.write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(report,indent=2))
 if report['status']!='PASS':raise SystemExit(1)
if __name__=='__main__':main()
