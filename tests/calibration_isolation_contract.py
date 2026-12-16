"""Real isolated administrative jobs: preferences, conflicts, cancellation, disconnect and crash recovery."""
import argparse
import concurrent.futures
import http.client
import json
import subprocess
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path)
p.add_argument('gguf',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cuda')
a=p.parse_args()
if a.output.exists():p.error('Use a new output')
a.server,a.gguf=a.server.resolve(strict=True),a.gguf.resolve(strict=True)
a.profile='auto';a.gpu_layers=0 if a.backend=='cpu' else -1
a.batch,a.ubatch,a.threads,a.threads_batch,a.flash_attn=512,64,0,0,-1
a.cache_k=a.cache_v='f16';a.context_limit,a.timeout,a.max_tokens=16384,240,96
report=dict(binary_sha256=sha256(a.server),backend=a.backend,cases={})
def save():a.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf8')
with tempfile.TemporaryDirectory(prefix='alfred-isolated-calibration-') as root:
 s=Experiment(a,Path(root)/'server','isolation')
 def api(path,body=None,method=None):
  req=urllib.request.Request(s.base+path,None if body is None else json.dumps(body).encode(),
   {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method=method)
  try:
   with urllib.request.urlopen(req,timeout=240) as r:return json.load(r)
  except urllib.error.HTTPError as error:
   return dict(http_status=error.code,error=json.load(error)['error'])
 def patch(body):return api(s.route+'/settings',body,'PATCH')
 def active():
  until=time.monotonic()+20
  while time.monotonic()<until:
   r=api(s.route+'/calibration')['last_run']
   if r and r['state']=='calibrating':return r
   time.sleep(.01)
  raise TimeoutError('Job did not become active')
 def settled():
  until=time.monotonic()+45
  while time.monotonic()<until:
   r=api(s.route+'/calibration')['last_run']
   if r['state'] not in ('calibrating','finalizing'):return r
   time.sleep(.05)
  raise TimeoutError('Job did not release its reservation')
 def conflict(path,body=None,method=None,code='calibration_busy'):
  r=api(path,body,method);assert r.get('http_status')==409 and r['error']['code']==code,r
 def snapshot():
  r=api(s.route);return dict(resources=r['resources'],revision=r['revision'],defaults=r['defaults'])
 def restart():
  s.stop();s.log=(s.state/'server.log').open('a',encoding='utf8')
  s.process=subprocess.Popen([str(a.server),'serve','--data-dir',str(s.state)],env=s.env,
   stdout=s.log,stderr=s.log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
  until=time.monotonic()+120
  while True:
   try:return s.api('/api/v1/system/status',timeout=1)
   except OSError:
    if time.monotonic()>until:raise TimeoutError('Restart')
    time.sleep(.1)
 try:
  s.start(8192,plan_only=True)
  assert s.api('/api/v1/system/status')['calibration_api']>=3
  patch(dict(n_ctx=8192,n_batch=512,n_ubatch=64))
  baseline=snapshot();run=s.route+'/calibration/run'
  with concurrent.futures.ThreadPoolExecutor(max_workers=1) as pool:
   future=pool.submit(api,run,dict(resources=dict(n_batch=256,n_ubatch=32)))
   job=active()
   assert job['isolation']=='ephemeral_resources' and job['initial_revision']==baseline['revision']
   assert snapshot()==baseline
   assert s.api('/api/v1/system/status')['state']=='calibrating'
   if s.api('/api/v1/system/status').get('model_configuration_api',0)>=2:
    view=s.api(s.route+'/configuration')
    assert view['revision']==baseline['revision'] and view['configuration']['n_ctx']['effective'] is None
    assert view['configuration']['n_batch']['configured']==512
    report['cases']['hybrid_metadata_hides_private_candidate']='PASS';save()
   conflict(s.route+'/settings',dict(n_batch=1024),'PATCH')
   conflict(s.route+'/load',{})
   conflict(s.route+'/unload',{})
   conflict(s.route,None,'DELETE')
   conflict(run,{})
   conflict('/v1/chat/completions',dict(model=s.model_id,messages=[dict(role='user',content='Public fixture')]))
   cancelled=api(s.route+'/calibration/cancel',{});assert cancelled['cancel_requested']
   assert future.result().get('http_status')==409
   assert settled()['state']=='cancelled' and snapshot()==baseline
  report['cases']['concurrent_operations_and_cancel']='PASS';save()
  passed=api(run,dict(resources=dict(n_batch=256,n_ubatch=32),expected_revision=baseline['revision']))
  assert passed['record']['resource_inputs']['n_batch']==256 and passed['record']['resource_inputs']['n_ubatch']==32
  assert snapshot()==baseline
  records=api(s.route+'/calibration')['records']
  report['cases']['success_without_preferences_mutation']='PASS';save()
  failed=api(run,dict(workload='code',max_completion_tokens=96))
  assert failed.get('http_status')==422 and snapshot()==baseline
  assert api(s.route+'/calibration')['records']==records
  report['cases']['quality_failure_preserves_state']='PASS';save()
  timed=api(run,dict(workload='long_document_retrieval',max_completion_tokens=512,timeout_seconds=1))
  assert timed.get('http_status')==409 and timed['error']['code']=='calibration_timeout',timed
  assert settled()['reason']=='calibration_timeout' and snapshot()==baseline
  report['cases']['bounded_timeout']='PASS';save()
  # Send without waiting for response headers, then disconnect the administrator.
  conn=http.client.HTTPConnection('127.0.0.1',s.port,timeout=240)
  conn.request('POST',run,json.dumps(dict(workload='long_document_retrieval',max_completion_tokens=512)),
   {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'})
  active();conn.close()
  assert settled()['reason']=='client_disconnected' and snapshot()==baseline
  report['cases']['client_disconnect']='PASS';save()
  conn=http.client.HTTPConnection('127.0.0.1',s.port,timeout=240)
  conn.request('POST',run,json.dumps(dict(resources=dict(n_batch=256,n_ubatch=32))),
   {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'})
  active();s.process.kill();s.process.wait(timeout=15);conn.close()
  restart()
  assert snapshot()==baseline
  recovered=api(s.route+'/calibration')
  assert recovered['last_run']['state']=='failed' and recovered['last_run']['reason']=='interrupted_restart'
  assert recovered['records']==records
  report['cases']['abrupt_exit_and_recovery']='PASS';save()
  base_record=api(run,{})['record']
  assert api(s.route+'/calibration')['state']=='valid'
  flag='GGML_OP_OFFLOAD_MIN_BATCH';original_env=s.env.get(flag)
  s.env[flag]='128' if original_env=='96' else '96'
  restart()
  assert api(s.route+'/calibration')['state']=='stale' and snapshot()==baseline
  if original_env is None:s.env.pop(flag,None)
  else:s.env[flag]=original_env
  restart()
  assert api(s.route+'/calibration')['state']=='valid'
  assert api(s.route+'/calibration')['record']==base_record
  report['cases']['native_environment_identity']='PASS';save()
  updated=patch(dict(display_name='Public concurrent update',if_revision=baseline['revision']))
  assert updated['revision']>baseline['revision']
  conflict(s.route+'/settings',dict(n_batch=1024,if_revision=baseline['revision']),'PATCH','configuration_conflict')
  conflict(run,dict(expected_revision=baseline['revision']),'POST','configuration_conflict')
  assert api(s.route)['display_name']=='Public concurrent update'
  report['cases']['revision_compare_and_swap']='PASS'
  report['status']='PASS'
 except Exception as error:
  report['error']=s.redact(str(error))[:600]
  raise
 finally:save();s.stop()
print(report.get('status','FAIL'))
