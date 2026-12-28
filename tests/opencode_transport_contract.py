"""Installed-client wire probe: static loopback by default, explicit real GGUF opt-in."""
import argparse,json,os,re,subprocess,tempfile,threading,time
import urllib.request,urllib.error
from contextlib import ExitStack
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from pathlib import Path
from advanced_inference_validation import sha256,atomic_write_evidence
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--client',type=Path,required=True);p.add_argument('--output',type=Path,required=True)
p.add_argument('--shape',choices=['v1','v2'],default='v1')
p.add_argument('--canonical',action='store_true',help='Probe raw Alfred controls and omission of unsupported automatic effort')
p.add_argument('--generated',action='store_true',help='Use the production Alfred V1 overlay generator')
p.add_argument('--toggle-only',action='store_true',help='Synthetic runtime supports a thinking toggle, not effort')
p.add_argument('--automatic-title',action='store_true',help='Include the actual client auxiliary title request')
p.add_argument('--server',type=Path,help='Opt in to isolated real CUDA inference; no other GPU workload may run')
p.add_argument('--gguf',type=Path,help='Model for the real Server; controls come from actual runtime discovery')
p.add_argument('--variants',nargs='+',choices=['none','minimal','low','medium','high','max','xhigh','on','off'],help='Explicit capability subset to probe; unsupported values remain failures')
p.add_argument('--temperature',type=float,help='Explicit isolated build-agent temperature; assert the installed client transports it')
p.add_argument('--temperature-cap',choices=['generated','omitted'],default='generated',help='Omitted is a deliberate negative wire control, never production configuration')
p.add_argument('--exact-ready',action='store_true',help='Use an unambiguous public complete-answer fixture')
a=p.parse_args()
if a.output.exists():p.error('New output required')
if a.temperature is not None and not 0<=a.temperature<=2:p.error('Temperature must be finite and0..2')
if bool(a.server)!=bool(a.gguf) or a.server and not (a.generated and a.canonical):p.error('Real inference requires --server, --gguf, --generated and --canonical')
experiment=None
report=dict(fixture='loopback static response; no inference',usual_profile_modified=False,shape=a.shape,requests=[],runs=[],
 status='RUNNING',harness_sha256=sha256(Path(__file__)),client_sha256=sha256(a.client),
 visible_fixture='public_READY_exact_v2' if a.exact_ready else 'public_Reply_READY_legacy',
 configured_agent_temperature=a.temperature,temperature_cap_control=a.temperature_cap)
class Handler(BaseHTTPRequestHandler):
 def log_message(self,*unused):pass
 def do_GET(self):
  body=json.dumps(dict(object='list',data=[dict(id='public-fixture',object='model',owned_by='local')])).encode()
  self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
 def do_POST(self):
  body=json.loads(self.rfile.read(int(self.headers['Content-Length'])))
  row=dict(path=self.path,fields=sorted(body),model=body.get('model'),stream=body.get('stream'),message_roles=[v.get('role') for v in body.get('messages',[])],message_fields=sorted({k for v in body.get('messages',[]) for k in v}))
  for key in ['reasoning_effort','enable_thinking','max_tokens','max_completion_tokens','store','temperature']:
   value=body.get(key)
   if value is None or isinstance(value,(bool,int,float)) or key=='reasoning_effort' and value in ['none','minimal','low','medium','high','xhigh','max']:row[key]=value
  kwargs=body.get('chat_template_kwargs')
  if isinstance(kwargs,dict):row['chat_template_kwargs']={k:v for k,v in kwargs.items() if k=='enable_thinking' and isinstance(v,bool)}
  report['requests'].append(row)
  if experiment is not None:
   request=urllib.request.Request(experiment.base+self.path,json.dumps(body).encode(),{'Authorization':'Bearer '+inference_key,'Content-Type':'application/json'})
   try:response=urllib.request.urlopen(request,timeout=240)
   except urllib.error.HTTPError as error:response=error
   with response:
    row['upstream_status']=response.code
    self.send_response(response.code);self.send_header('Content-Type',response.headers.get('Content-Type','application/json'));self.end_headers()
    tail=b''
    while block:=response.read1(8192):
     tail=(tail+block)[-128:]
     if body.get('stream') and b'data: [DONE]' in tail:row['stream_done_observed']=True
     self.wfile.write(block);self.wfile.flush()
     if row.get('stream_done_observed'):break
   return
  if body.get('stream'):
   self.send_response(200);self.send_header('Content-Type','text/event-stream');self.end_headers()
   for delta,finish in [({'role':'assistant','content':'READY'},None),({},'stop')]:
    chunk=dict(id='chatcmpl-public-fixture',object='chat.completion.chunk',created=0,model='public-fixture',choices=[dict(index=0,delta=delta,finish_reason=finish)])
    self.wfile.write(('data: '+json.dumps(chunk)+'\n\n').encode())
   row['stream_done_observed']=True;self.wfile.write(b'data: [DONE]\n\n');self.wfile.flush()
  else:
   data=json.dumps(dict(id='chatcmpl-public-fixture',object='chat.completion',created=0,model='public-fixture',choices=[dict(index=0,message=dict(role='assistant',content='READY'),finish_reason='stop')],usage=dict(prompt_tokens=1,completion_tokens=1,total_tokens=2))).encode()
   self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
