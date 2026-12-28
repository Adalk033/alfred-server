"""Task-specific calibration, held-out quality, retention and measured-context selection."""
import argparse
import json
import subprocess
import tempfile
import time
import urllib.request
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path)
p.add_argument('gguf',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cuda')
p.add_argument('--profile',choices=['auto','performance'],default='performance')
p.add_argument('--workloads',nargs='+',choices=['short_chat','document_retrieval','code','structured_output','long_chat','long_document_retrieval','code_analysis','reasoning','tool_roundtrip'],
               default=['short_chat','document_retrieval','code','structured_output'])
p.add_argument('--budget',type=int,choices=[96,192,256,512],default=96)
p.add_argument('--selection-context',choices=['automatic','fixed'],default='automatic',help='Keep8192 to validate an exact measured execution, or probe automatic context selection')
p.add_argument('--automatic-parameters',nargs='+',choices=['n_batch','n_ubatch','n_threads','n_threads_batch','cache_type_k','cache_type_v'])
args=p.parse_args()
if args.output.exists():p.error('Use a new output')
args.server,args.gguf=args.server.resolve(strict=True),args.gguf.resolve(strict=True)
args.gpu_layers=0 if args.backend=='cpu' else -1
args.batch,args.ubatch,args.threads,args.threads_batch,args.flash_attn=512,64,0,0,-1
args.cache_k=args.cache_v='f16'
args.context_limit,args.timeout,args.max_tokens=16384,240,96
report=dict(binary_sha256=sha256(args.server),model=args.gguf.name,profile=args.profile,budget=args.budget,
            harness_sha256=sha256(Path(__file__)),records={},selections={},rejected_workloads={})
def save():args.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf8')
with tempfile.TemporaryDirectory(prefix='alfred-calibration-workloads-') as root:
 s=Experiment(args,Path(root)/'server','workloads')
 def patch(value):
  req=urllib.request.Request(s.base+s.route+'/settings',json.dumps(value).encode(),
   {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method='PATCH')
  with urllib.request.urlopen(req,timeout=240) as r:json.load(r)
 try:
  report['initial_plan']=s.start(8192,plan_only=True)
  identity=s.api('/api/v1/system/status')
  report['runtime_identity']={k:identity.get(k) for k in ('version','source_revision','binary_sha256','calibration_execution_api')}
  model_manifest=s.api(s.route)
  report['model_identity']={k:model_manifest.get(k) for k in ('sha256','hash_kind')}
  expected_schema=7 if identity.get('calibration_execution_api')==1 else 6
  patch(dict(load_profile=args.profile,n_ctx=8192,calibration_budget=args.budget))
  if args.automatic_parameters:
   patch(dict(automatic_parameters=args.automatic_parameters))
   report['automatic_parameters']=args.automatic_parameters
  report['resources_before']=s.api('/api/v1/system/resources')
  route=s.route+'/calibration'
  reader=s.key('no calibration permission')['key']
  s.api(route+'/run',dict(workload='code'),key=reader,expected=403)
  s.api(route+'/run',dict(workload='unsupported'),expected=400)
  s.api(route+'/run',dict(workload='code',unknown=True),expected=400)
  for workload in args.workloads:
   try:r=s.api(route+'/run',dict(workload=workload,max_completion_tokens=args.budget))['record']
   except RuntimeError as error:
    problem=json.loads(str(error))
    assert problem['http_status']==422 and problem['body']['error']['code']=='calibration_quality_failed',problem
    state=s.api(route)
    assert len(state['records'])==len(report['records'])
    report['rejected_workloads'][workload]=dict(quality='FAIL',last_run=state['last_run'])
    save();continue
   report['records'][workload]=r;save()
   assert r['measurement_schema']==expected_schema and r['workload']==workload
   assert s.api(route)['last_run']['measurement_schema']==expected_schema
   assert r['verified_repetitions']==5 and r['validation_repetitions']==1
   assert r['validation_status']=='held_out_pass' and r['validated_max_context_length'] is None
   assert all(v['cached_prompt_tokens']==0 and v['quality']=='exact_match' for v in r['samples'])
   assert r['prefill_tps_median']>0 and r['ttft_ms_median']>=0
   if workload=='tool_roundtrip':
    held=s.api(route)['last_run']['quality_checks']['tool_roundtrip']
    for evidence in [sample['tool_roundtrip'] for sample in r['samples']]+[held]:
     assert evidence['arguments_semantic'] and evidence['continuation_protocol'] and evidence['continuation_exact_match']
     assert evidence['tools_executed'] is False and evidence['total_output_budget']==args.budget
  assert report['records'] and len(s.api(route)['records'])==len(report['records'])
  s.api(s.route+'/unload',{})
  for task in args.workloads:
   selection_context=8192 if args.selection_context=='fixed' else 0
   patch(dict(calibration_workload=task,n_ctx=selection_context))
   selected=s.api(route)
   if task in report['rejected_workloads']:
    assert selected['state']!='valid'
    report['selections'][task]=dict(state=selected['state'],rejected_quality_not_promoted=True)
    continue
   assert selected['state']=='valid' and selected['record']['workload']==task
   report['selections'][task]=dict(criterion=selected['selection_criterion'],workload=selected['workload'])
   s.api(s.route+'/load',{})
   plan=s.api(s.route+'/plan')
   report['selections'][task]['plan']={k:v for k,v in plan.items() if k!='configuration'};save()
   assert (plan['allocated_context_length']==8192 if args.profile=='performance' else plan['allocated_context_length']>=8192)
   assert plan['requested_context_length']==selection_context
   assert plan['calibration_evidence']['workload']==task
   if expected_schema==7:
    assert plan['calibration_evidence']['execution_verification']['matches_measurement'] is True
   s.api(s.route+'/unload',{})
  # Restart must preserve all tasks and their selection, but no KV state.
  restart_task=next(reversed(report['records']))
  patch(dict(calibration_workload=restart_task))
  assert s.api(route)['state']=='valid'
  report['restart_workload']=restart_task
  s.stop();s.log=(s.state/'server.log').open('a',encoding='utf8')
  s.process=subprocess.Popen([str(args.server),'serve','--data-dir',str(s.state)],env=s.env,
    stdout=s.log,stderr=s.log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
  until=time.monotonic()+120
  while True:
   try: persisted=s.api(route,timeout=1);break
   except OSError:
    if time.monotonic()>until:raise TimeoutError('Restart')
    time.sleep(.1)
  assert len(persisted['records'])==len(report['records']) and persisted['state']=='valid'
  if expected_schema==7:
   s.api(s.route+'/load',{})
   restarted=s.api(s.route+'/plan')
   report['restart_plan']=restarted
   assert restarted['allocation_verified'] and restarted['calibration_evidence']['execution_verification']['matches_measurement'] is True
   s.api(s.route+'/unload',{})
  report['restart']='PASS'
  patch(dict(n_threads=3))
  assert s.api(route)['state']=='stale'
  report['resource_invalidation']='PASS'
  report['status']='PASS'
 except Exception as error:
  report['status']='FAIL'
  report['error']=s.redact(str(error))[:500]
  try:report['failed_run']=s.api(s.route+'/calibration')['last_run']
  except Exception:pass
  raise
 finally:
  s.log.flush()
  import re
  lines=(s.state/'server.log').read_text(errors='replace').splitlines()
  report['resource_diagnostic']=[s.redact(line)[:600] for line in lines if re.search('failed|error|allocat|buffer size|free.*memory|memory.*free|offload|n_ctx|n_gpu_layers',line,re.I)][-65:]
  save();s.stop()
print(report.get('status','FAIL'))
