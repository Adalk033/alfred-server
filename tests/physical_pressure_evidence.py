"""Reconcile immutable physical-pressure banks; whitelist metadata, never promote Registry."""
import argparse,csv,json,statistics
from pathlib import Path
from advanced_inference_validation import sha256,atomic_write_evidence


def require(condition,message):
 if not condition:raise ValueError(message)


def summarize(directory,rejected_directory=None):
 directory=Path(directory);summary=json.loads((directory/'summary.json').read_text())
 require(summary['status']=='COMPLETE_NOT_PROMOTED','Incomplete physical-pressure series')
 require(summary.get('reservation_released_finally') and summary.get('reservation_released_before_recovery'),'Reservation release not verified')
 reservation=summary['physical_reservation'];size=summary['pressure_mib']*1048576
 require(reservation['bytes']==size and reservation['cuda_malloc_verified'] and reservation['cuda_memset_synchronized'],'Physical reservation not verified')
 require(reservation['before']['free_bytes']-reservation['after']['free_bytes']>=size*0.9,'Physical driver delta not verified')
 require([r['state'] for r in summary['cohorts']]==['baseline','pressure','recovery'],'Wrong cohort sequence')
 result=dict(status='VALIDATED_SCOPED_NOT_PROMOTED',iteration_status='PARTIAL',registry_promotion=False,
  scope='One bounded owned driver allocation cycle; Auto planning at8192, not a calibrated Low Memory policy',
  curator_sha256=sha256(Path(__file__)),raw_summary_sha256=sha256(directory/'summary.json'),
  parent_harness_sha256=summary['harness_sha256'],bank_sha256=summary['bank_sha256'],transport_sha256=summary['transport_sha256'],
  binary_sha256=summary['binary_sha256'],cudart_sha256=summary['cudart_sha256'],weight_files=summary['weight_files'],
  criteria={**{k:v for k,v in summary['criteria'].items() if k not in ['reasoning_effort','registry']},
   'requested_reasoning_effort':summary['criteria']['reasoning_effort'],'requested_thinking':'on',
   'registry':'No automatic parameters or compatible records; goal ranking not exercised'},
  physical_reservation=reservation,reservation_released_finally=True,
  driver_after_release=summary['driver_after_release'],cohorts=[],
  limitations=[
   'Goal preference is saved on each temporary model; no automatic parameters or compatible Registry records are enabled. This measures native Auto placement, not goal-ranking effectiveness.',
   'Five cold-prefix samples per cohort are not five independent process peaks. Each OS working-set peak covers one fresh native process, model loading and all7 requests.',
   'Host model maps/buffers, process resident working set, private bytes and device allocations are distinct domains; never sum RAM and VRAM as capacity.',
   'CUDA allocation was touched and synchronized and driver free memory fell; continuous WDDM residency or per-process physical GPU peaks were not observed.',
   'Global NVML samples and varied clocks/completion lengths do not establish an exclusive decode percentage or causal speedup.',
   'No persistent Plan Cache test, general memory-pressure certification, physical RAM optimization or Registry promotion.'])
 baseline=None;baseline_prompts=None
 for parent in summary['cohorts']:
  state=parent['state'];path=directory/(state+'.json');d=json.loads(path.read_text())
  require(parent['status']==d['status']=='PASS' and parent['exit_code']==0,'Cohort failed')
  require(sha256(path)==parent['raw_sha256'],'Raw bank hash mismatch')
  require(d['binary_sha256']==summary['binary_sha256']==d['runtime_identity']['binary_sha256'],'Executable identity mismatch')
  require(d['harness_sha256']==summary['bank_sha256'] and d['transport_harness_sha256']==summary['transport_sha256'],'Harness identity mismatch')
  require(d['model_identity']['sha256']==summary['expected_model_sha256'],'Model/shard identity mismatch')
  if baseline is None:baseline=d
  require(all(d[k]==baseline[k] for k in ['runtime_identity','model_identity','context','parameters','seed','temperature','generation_budget','native_controls']),'Cohort identity/configuration changed')
  plan=d['plan'];effective=plan['effective']
  require(plan['allocation_verified'] and all(effective[k]==v for k,v in dict(n_ctx=8192,n_batch=512,n_ubatch=256,n_threads=8,n_threads_batch=8,cache_type_k='f16',cache_type_v='f16').items()),'Explicit configuration changed')
  require(effective['n_gpu_layers']>0,'Implicit total CPU fallback')
  require(len(d['cases'])==1 and d['cases'][0]['status']=='PASS','Missing case')
  runs=d['cases'][0]['runs'];measured=[r for r in runs if r['stage']=='measurement']
  require(len(runs)==7 and len(measured)==5 and [r['stage'] for r in runs]==['warmup']+['measurement']*5+['held_out'],'Cold/held-out coverage missing')
  require(all(r['quality']==r['protocol']=='PASS' and r['exact_values'] and r['finish_reason']=='stop' and r['timings']['cached_n']==0 for r in runs),'Quality/protocol/prefix gate failed')
  require(all(r['timings']['prompt_n']==4096 for r in runs),'Actual native input count changed')
  prompts=[r['prompt_sha256'] for r in runs]
  if baseline_prompts is None:baseline_prompts=prompts
  require(prompts==baseline_prompts,'Cohort inputs changed')
  resources=d['resources_after_unload']['gpu']
  peak=resources.get('process_peak_working_set_bytes')
  require(peak is None or type(peak) is int and peak>0,'Invalid OS memory peak')
  row=dict(state=state,raw_bank_sha256=sha256(path),runtime_identity=d['runtime_identity'],model_identity=d['model_identity'],
   effective=effective,native_controls=d['native_controls'],requested_reasoning=d['requested_reasoning'],requested_thinking=d['requested_thinking'],
   tensor_placement_overrides=plan.get('tensor_placement_overrides',[]),
   allocated_memory=[{k:v for k,v in b.items() if k in ['kind','name','model_bytes','context_bytes','compute_bytes']} for b in plan['allocated_memory']],
   physical_pressure_bytes=parent['physical_pressure_bytes'],
   process_peak_working_set_bytes=peak,process_peak_samples=1,process_peak_scope='Fresh native process lifetime including load and7 requests; not per-request peak',
   after_unload_snapshot={k:resources.get(k) for k in ['process_working_set_bytes','process_private_bytes']},
   observations=[{k:r[k] for k in ['stage','prompt_sha256','fixture_version','quality','protocol','finish_reason','exact_values','timings','http_ms']} for r in runs],
   measured_medians={k:statistics.median(r['timings'][k] for r in measured) for k in ['prompt_per_second','predicted_per_second']},
   http_ms_median=statistics.median(r['http_ms'] for r in measured),flash_attention_active='unknown')
  result['cohorts'].append(row)
 if (directory/'gpu.csv').exists():
  telemetry=directory/'gpu.csv'
  require(sha256(telemetry)==summary['telemetry_sha256'],'Telemetry hash mismatch')
  with telemetry.open(encoding='utf-8-sig',newline='') as stream:rows=list(csv.reader(stream))[1:]
  def span(index):
   values=[]
   for row in rows:
    if len(row)!=7:continue
    try:values.append(float(row[index].strip().split()[0]))
    except (ValueError,IndexError):continue
   return [min(values),max(values)] if values else None
  result['gpu_telemetry']=dict(scope='Entire series, device global, not per-phase',samples=len(rows),sha256=sha256(telemetry),
   temperature_c_range=span(1),sm_clock_mhz_range=span(2),memory_clock_mhz_range=span(3))
 if rejected_directory is not None:
  rejected_directory=Path(rejected_directory)
  rejected=json.loads((rejected_directory/'summary.json').read_text())
  bank=json.loads((rejected_directory/'baseline.json').read_text())
  require(rejected['status']=='FAIL' and not rejected.get('physical_reservation') and rejected.get('reservation_released_finally'),'Rejected fixture allocated unaccounted pressure')
  require(bank['status']=='ERROR' and bank.get('error_type')=='HTTPError' and bank['cases']==[],'Rejected bank was not a pre-inference error')
  require('HTTP Error 400: Bad Request' in (rejected_directory/'baseline.log').read_text(),'Rejected HTTP status not observed')
  result['preserved_negative']=dict(status='REJECTED_PREINFERENCE_BANK',before_inference=True,http_status=400,error_type='HTTPError',
   physical_pressure_allocated=False,quality='NOT_EVALUATED',
   raw_summary_sha256=sha256(rejected_directory/'summary.json'),raw_bank_sha256=sha256(rejected_directory/'baseline.json'),log_sha256=sha256(rejected_directory/'baseline.log'))
 return result


if __name__=='__main__':
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--bank-dir',type=Path,required=True);p.add_argument('--rejected-bank-dir',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 if a.output.exists():p.error('New output required')
 result=summarize(a.bank_dir,a.rejected_bank_dir);atomic_write_evidence(a.output,result)
 print(json.dumps(dict(status=result['status'],output=str(a.output))))
