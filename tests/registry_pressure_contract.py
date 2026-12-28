"""Isolated real Registry execution-provenance test under bounded owned VRAM pressure.

Calibrates up to three bounded candidates in a temporary profile; never promotes a
usual model, downloads weights, executes tools or persists reasoning/KV state.
"""
import argparse,hashlib,json,sqlite3,subprocess,sys,tempfile,urllib.request
from contextlib import ExitStack,closing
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
 p.add_argument('--pressure-mib',type=int,choices=[512,1024],default=512)
 p.add_argument('--candidates',type=int,choices=[1,3],default=1)
 p.add_argument('--require-fallback',action='store_true',help='Require a distinct calibrated microbatch and observed numeric fallback under pressure')
 a=p.parse_args()
 telemetry_path=a.output.with_suffix('.gpu.csv')
 if a.output.exists() or telemetry_path.exists():p.error('New output and telemetry required')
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
  execution_observer_sha256=sha256(Path(__file__).with_name('joint_optimization_contract.py')),
  cudart_sha256=sha256(a.cudart),
  usual_profiles_modified=False,pressure_mib=a.pressure_mib,cases=[])
 def save():atomic_write_evidence(a.output,report)
 save();monitor=None;telemetry=None
 try:
  with ExitStack() as cleanup:
   root=Path(cleanup.enter_context(tempfile.TemporaryDirectory(prefix='alfred-registry-pressure-')))
   holder=OwnedCudaAllocation(a.cudart);cleanup.callback(holder.close)
   report['driver_before']=holder.snapshot()
   telemetry=telemetry_path.open('x',encoding='utf-8')
   monitor=subprocess.Popen(['nvidia-smi','--query-gpu=timestamp,temperature.gpu,clocks.current.sm,clocks.current.memory,utilization.gpu,memory.used,power.draw',
    '--format=csv','-lms','200'],stdout=telemetry,stderr=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW)
   report['telemetry_scope']='Device-global experiment samples, not exclusively prefill/decode; no clocks locked'
   save()
   settings=SimpleNamespace(server=a.server,gguf=a.gguf,backend='cuda',profile='auto',gpu_layers=-1,batch=512,ubatch=64 if a.candidates>1 else 256,
    threads=8,threads_batch=8,flash_attn=-1,cache_k='f16',cache_v='f16',context_limit=131072,timeout=240,max_tokens=512,thinking='on',reasoning_effort='low')
   s=Experiment(settings,root/'server','registry-pressure');cleanup.callback(s.stop)
   s.env.pop('GGML_OP_OFFLOAD_MIN_BATCH',None)
   def api(path,body=None,method=None,timeout=240):
    request=urllib.request.Request(s.base+path,None if body is None else json.dumps(body).encode(),
     {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method=method)
    with urllib.request.urlopen(request,timeout=timeout) as response:return json.load(response)
   def placement_document_hash():
    # Read only this fixture's public placement document, never keys, private
    # state or a whole database snapshot. Nothing is modified or copied to disk.
    uri=(s.state/'server.db').resolve(strict=True).as_uri()+'?mode=ro'
    with closing(sqlite3.connect(uri,uri=True)) as db:
     row=db.execute('SELECT value FROM documents WHERE kind=? AND id=?',
      ('placement-candidates-v2',s.route.rsplit('/',1)[-1])).fetchone()
    assert row and json.loads(row[0])['schema_version']==2,'Measured placement document missing'
    return hashlib.sha256(row[0].encode()).hexdigest()
   try:
    s.start(8192,plan_only=True)
    report['runtime_identity']=api('/api/v1/system/status')
    if a.expect=='safe':assert report['runtime_identity'].get('calibration_execution_api')==1,'Execution verification API not negotiated'
    model=api(s.route)
    assert model['sha256']==a.expected_model_sha256,'Native shard identity changed'
    report['search']=search(api,s.route,['n_ubatch'],'long_document_retrieval',512,a.candidates,900,
     activate=True,save=lambda value:(report.update(search=value),save()),objective='prompt_throughput' if a.candidates>1 else 'low_memory')
    selected=api(s.route+'/calibration')
    assert selected['state']=='valid' and selected['record']['verified_repetitions']==5 and selected['record']['validation_status']=='held_out_pass'
    report['last_run_schema']=selected['last_run']['measurement_schema']
    assert report['last_run_schema']==selected['record']['measurement_schema'],'Job and final record disagree about measurement schema'
    record=selected['record'];report['measured_record']=record;save()
    if a.require_fallback:assert record['resource_inputs']['n_ubatch']!=settings.ubatch,'Distinct calibrated inputs required for numeric fallback validation'
    api(s.route+'/unload',{})
    preferences=api(s.route)['resources']
    prompt,expected=fixture(60,'retrieval')
    for state in ['baseline','pressure','recovery']:
     if state=='pressure':report['physical_reservation']=holder.reserve(a.pressure_mib*1048576);save()
     if state=='recovery':holder.release();report['released_before_recovery']=True
     api(s.route+'/load',{})
     plan=api(s.route+'/plan');trace=plan['configuration']['n_ubatch'];registry=api(s.route+'/calibration')
     assert plan['allocation_verified'] and plan['effective']['n_ctx']==8192
     assert all(plan['effective'][k]==v for k,v in dict(n_batch=512,n_threads=8,n_threads_batch=8,cache_type_k='f16',cache_type_v='f16').items())
     expected_ubatch=settings.ubatch if trace['selection_source']=='configured_fallback' else record['resource_inputs']['n_ubatch']
     assert plan['effective']['n_ubatch']==expected_ubatch,'Selected or fallback inputs were not actually applied'
     assert api(s.route)['resources']==preferences,'Pressure changed saved preferences'
     matches=measured_execution_matches(record,plan)
     row=dict(state=state,registry_state=registry['state'],measured_execution_matches=matches,
      scalar_effective_matches=record['allocation']['effective']==plan['effective'],configuration=trace,plan=plan,
      measured_claim_with_drift=not matches and trace['selection_source']=='measured_calibration',
      placement_document_sha256=placement_document_hash())
     report['cases'].append(row);save()
     if trace['selection_source']=='configured_fallback':
      row['persistent_document_preserved']=row['placement_document_sha256']==report['cases'][0]['placement_document_sha256']
      save();assert row['persistent_document_preserved'],'Fallback overwrote measured placement persistence'
     if a.expect=='safe':assert plan['calibration_evidence']['execution_verification']['matches_measurement'] is matches,'Runtime execution verification disagrees with independent observation'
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
    report['causal_pressure_bracket_verified']=baseline['measured_execution_matches'] and recovery['measured_execution_matches'] and not pressure['measured_execution_matches']
    if a.expect=='gap':
     assert any(row['measured_claim_with_drift'] for row in report['cases']),'Execution-provenance gap not reproduced'
     report['status']='REPRODUCED_EXECUTION_PROVENANCE_GAP'
    else:
     assert not any(row['measured_claim_with_drift'] for row in report['cases']),'Current execution still mislabelled'
     assert any(row['measured_execution_matches'] and row['configuration']['selection_source']=='measured_calibration' for row in report['cases']),'Verified measured selection was never exercised'
     if a.require_fallback:assert pressure['configuration']['selection_source']=='configured_fallback','Physical pressure did not exercise numeric fallback'
     report['status']='PASS'
   finally:
    try:api(s.route+'/unload',{})
    except Exception:pass
    holder.release();report['reservation_released_finally']=True;report['driver_after_release']=holder.snapshot();save()
 except BaseException as error:
  report.update(status='INTERRUPTED' if isinstance(error,KeyboardInterrupt) else 'FAIL',error_type=type(error).__name__)
  save();raise
 finally:
  if monitor is not None:
   if monitor.poll() is None:monitor.terminate()
   monitor.wait(timeout=10)
   report['own_monitor_stopped']=True
  if telemetry is not None:
   telemetry.close();report['telemetry_sha256']=sha256(telemetry_path)
  save()
 save();print(report['status'],flush=True)


if __name__=='__main__':main()
