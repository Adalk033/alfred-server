"""Real isolated model calibration: budgets, tasks, joint search and explicit precedence."""
import argparse
import json
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path
from advanced_inference_validation import Experiment, sha256
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from calibrate_resources import search, FIELDS

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path)
p.add_argument('gguf',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cuda')
p.add_argument('--tasks',nargs='+',default=['long_chat','long_document_retrieval','code_analysis','reasoning'])
p.add_argument('--budgets',nargs='+',type=int,default=[256])
p.add_argument('--search',action='store_true')
p.add_argument('--search-task',default='short_chat')
p.add_argument('--search-budget',type=int,default=96)
args=p.parse_args()
if args.output.exists():p.error('Use a new output')
args.server,args.gguf=args.server.resolve(strict=True),args.gguf.resolve(strict=True)
args.profile='auto'
args.gpu_layers=0 if args.backend=='cpu' else -1
args.batch,args.ubatch,args.threads,args.threads_batch,args.flash_attn=512,64,0,0,-1
args.cache_k=args.cache_v='f16'
args.context_limit,args.timeout,args.max_tokens=16384,240,96
report=dict(binary_sha256=sha256(args.server),model=args.gguf.name,backend=args.backend,runs=[])
def save():args.output.write_text(json.dumps(report,indent=2)+'\n',encoding='utf8')
with tempfile.TemporaryDirectory(prefix='alfred-joint-calibration-') as root:
 s=Experiment(args,Path(root)/'server','joint')
 def api(path,body=None,method=None,timeout=240):
  req=urllib.request.Request(s.base+path,None if body is None else json.dumps(body).encode(),
   {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method=method)
  with urllib.request.urlopen(req,timeout=timeout) as r:return json.load(r)
 def patch(value):return api(s.route+'/settings',value,method='PATCH')
 def invalid(value,status=400):
  try:patch(value)
  except urllib.error.HTTPError as error:assert error.code==status;return
  raise AssertionError('Invalid preference accepted')
 try:
  s.start(8192,plan_only=True)
  patch(dict(load_profile='auto',n_ctx=8192,n_gpu_layers=args.gpu_layers))
  invalid(dict(automatic_parameters=['n_gpu_layers']))
  invalid(dict(automatic_parameters=[42]))
  invalid(dict(automatic_parameters=['n_batch','n_batch']))
  invalid(dict(automatic_parameters=['n_batch'],n_batch=256))
  invalid(dict(calibration_budget=97))
  invalid(dict(calibration_budget=96.0))
  report['validation']='PASS'
  for task in args.tasks:
   for budget in args.budgets:
    before=len(api(s.route+'/calibration')['records'])
    entry=dict(workload=task,budget=budget)
    report['runs'].append(entry)
    try:
     r=api(s.route+'/calibration/run',dict(workload=task,max_completion_tokens=budget))['record']
     entry.update(status='verified',record=r)
     assert r['measurement_schema']==6 and r['generation_budget']==budget
     assert r['verified_repetitions']==5 and r['validation_status']=='held_out_pass'
     assert set(r['resource_inputs'])==set(FIELDS)
     assert all(v['cached_prompt_tokens']==0 and v['quality']=='exact_match' for v in r['samples'])
    except urllib.error.HTTPError as error:
     assert error.code==422,(error.code,error.read().decode())
     state=api(s.route+'/calibration')
     assert len(state['records'])==before
     entry.update(status='quality_failed',last_run=state['last_run'])
    save()
  if args.search:
   report['search']=search(api,s.route,list(FIELDS),args.search_task,args.search_budget,
     limit=4,seconds=600,activate=True,save=lambda result:(report.update(search=result),save()))
   selected=api(s.route+'/calibration')
   assert selected['state']=='valid',selected['state']
   verified=[c for c in report['search']['candidates'] if c['status']=='verified']
   assert len(verified)>=2,'Need multiple independently verified resource configurations'
   winner=selected['record']['resource_inputs']
   # Set a different numeric fallback, then opt in again. The measured record
   # must supply BOTH batch dimensions rather than simply reusing preferences.
   fallback={**winner,'n_batch':1024,'n_ubatch':256,'n_threads':3,'n_threads_batch':3}
   patch(fallback)
   assert not api(s.route)['resources']['automatic_parameters']
   patch(dict(automatic_parameters=list(FIELDS)))
   selected=api(s.route+'/calibration')
   assert selected['state']=='valid'
   winner=selected['record']['resource_inputs']
   api(s.route+'/load',{})
   plan=api(s.route+'/plan')
   assert plan['allocation_verified'] and plan['requested_context_length']==8192
   for field in FIELDS:
    assert plan['calibration_evidence']['selected_resources'][field]==winner[field]
    assert plan['configuration'][field]['selection_source']=='measured_calibration'
   assert winner['n_batch']!=1024 and winner['n_ubatch']!=256
   report['joint_selection']=dict(status='PASS',fallback=fallback,selected=winner,plan=plan)
   api(s.route+'/unload',{})
   patch(dict(n_batch=1024,n_ubatch=256))
   explicit=api(s.route+'/plan')
   assert explicit['configuration']['n_batch']['configured']==1024
   assert explicit['configuration']['n_ubatch']['configured']==256
   assert api(s.route+'/calibration')['state']!='valid'
   report['explicit_precedence']='PASS'
   patch(dict(automatic_parameters=list(FIELDS)))
   patch(dict(load_profile='manual',n_ctx=8192,n_gpu_layers=0 if args.backend=='cpu' else 20))
   manual=api(s.route+'/plan')
   assert manual['configuration']['n_batch']['configured']==1024
   report['manual_precedence']='PASS'
   patch(dict(load_profile='auto',n_ctx=8192,n_gpu_layers=args.gpu_layers))
   count=len(api(s.route+'/calibration')['records'])
   s.stop();s.log=(s.state/'server.log').open('a',encoding='utf8')
   s.process=subprocess.Popen([str(args.server),'serve','--data-dir',str(s.state)],env=s.env,
     stdout=s.log,stderr=s.log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
   until=time.monotonic()+120
   while True:
    try:persisted=api(s.route+'/calibration',timeout=1);break
    except OSError:
     if time.monotonic()>until:raise TimeoutError('Restart')
     time.sleep(.1)
   assert len(persisted['records'])==count and persisted['state']=='valid'
   assert persisted['record']['resource_inputs']==winner
   api(s.route+'/load',{})
   restarted_plan=api(s.route+'/plan')
   assert restarted_plan['allocation_verified']
   assert restarted_plan['calibration_evidence']['selected_resources']==winner
   report['restart_selected_resources']=restarted_plan['calibration_evidence']['selected_resources']
   api(s.route+'/unload',{})
   report['restart']='PASS'
   patch(dict(n_threads=3))
   assert api(s.route+'/calibration')['state']=='stale'
   report['environment_invalidation']='PASS'
  report['status']='PASS'
 except Exception as error:
  report['error']=s.redact(str(error))[:500]
  raise
 finally:save();s.stop()
print(report.get('status','FAIL'))
