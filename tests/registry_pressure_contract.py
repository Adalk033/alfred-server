"""Isolated real Registry execution-provenance test under bounded owned VRAM pressure.

Calibrates exactly one input candidate in a temporary profile; never promotes a
usual model, downloads weights, executes tools or persists reasoning/KV state.
"""
import argparse,json,subprocess,sys,tempfile,urllib.request
from contextlib import ExitStack
from pathlib import Path
from types import SimpleNamespace
from advanced_inference_validation import Experiment,fixture,sha256,atomic_write_evidence
from physical_vram_pressure_contract import OwnedCudaAllocation
from joint_optimization_contract import measured_execution_matches
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from calibrate_resources import search


def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ['server','gguf','cudart','output']:p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--expected-file-sha256',nargs='+',required=True)
 p.add_argument('--expected-model-sha256',required=True)
 p.add_argument('--expect',choices=['gap','safe'],default='gap')
 a=p.parse_args()
 if a.output.exists():p.error('New output required')
 a.server=a.server.resolve(strict=True);a.gguf=a.gguf.resolve(strict=True);a.cudart=a.cudart.resolve(strict=True)
 import re
 match=re.fullmatch(r'(.*)-00001-of-(\d{5})\.gguf',a.gguf.name,re.I)
 if match:
  count=int(match[2])
  if not 1<=count<=16:p.error('Bounded shard group required')
  weights=[a.gguf.with_name(f'{match[1]}-{i:05d}-of-{count:05d}.gguf').resolve(strict=True) for i in range(1,count+1)]
 else:weights=[a.gguf]
 files=[dict(file=f.name,sha256=sha256(f)) for f in weights]
 if [f['sha256'] for f in files]!=[h.lower() for h in a.expected_file_sha256]:raise RuntimeError('Existing weight identity mismatch before CUDA')
 report=dict(status='RUNNING',expected=a.expect,binary_sha256=sha256(a.server),weight_files=files,
  harness_sha256=sha256(Path(__file__)),transport_sha256=sha256(Path(__file__).with_name('advanced_inference_validation.py')),
  allocator_sha256=sha256(Path(__file__).with_name('physical_vram_pressure_contract.py')),
  usual_profiles_modified=False,pressure_mib=512,cases=[])
 def save():atomic_write_evidence(a.output,report)
 save()
 try:
  with ExitStack() as cleanup:
   root=Path(cleanup.enter_context(tempfile.TemporaryDirectory(prefix='alfred-registry-pressure-')))
   holder=OwnedCudaAllocation(a.cudart);cleanup.callback(holder.close)
   settings=SimpleNamespace(server=a.server,gguf=a.gguf,backend='cuda',profile='auto',gpu_layers=-1,batch=512,ubatch=256,
    threads=8,threads_batch=8,flash_attn=-1,cache_k='f16',cache_v='f16',context_limit=131072,timeout=240,max_tokens=512,thinking='on',reasoning_effort='low')
   s=Experiment(settings,root/'server','registry-pressure');cleanup.callback(s.stop)
   s.env.pop('GGML_OP_OFFLOAD_MIN_BATCH',None)
   def api(path,body=None,method=None,timeout=240):
    request=urllib.request.Request(s.base+path,None if body is None else json.dumps(body).encode(),
     {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method=method)
    with urllib.request.urlopen(request,timeout=timeout) as response:return json.load(response)
   try:
    s.start(8192,plan_only=True)
    report['runtime_identity']=api('/api/v1/system/status')
    model=api(s.route)
    assert model['sha256']==a.expected_model_sha256,'Native shard identity changed'
    report['search']=search(api,s.route,['n_ubatch'],'long_document_retrieval',512,1,600,
     activate=True,save=lambda value:(report.update(search=value),save()),objective='low_memory')
    selected=api(s.route+'/calibration')
    assert selected['state']=='valid' and selected['record']['verified_repetitions']==5 and selected['record']['validation_status']=='held_out_pass'
    record=selected['record'];report['measured_record']=record;save()
    api(s.route+'/unload',{})
    preferences=api(s.route)['resources']
    prompt,expected=fixture(60,'retrieval')
    for state in ['baseline','pressure','recovery']:
     if state=='pressure':report['physical_reservation']=holder.reserve(512*1048576);save()
     if state=='recovery':holder.release();report['released_before_recovery']=True
     api(s.route+'/load',{})
     plan=api(s.route+'/plan');trace=plan['configuration']['n_ubatch'];registry=api(s.route+'/calibration')
     assert plan['allocation_verified'] and plan['effective']['n_ctx']==8192
     assert all(plan['effective'][k]==v for k,v in dict(n_batch=512,n_ubatch=256,n_threads=8,n_threads_batch=8,cache_type_k='f16',cache_type_v='f16').items())
     assert api(s.route)['resources']==preferences,'Pressure changed saved preferences'
     matches=measured_execution_matches(record,plan)
     row=dict(state=state,registry_state=registry['state'],measured_execution_matches=matches,
      scalar_effective_matches=record['allocation']['effective']==plan['effective'],configuration=trace,plan=plan,
      measured_claim_with_drift=not matches and trace['selection_source']=='measured_calibration')
     report['cases'].append(row);save()
     s.context=8192;s.native_options={}
     controls=api('/v1/models/'+s.model_id)['alfred']['capabilities']['controls']
     if controls.get('enable_thinking',{}).get('supported'):s.native_options['enable_thinking']=True
     elif controls.get('reasoning_effort',{}).get('supported'):s.native_options['reasoning_effort']='low'
     result=s.generate(prompt,expected,s.count(prompt),key=s.key('public '+state)['key'])
     row['quality']=result['quality'];row['protocol']=result['protocol_status'];save()
     assert row['quality']['status']==row['protocol']=='PASS'
     api(s.route+'/unload',{})
     print(state+' match='+str(matches)+' source='+trace['selection_source'],flush=True)
    baseline,pressure,recovery=report['cases']
    assert baseline['measured_execution_matches'] and recovery['measured_execution_matches'],'Baseline/recovery execution did not match measured candidate'
    assert not pressure['measured_execution_matches'],'Pressure did not produce a different execution'
    if a.expect=='gap':
     assert pressure['measured_claim_with_drift'],'Execution-provenance gap not reproduced'
     report['status']='REPRODUCED_EXECUTION_PROVENANCE_GAP'
    else:
     assert not pressure['measured_claim_with_drift'] and baseline['configuration']['selection_source']=='measured_calibration','Current execution still mislabelled or calibration not exercised'
     report['status']='PASS'
   finally:
    try:api(s.route+'/unload',{})
    except Exception:pass
    holder.release();report['reservation_released_finally']=True;save()
 except BaseException as error:
  report.update(status='INTERRUPTED' if isinstance(error,KeyboardInterrupt) else 'FAIL',error_type=type(error).__name__)
  save();raise
 save();print(report['status'],flush=True)


if __name__=='__main__':main()
