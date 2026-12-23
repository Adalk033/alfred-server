"""Bounded owned CUDA allocation, fresh-process quality cohorts, no user profile changes.

Physical pressure is explicit, temporary and capped at1GiB. This validates Auto
load planning with a Low Memory objective fallback, not an optimal memory policy.
"""
import argparse,ctypes,json,os,re,statistics,subprocess,sys,time
from pathlib import Path
from advanced_inference_validation import sha256,atomic_write_evidence


class OwnedCudaAllocation:
 def __init__(self,path):
  self.directory=os.add_dll_directory(str(path.parent))
  self.lib=ctypes.WinDLL(str(path));self.pointer=ctypes.c_void_p()
  for name,args in {'cudaGetDeviceCount':[ctypes.POINTER(ctypes.c_int)],'cudaSetDevice':[ctypes.c_int],
   'cudaFree':[ctypes.c_void_p],'cudaMalloc':[ctypes.POINTER(ctypes.c_void_p),ctypes.c_size_t],
   'cudaMemset':[ctypes.c_void_p,ctypes.c_int,ctypes.c_size_t],
   'cudaMemGetInfo':[ctypes.POINTER(ctypes.c_size_t),ctypes.POINTER(ctypes.c_size_t)],'cudaDeviceSynchronize':[]}.items():
   fn=getattr(self.lib,name);fn.argtypes=args;fn.restype=ctypes.c_int
  count=ctypes.c_int();self.call('cudaGetDeviceCount',ctypes.byref(count))
  if count.value!=1:raise RuntimeError('This physical-pressure fixture requires exactly one CUDA device')
  self.call('cudaSetDevice',0);self.call('cudaFree',None)
 def call(self,name,*args):
  status=getattr(self.lib,name)(*args)
  if status:raise RuntimeError(f'{name} status {status}')
 def snapshot(self):
  free,total=ctypes.c_size_t(),ctypes.c_size_t()
  self.call('cudaMemGetInfo',ctypes.byref(free),ctypes.byref(total))
  return dict(free_bytes=free.value,total_bytes=total.value,scope='device_global_driver_snapshot')
 def reserve(self,size):
  before=self.snapshot()
  if before['free_bytes']<size+3*1024**3:raise RuntimeError('Physical-pressure entry gate requires3GiB free after reservation')
  self.call('cudaMalloc',ctypes.byref(self.pointer),size)
  try:
   self.call('cudaMemset',self.pointer,0,size);self.call('cudaDeviceSynchronize')
   after=self.snapshot()
   if before['free_bytes']-after['free_bytes']<size*0.9:raise RuntimeError('Driver snapshot did not independently confirm physical reservation; external drift possible')
   return dict(bytes=size,cuda_malloc_verified=bool(self.pointer.value),cuda_memset_synchronized=True,before=before,after=after)
  except BaseException:self.release();raise
 def release(self):
  if self.pointer.value:
   self.call('cudaFree',self.pointer);self.pointer=ctypes.c_void_p();self.call('cudaDeviceSynchronize')
 def close(self):self.release();self.directory.close()