server=ThreadingHTTPServer(('127.0.0.1',0),Handler);threading.Thread(target=server.serve_forever,daemon=True).start()
try:
 with ExitStack() as cleanup:
  root=cleanup.enter_context(tempfile.TemporaryDirectory(prefix='alfred-opencode-wire-'))
  root=Path(root);env={k:v for k,v in os.environ.items() if not k.endswith('API_KEY') and not k.endswith('AUTH_TOKEN') and not k.startswith('OPENCODE_')}
  for key,name in [('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','data'),('XDG_CACHE_HOME','cache'),('XDG_STATE_HOME','state')]:
   folder=root/name;folder.mkdir();env[key]=str(folder)
  env.update(OPENCODE_DISABLE_MODELS_FETCH='true',OPENCODE_DISABLE_DEFAULT_PLUGINS='true',OPENCODE_DISABLE_FREE_MODELS='true',OPENCODE_DISABLE_AUTOUPDATE='true',ALFRED_WIRE_KEY='public-fixture-only')
  native_row=None
  if a.server:
   from types import SimpleNamespace
   from advanced_inference_validation import Experiment,sha256
   settings=SimpleNamespace(server=a.server.resolve(strict=True),gguf=a.gguf.resolve(strict=True),backend='cuda',profile='auto',gpu_layers=-1,batch=512,ubatch=256,threads=0,threads_batch=0,flash_attn=-1,cache_k='f16',cache_v='f16',context_limit=16384,timeout=240,max_tokens=512,thinking='on',reasoning_effort='low')
   experiment=Experiment(settings,root/'server','opencode-public-fixture');cleanup.callback(experiment.stop)
   experiment.start(16384)
   native_row=experiment.api('/v1/models/'+experiment.model_id)
   inference_key=experiment.api('/api/v1/keys',dict(name='OpenCode temporary inference fixture',scopes=['inference:execute'],allowed_models=[experiment.model_id],concurrency=1,rpm=20),expected=201)['key'];experiment.secrets.append(inference_key)
   report.update(fixture='isolated real Server and installed OpenCode CLI',binary_sha256=sha256(settings.server),model_sha256=sha256(settings.gguf),runtime_identity=experiment.api('/api/v1/system/status'),plan=experiment.plan)
  common=dict(limit=dict(context=8192,output=256))
  if a.shape=='v1':
   common.update(name='Public fixture',reasoning=True,variants={'high':{'reasoningEffort':'high'},'on':{'enable_thinking':True},'extra_on':{'extraBody':{'enable_thinking':True}}})
   if a.canonical:
    common['options']={'reasoning_effort':None,'enable_thinking':None}
    common['variants']={**{s:{'reasoning_effort':s} for s in ['none','minimal','low','medium','high','max','xhigh']},'on':{'enable_thinking':True},'off':{'enable_thinking':False}}
    if a.variants:common['variants']={s:common['variants'][s] for s in a.variants}
   config=dict(provider={'fixture':dict(npm='@ai-sdk/openai-compatible',name='Fixture',options=dict(baseURL=f'http://127.0.0.1:{server.server_port}/v1',apiKey='{env:ALFRED_WIRE_KEY}'),models={'public-fixture':common})},enabled_providers=['fixture'],model='fixture/public-fixture',small_model='fixture/public-fixture',permission={'*':'deny'},share='disabled')
  else:
   common['variants']=[dict(id='high',body=dict(reasoning_effort='high'))]
   config=dict(providers={'fixture':dict(package='@opencode/ai/providers/openai-compatible',settings=dict(baseURL=f'http://127.0.0.1:{server.server_port}/v1',apiKey='{env:ALFRED_WIRE_KEY}'),models={'public-fixture':common})})
  if a.generated:
   assert a.shape=='v1' and a.canonical
   import sys
   sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
   from opencode_models import model_overlay
   common=model_overlay(native_row or dict(id='public-fixture',context_length=8192,max_output_tokens=256,alfred=dict(context=dict(recommended_output=256),capabilities=dict(reasoning='effort',tool_calls=True,sampling_defaults=dict(temp='1.0'),controls=dict(enable_thinking=dict(supported=True),reasoning_effort=dict(supported=True,values=['low','medium','high','xhigh']))))),'v1')
   report['generator_sha256']=sha256(Path(__file__).resolve().parents[1]/'scripts/opencode_models.py')
   if a.toggle_only:
    common=model_overlay(dict(context_length=8192,max_output_tokens=256,alfred=dict(context=dict(recommended_output=256),capabilities=dict(reasoning='toggle',tool_calls=True,controls=dict(enable_thinking=dict(supported=True),reasoning_effort=dict(supported=False))))),'v1')
   config['provider']['fixture']['models']['public-fixture']=common
   report['generated_overlay']=True
  if native_row:
   config['provider']['fixture']['models']={experiment.model_id:common}
   config['model']=config['small_model']='fixture/'+experiment.model_id
  if a.temperature_cap=='omitted':common.pop('temperature',None)
  report['advertised_temperature_cap']=common.get('temperature')
  if a.temperature is not None:config['agent']={'build':{'temperature':a.temperature}}
  path=root/'client.json';path.write_text(json.dumps(config));env['OPENCODE_CONFIG']=str(path)
  for variant in (list(common['variants']) if a.shape=='v1' else ['high']):
   if a.generated and (common['variants'][variant].get('disabled') or a.variants and variant not in a.variants):continue
   before=len(report['requests']);start=time.monotonic()
   try:
    command=[str(a.client.resolve()),'run','--model',config.get('model','fixture/public-fixture'),'--variant',variant,'--format','json']
    # An explicit title isolates this wire test from the client's separate
    # title-generation request and its independent low-effort policy.
    if a.canonical and not a.automatic_title:command+=['--title','Public transport fixture']
    prompt='Return exactly READY as the complete visible answer. No punctuation, quotes, markdown or other words.' if a.exact_ready else 'Reply READY.'
    run=subprocess.run([*command,prompt],cwd=root,env=env,capture_output=True,text=True,timeout=300 if a.server else 40)
    diagnostic=run.stdout+run.stderr
    # Validate the completed visible assistant event, never an echoed prompt or
    # an incidental diagnostic containing the expected word. Do not persist text.
    events=[]
    for line in run.stdout.splitlines():
     try:event=json.loads(line)
     except ValueError:continue
     if isinstance(event,dict):events.append(event)
    visible_parts=[event['part'].get('text') or '' for event in events if event.get('type')=='text' and isinstance(event.get('part'),dict)]
    visible=''.join(visible_parts).strip()
    visible_match=visible=='READY'
    visible_class='exact' if visible_match else 'case_only' if visible.upper()=='READY' else 'format_only' if visible.strip(' .!\"\'`*_').upper()=='READY' else 'other'
    errors=sum(event.get('type')=='error' for event in events)
    report['runs'].append(dict(variant=variant,exit_code=run.returncode,seconds=time.monotonic()-start,requests=len(report['requests'])-before,unsupported_providers_config=bool(re.search('providers.*(?:unsupported|unrecognized)|(?:unsupported|unrecognized).*providers',diagnostic,re.I)),ready_seen=visible_match,error_events=errors,
     visible_parts=len(visible_parts),visible_characters=len(visible),visible_class=visible_class))
    if a.canonical:
     sent=report['requests'][before:]
     expected=('enable_thinking',variant=='on') if variant in ['on','off'] else ('reasoning_effort',variant)
     assert run.returncode==0 and any(r.get(expected[0])==expected[1] for r in sent),'Selected variant was not sent'
     if a.temperature is not None:
      expected_temperature=None if a.temperature_cap=='omitted' else a.temperature
      assert all(r.get('temperature')==expected_temperature for r in sent),'Installed client temperature transport differs from advertised capability'
     assert all(r.get('stream_done_observed') is True for r in sent if r.get('stream')),'Incomplete upstream SSE'
     assert visible_match and not errors,'Client did not receive the exact completed visible response'
     assert all(r.get('reasoning_effort') in [None,variant] for r in sent),'Client invented another effort'
   except subprocess.TimeoutExpired:
    report['runs'].append(dict(variant=variant,status='TIME_LIMIT',seconds=time.monotonic()-start))
    if a.canonical:raise AssertionError('Installed client exceeded transport deadline')
 if a.canonical:
  assert report['runs'],'No eligible variants exercised'
  if a.variants:assert set(a.variants)<={run['variant'] for run in report['runs']},'Requested variant is disabled or unavailable'
 report['status']='PASS' if a.canonical else 'OBSERVED'
except Exception as error:
 report.update(status='FAIL',error_type=type(error).__name__)
 raise
finally:
 server.shutdown();server.server_close();atomic_write_evidence(a.output,report)
print(json.dumps(report,indent=2))
