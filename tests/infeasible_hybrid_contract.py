"""A fixed large context must reject safely without shrinking or changing preferences."""
import argparse,json,tempfile,urllib.request,urllib.error
from pathlib import Path
from types import SimpleNamespace
from advanced_inference_validation import Experiment,sha256
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path);p.add_argument('gguf',type=Path);p.add_argument('output',type=Path)
a=p.parse_args()
if a.output.exists():p.error('Use a new output file')
args=SimpleNamespace(server=a.server.resolve(strict=True),gguf=a.gguf.resolve(strict=True),backend='cpu',profile='auto',gpu_layers=0,batch=512,ubatch=64,threads=4,threads_batch=4,flash_attn=-1,cache_k='f16',cache_v='f16',context_limit=1048576,timeout=180,max_tokens=96,skip_initial_plan=True)
report=dict(binary_sha256=sha256(args.server),model=a.gguf.name,requested_context=1048576,physical_memory_pressure=False)
with tempfile.TemporaryDirectory(prefix='alfred-infeasible-hybrid-') as root:
 s=Experiment(args,Path(root)/'server','infeasible')
 try:
  s.start(8192,plan_only=True)
  before=s.api(s.route)
  q=urllib.request.Request(s.base+s.route+'/settings',json.dumps(dict(n_ctx=1048576,n_gpu_layers=0,load_profile='auto',preserve_resource_overrides=True,if_revision=before['revision'])).encode(),{'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method='PATCH')
  with urllib.request.urlopen(q,timeout=180) as response:fixed=json.load(response)
  plan=s.api(s.route+'/plan');report['plan']=plan
  assert not plan['allocation_verified'] and plan['allocated_context_length'] is None
  report['load_error']=s.api(s.route+'/load',{},expected=503)
  after=s.api(s.route);assert after['resources']==fixed['resources'] and after['revision']==fixed['revision']
  assert after['resources']['n_ctx']==1048576
  assert s.api(s.route+'/configuration')['configuration']['n_ctx']['effective'] is None
  report.update(status='PASS',preferences_preserved=True,no_silent_context_reduction=True,allocation_verified=False)
 finally:s.stop();a.output.write_text(json.dumps(report,indent=2)+'\n')