def main():
 p=argparse.ArgumentParser(description=__doc__)
 for name in ['server','gguf','cudart','output']:p.add_argument('--'+name,type=Path,required=True)
 p.add_argument('--pressure-mib',type=int,required=True,choices=[256,512,1024])
 p.add_argument('--expected-file-sha256',nargs='+',required=True,help='Ordered existing GGUF file/shard identities, checked before any CUDA allocation')
 p.add_argument('--expected-model-sha256',required=True,help='Native model identity, including ordered shards where applicable')
 p.add_argument('--seconds',type=int,default=900,help='Wall budget per quality cohort, not a stability test')
 a=p.parse_args()
 if os.name!='nt' or a.output.exists() or not 120<=a.seconds<=1800:p.error('Windows, a new output directory and120..1800 seconds required')
 a.server=a.server.resolve(strict=True);a.gguf=a.gguf.resolve(strict=True);a.cudart=a.cudart.resolve(strict=True)
 match=re.fullmatch(r'(.*)-00001-of-(\d{5})\.gguf',a.gguf.name,re.I)
 if match:
  count=int(match[2])
  if not 1<=count<=16:p.error('Bounded shard group required')
  weights=[a.gguf.with_name(f'{match[1]}-{i:05d}-of-{count:05d}.gguf').resolve(strict=True) for i in range(1,count+1)]
 else:weights=[a.gguf]
 if len(weights)!=len(a.expected_file_sha256):p.error('Every shard requires an expected ordered hash')
 weight_identities=[dict(file=f.name,sha256=sha256(f)) for f in weights]
 if [r['sha256'] for r in weight_identities]!=[v.lower() for v in a.expected_file_sha256]:raise RuntimeError('Existing GGUF identity mismatch before CUDA allocation')
 a.output.mkdir(parents=True)
 bank=Path(__file__).with_name('long_context_consolidation.py')
 report=dict(status='RUNNING',scope='Physical VRAM pressure with fresh-process cohorts; no Registry promotion, no quality/context reduction or global driver changes',
  harness_sha256=sha256(Path(__file__)),bank_sha256=sha256(bank),transport_sha256=sha256(Path(__file__).with_name('advanced_inference_validation.py')),
  binary_sha256=sha256(a.server),cudart_sha256=sha256(a.cudart),pressure_mib=a.pressure_mib,
  weight_files=weight_identities,expected_model_sha256=a.expected_model_sha256,
  criteria=dict(context=8192,fill=0.5,batch=512,ubatch=256,threads=8,threads_batch=8,cache_k='f16',cache_v='f16',
   reasoning_effort='low',seed=1234,temperature=0,generation_budget=512,warmups=1,cold_samples=5,held_out=True,
   optimization_objective='low_memory',registry='empty temporary fallback; no calibrated memory optimum claimed'),cohorts=[])
 def save():atomic_write_evidence(a.output/'summary.json',report)
 save();holder=None;child=None;banks=[];monitor=None;telemetry=None
 def stop_child():
  if child is not None and child.poll() is None:
   result=subprocess.run(['taskkill','/PID',str(child.pid),'/T','/F'],capture_output=True,timeout=15)
   report['own_child_tree_stop_exit_code']=result.returncode;child.wait(timeout=15)
 try:
  holder=OwnedCudaAllocation(a.cudart)
  report['driver_before']=holder.snapshot();save()
  telemetry=(a.output/'gpu.csv').open('w',encoding='utf-8')
  monitor=subprocess.Popen(['nvidia-smi','--query-gpu=timestamp,temperature.gpu,clocks.current.sm,clocks.current.memory,utilization.gpu,memory.used,power.draw','--format=csv','-lms','200'],stdout=telemetry,stderr=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW)
  report['telemetry_scope']='Whole experiment device-global samples, not exclusively prefill/decode; no clocks locked'
  for state in ['baseline','pressure','recovery']:
   if state=='pressure':report['physical_reservation']=holder.reserve(a.pressure_mib*1048576);save()
   if state=='recovery':holder.release();report['reservation_released_before_recovery']=True;save()
   row=dict(state=state,status='RUNNING',driver_before=holder.snapshot(),physical_pressure_bytes=a.pressure_mib*1048576 if state=='pressure' else 0)
   report['cohorts'].append(row);save()
   output=a.output/(state+'.json')
   command=[sys.executable,str(bank),str(a.server),str(a.gguf),str(output),'--context','8192','--fill','0.5','--samples','5','--held-out',
    '--cache-k','f16','--cache-v','f16','--batch','512','--ubatch','256','--threads','8','--threads-batch','8',
    '--reasoning-effort','low','--thinking','on','--json-schema','--budget','512','--seconds',str(a.seconds),'--optimization-objective','low_memory']
   print(state+' started',flush=True)
   with (a.output/(state+'.log')).open('w',encoding='utf-8') as log:
    child=subprocess.Popen(command,stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW)
    try:code=child.wait(timeout=a.seconds+180)
    finally:stop_child()
   child=None;row['exit_code']=code;row['driver_after']=holder.snapshot()
   if not output.exists():raise RuntimeError('Cohort exited without evidence')
   d=json.loads(output.read_text());row.update(status=d['status'],raw_sha256=sha256(output))
   save()
   assert code==0 and d['status']=='PASS','Quality cohort did not pass'
   assert d['model_identity']['sha256']==a.expected_model_sha256,'Native model identity changed'
   assert d['plan']['allocation_verified'] and d['plan']['effective']['n_ctx']==8192
   assert d['plan']['effective']['n_gpu_layers']>0,'No implicit total CPU fallback'
   assert d['plan']['effective']['cache_type_k']==d['plan']['effective']['cache_type_v']=='f16'
   runs=d['cases'][0]['runs'];samples=[r for r in runs if r['stage']=='measurement']
   assert len(samples)==5 and len(runs)==7 and any(r['stage']=='held_out' for r in runs)
   assert all(r['quality']==r['protocol']=='PASS' and r['exact_values'] and r['finish_reason']=='stop' and r['timings']['cached_n']==0 for r in runs)
   row.update(effective=d['plan']['effective'],allocated_memory=[{k:v for k,v in b.items() if k in ['kind','name','model_bytes','context_bytes','compute_bytes']} for b in d['plan']['allocated_memory']],
    tensor_placement_overrides=d['plan'].get('tensor_placement_overrides',[]),model_identity=d['model_identity'],runtime_identity=d['runtime_identity'],
    actual_prompt_tokens=[r['timings']['prompt_n'] for r in runs],completion_tokens=[r['timings']['predicted_n'] for r in runs],
    medians={key:statistics.median(r['timings'][key] for r in samples) for key in ['prompt_per_second','predicted_per_second']},
    http_ms_median=statistics.median(r['http_ms'] for r in samples),
    physical_process_lifetime={k:v for k,v in d['resources_after_unload'].get('gpu',{}).items() if k in ['process_peak_working_set_bytes','process_working_set_bytes','process_private_bytes']},
    cold_prefix_scope='Fresh credentials, not OS file cache flush',physical_peak_scope='Fresh native process per cohort; OS lifetime peak includes load and all7 requests, not a per-request or GPU peak')
   banks.append(d);save();print(state+' PASS',flush=True)
  first=banks[0]
  for d in banks[1:]:
   assert all(d[k]==first[k] for k in ['binary_sha256','model_identity','context','parameters','seed','temperature','generation_budget','native_controls'])
   assert [r['prompt_sha256'] for r in d['cases'][0]['runs']]==[r['prompt_sha256'] for r in first['cases'][0]['runs']]
  report.update(status='COMPLETE_NOT_PROMOTED',limitations=[
   'Low Memory objective has no compatible calibrations in these fresh profiles; this validates numeric/native fallback under physical pressure, not Registry selection or an optimal policy.',
   'Physical reservation and Auto placement are coupled; host mappings are not resident RAM, and lifetime working-set peaks are not per-request peaks.',
   'Temperature, frequencies, external load and completion lengths are not held fixed; throughput observations are not a causal speedup claim.',
   'No persistent Plan Cache revalidation or general pressure/stability certification; only this context/model/fixture.'])
 except BaseException as error:
  report.update(status='INTERRUPTED' if isinstance(error,KeyboardInterrupt) else 'FAIL',error_type=type(error).__name__)
  raise
 finally:
  try:stop_child()
  finally:
   try:
    if holder is not None:
     holder.release();report['reservation_released_finally']=True;report['driver_after_release']=holder.snapshot();holder.close()
   finally:
    if monitor is not None and monitor.poll() is None:monitor.terminate();monitor.wait(timeout=10)
    if telemetry is not None:telemetry.close();report['telemetry_sha256']=sha256(a.output/'gpu.csv')
    save()
 print(report['status'],flush=True)


if __name__=='__main__':main()
