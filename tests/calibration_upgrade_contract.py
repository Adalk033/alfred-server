"""Upgrade/rollback using one temporary store and key; preserve prior calibrations exactly."""
import argparse
import hashlib
import http.client
import json
import subprocess
import tempfile
import time
import urllib.request
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('old',type=Path)
p.add_argument('new',type=Path)
p.add_argument('gguf',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cuda')
p.add_argument('--old-schema',type=int,default=4)
p.add_argument('--new-schema',type=int,default=5)
p.add_argument('--interrupt-before-rollback',action='store_true')
p.add_argument('--persist-objective',choices=['balanced','max_context','low_latency','generation_throughput','prompt_throughput','low_memory','conservative_quality'],
               help='Persist a selector preference; negotiate whether rollback can reuse its verified old record or must reject it safely')
a=p.parse_args()
if a.output.exists():p.error('Use a new output')
a.old,a.new,a.gguf=[x.resolve(strict=True) for x in (a.old,a.new,a.gguf)]
a.server=a.old;a.profile='auto';a.gpu_layers=0 if a.backend=='cpu' else -1
a.batch,a.ubatch,a.threads,a.threads_batch,a.flash_attn=512,64,0,0,-1
a.cache_k=a.cache_v='f16'
a.context_limit,a.timeout,a.max_tokens=16384,240,96
report=dict(old_binary_sha256=sha256(a.old),new_binary_sha256=sha256(a.new),backend=a.backend,
            harness_sha256=sha256(Path(__file__)),scope='one temporary store and key; habitual profile unchanged')
with tempfile.TemporaryDirectory(prefix='alfred-calibration-upgrade-') as root:
 s=Experiment(a,Path(root)/'server','upgrade')
 def restart(binary):
  s.stop();s.log=(s.state/'server.log').open('a',encoding='utf8')
  s.process=subprocess.Popen([str(binary),'serve','--data-dir',str(s.state)],env=s.env,
   stdout=s.log,stderr=s.log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
  until=time.monotonic()+120
  while True:
   try:return s.api('/api/v1/system/status',timeout=1)
   except OSError:
    if time.monotonic()>until:raise TimeoutError('Restart')
    time.sleep(.1)
 try:
  s.start(8192,plan_only=True)
  values=dict(n_batch=256,n_ubatch=64,n_ctx=8192,n_gpu_layers=a.gpu_layers)
  req=urllib.request.Request(s.base+s.route+'/settings',json.dumps(values).encode(),
   {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method='PATCH')
  with urllib.request.urlopen(req,timeout=240) as r:json.load(r)
  preferences=s.api(s.route)['resources']
  old=s.api(s.route+'/calibration/run',{})['record']
  assert old['measurement_schema']==a.old_schema
  fingerprint=hashlib.sha256(json.dumps(old,sort_keys=True).encode()).hexdigest()
  status=restart(a.new)
  report['new_identity']={k:status.get(k) for k in ('version','source_revision','binary_sha256')}
  state=s.api(s.route+'/calibration')
  assert state['records']==[old] and state['state']=='stale'
  assert s.api(s.route)['resources']==preferences
  report.update(old_record_preserved=True,legacy_preferences_preserved=True,
   old_record_fingerprint=fingerprint,old_record_not_promoted=True)
  if a.persist_objective:
   req=urllib.request.Request(s.base+s.route+'/settings',json.dumps(dict(optimization_objective=a.persist_objective)).encode(),
    {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method='PATCH')
   with urllib.request.urlopen(req,timeout=240) as response:json.load(response)
   preferences=s.api(s.route)['resources']
   assert preferences['optimization_objective']==a.persist_objective
   report['persisted_new_objective']=a.persist_objective
  new=s.api(s.route+'/calibration/run',{})['record']
  assert new['measurement_schema']==a.new_schema
  assert len(s.api(s.route+'/calibration')['records'])==2
  if a.interrupt_before_rollback:
   conn=http.client.HTTPConnection('127.0.0.1',s.port,timeout=240)
   conn.request('POST',s.route+'/calibration/run',json.dumps(dict(workload='long_document_retrieval',max_completion_tokens=512)),
    {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'})
   until=time.monotonic()+20
   while s.api(s.route+'/calibration')['last_run']['state']!='calibrating':
    if time.monotonic()>until:raise TimeoutError('Job did not become active')
    time.sleep(.01)
   s.process.kill();s.process.wait(timeout=15);conn.close()
  status=restart(a.old)
  report['rollback_identity']={k:status.get(k) for k in ('version','source_revision','binary_sha256')}
  state=s.api(s.route+'/calibration')
  selector_supported=status.get('calibration_selection_api',0)>=1
  report['rollback_selector_api']=status.get('calibration_selection_api')
  if a.persist_objective and not selector_supported:
   # A runtime without Selection API does not erase this unknown preference from its
   # identity. Rejecting old measurements is safe; silently promoting is not.
   assert state['state']=='stale' and state['record'] is None
   assert old in state['records'] and new in state['records']
   report['rollback_unknown_preference_fallback']='stale_no_promotion'
  else:
   assert state['state']=='valid' and state['record']==old
   if a.persist_objective:
    report['rollback_recognized_objective']='old_verified_record_reused'
  assert len(state['records'])==2 and s.api(s.route)['resources']==preferences
  if a.interrupt_before_rollback:
   assert state['last_run']['state']=='failed' and state['last_run']['reason']=='interrupted_restart'
   report['interrupted_job_recovered_by_old_binary']=True
  report['rollback_old_calibration_selected']=state['record']==old
  result=s.api('/v1/chat/completions',dict(model=s.model_id,seed=42,temperature=0,max_completion_tokens=256,
   messages=[dict(role='user',content='Return only this JSON object: {"identifier":"ALFA121"}')],
   response_format=dict(type='json_schema',json_schema=dict(name='public_rollback',strict=True,
    schema=dict(type='object',properties=dict(identifier=dict(type='string',enum=['ALFA121'])),
      required=['identifier'],additionalProperties=False)))))
  choice=result['choices'][0]
  assert choice['finish_reason']=='stop' and json.loads(choice['message']['content'])==dict(identifier='ALFA121')
  report.update(rollback_generation='PASS',same_key_and_database=True,credentials_database_restored=False)
  if a.persist_objective:
   restart(a.new)
   assert s.api(s.route)['resources']==preferences
   restored=s.api(s.route+'/calibration')
   assert restored['state']=='valid' and restored['record']==new
   report['reupgrade_objective_and_calibration_preserved']=True
  report['status']='PASS'
 except Exception as error:
  report.update(status='FAIL',error_type=type(error).__name__)
  report['error']=s.redact(str(error))[:500]
  raise
 finally:
  a.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf8');s.stop()
print(report.get('status','FAIL'))
