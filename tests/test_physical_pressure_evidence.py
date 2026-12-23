"""Synthetic evidence acceptance checks; no CUDA, model or measured performance."""
import copy,json,tempfile,unittest
from pathlib import Path
from advanced_inference_validation import sha256
from physical_pressure_evidence import summarize


class PhysicalEvidenceTests(unittest.TestCase):
 def setUp(self):
  self.temp=tempfile.TemporaryDirectory();self.addCleanup(self.temp.cleanup);self.root=Path(self.temp.name)
  effective=dict(n_ctx=8192,n_batch=512,n_ubatch=256,n_threads=8,n_threads_batch=8,cache_type_k='f16',cache_type_v='f16',n_gpu_layers=4)
  runs=[dict(stage=stage,quality='PASS',protocol='PASS',exact_values=True,finish_reason='stop',prompt_sha256='held' if stage=='held_out' else 'normal',
   fixture_version='public',timings=dict(cached_n=0,prompt_n=4096,prompt_per_second=10,predicted_per_second=2),http_ms=500)
   for stage in ['warmup']+['measurement']*5+['held_out']]
  bank=dict(status='PASS',binary_sha256='exe',runtime_identity=dict(binary_sha256='exe',source_revision='source'),harness_sha256='bank',transport_harness_sha256='transport',
   model_identity=dict(sha256='shards'),context=8192,parameters=dict(cache_k='f16'),seed=1234,temperature=0,generation_budget=512,native_controls=dict(enable_thinking=True),
   requested_reasoning='low',requested_thinking='on',plan=dict(allocation_verified=True,effective=effective,allocated_memory=[dict(kind='host',name='host',model_bytes=9000000,context_bytes=0,compute_bytes=10)]),
   cases=[dict(status='PASS',runs=runs)],resources_after_unload=dict(gpu=dict(process_peak_working_set_bytes=123456,process_working_set_bytes=100,process_private_bytes=200)))
  for state in ['baseline','pressure','recovery']:self.write(state,copy.deepcopy(bank))
  self.summary=dict(status='COMPLETE_NOT_PROMOTED',reservation_released_finally=True,reservation_released_before_recovery=True,pressure_mib=512,
   physical_reservation=dict(bytes=512*1048576,cuda_malloc_verified=True,cuda_memset_synchronized=True,before=dict(free_bytes=9*1024**3),after=dict(free_bytes=9*1024**3-512*1048576)),
   harness_sha256='parent',bank_sha256='bank',transport_sha256='transport',binary_sha256='exe',cudart_sha256='cudart',weight_files=[],criteria=dict(reasoning_effort='low'),
   expected_model_sha256='shards',driver_after_release=dict(free_bytes=9*1024**3),cohorts=[])
 def write(self,state,bank):(self.root/(state+'.json')).write_text(json.dumps(bank))
 def read(self,state):return json.loads((self.root/(state+'.json')).read_text())
 def evaluate(self):
  self.summary['cohorts']=[dict(state=state,status='PASS',exit_code=0,raw_sha256=sha256(self.root/(state+'.json')),physical_pressure_bytes=512*1048576 if state=='pressure' else 0) for state in ['baseline','pressure','recovery']]
  (self.root/'summary.json').write_text(json.dumps(self.summary));return summarize(self.root)
 def test_resident_peak_is_not_synthesized_from_logical_host_maps(self):
  result=self.evaluate();self.assertFalse(result['registry_promotion'])
  self.assertEqual(result['cohorts'][0]['process_peak_working_set_bytes'],123456)
  self.assertEqual(result['cohorts'][0]['process_peak_samples'],1)
  self.assertEqual(result['cohorts'][0]['native_controls'],dict(enable_thinking=True))
  self.assertEqual(result['criteria']['requested_reasoning_effort'],'low')
 def test_missing_peak_remains_unknown(self):
  bank=self.read('pressure');bank['resources_after_unload']['gpu'].pop('process_peak_working_set_bytes');self.write('pressure',bank)
  self.assertIsNone(self.evaluate()['cohorts'][1]['process_peak_working_set_bytes'])
 def test_rejected_preinference_bank_is_not_a_model_quality_failure(self):
  self.evaluate();rejected=self.root/'rejected';rejected.mkdir()
  (rejected/'summary.json').write_text(json.dumps(dict(status='FAIL',reservation_released_finally=True)))
  (rejected/'baseline.json').write_text(json.dumps(dict(status='ERROR',error_type='HTTPError',cases=[])))
  (rejected/'baseline.log').write_text('HTTPError: HTTP Error 400: Bad Request\n')
  result=summarize(self.root,rejected)
  self.assertEqual(result['preserved_negative']['quality'],'NOT_EVALUATED')
  self.assertFalse(result['preserved_negative']['physical_pressure_allocated'])
 def test_model_source_inputs_or_manual_settings_cannot_be_stitched(self):
  original=self.read('pressure')
  for change in ['model','source','input','kv','batch']:
   with self.subTest(change=change):
    bank=copy.deepcopy(original)
    if change=='model':bank['model_identity']['sha256']='other'
    if change=='source':bank['runtime_identity']['source_revision']='other'
    if change=='input':bank['cases'][0]['runs'][1]['prompt_sha256']='other'
    if change=='kv':bank['plan']['effective']['cache_type_v']='q8_0'
    if change=='batch':bank['plan']['effective']['n_batch']=256
    self.write('pressure',bank)
    with self.assertRaises(ValueError):self.evaluate()
 def test_cached_prefix_truncation_and_incomplete_samples_rejected(self):
  original=self.read('pressure')
  for change in ['cached','length','missing']:
   with self.subTest(change=change):
    bank=copy.deepcopy(original)
    if change=='cached':bank['cases'][0]['runs'][1]['timings']['cached_n']=1
    if change=='length':bank['cases'][0]['runs'][1]['finish_reason']='length'
    if change=='missing':bank['cases'][0]['runs'].pop()
    self.write('pressure',bank)
    with self.assertRaises(ValueError):self.evaluate()
 def test_unreleased_or_unconfirmed_reservation_rejected(self):
  original=copy.deepcopy(self.summary)
  for change in ['release','delta','touch']:
   with self.subTest(change=change):
    self.summary=copy.deepcopy(original)
    if change=='release':self.summary['reservation_released_finally']=False
    if change=='delta':self.summary['physical_reservation']['after']['free_bytes']=self.summary['physical_reservation']['before']['free_bytes']
    if change=='touch':self.summary['physical_reservation']['cuda_memset_synchronized']=False
    with self.assertRaises(ValueError):self.evaluate()


if __name__=='__main__':unittest.main()
