"""Independent preferences over real HTTP, with temporary state and native allocation."""
import argparse, json, tempfile, urllib.request, urllib.error, subprocess, time
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path);p.add_argument('gguf',type=Path);p.add_argument('output',type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cpu')
a=p.parse_args()
if a.output.exists():p.error('Output must be new')
a.server=a.server.resolve(strict=True);a.gguf=a.gguf.resolve(strict=True)
a.profile='auto';a.gpu_layers=0 if a.backend=='cpu' else -1
a.batch,a.ubatch,a.threads,a.threads_batch,a.flash_attn=512,64,0,0,-1
a.cache_k=a.cache_v='f16';a.context_limit=131072;a.timeout=240;a.max_tokens=96;a.skip_initial_plan=True
r=dict(binary_sha256=sha256(a.server),backend=a.backend,cases=[])
def save():a.output.write_text(json.dumps(r,indent=2)+'\n',encoding='utf8')
with tempfile.TemporaryDirectory(prefix='alfred-hybrid-') as root:
 s=Experiment(a,Path(root)/'server','hybrid')
 def check(name,value):
  assert value,name
  r['cases'].append(dict(name=name,status='PASS'));save()
 def model():return s.api(s.route)
 def patch(v,status=200):
  q=urllib.request.Request(s.base+s.route+'/settings',json.dumps(v).encode(),{'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method='PATCH')
  try:
   with urllib.request.urlopen(q,timeout=240) as resp:code,result=resp.status,json.load(resp)
  except urllib.error.HTTPError as e:code,result=e.code,json.load(e)
  assert code==status,(code,result)
  return result
 try:
  s.start(8192,plan_only=True)
  c=s.api(s.route+'/configuration')
  check('read-only schema and unloaded effective unknown',len(c['parameters'])==14 and c['configuration']['n_ctx']['effective'] is None)
  patch(dict(n_ctx=98304,n_batch=512,n_ubatch=256,preserve_resource_overrides=True,load_profile='auto'))
  check('Auto with fixed 96K/batch/ubatch',all(model()['resources'][k]==v for k,v in dict(n_ctx=98304,n_batch=512,n_ubatch=256).items()))
  patch(dict(load_profile='long_context',preserve_resource_overrides=True))
  check('profile change preserves explicit context',model()['resources']['n_ctx']==98304)
  patch(dict(n_ctx=None))
  check('individual context reset preserves batch', 'n_ctx' not in model()['resources'] and model()['resources']['n_ubatch']==256)
  patch(dict(automatic_parameters=['n_threads','n_ubatch']))
  patch(dict(n_ubatch=128))
  check('manual removes only its automatic dimension',model()['resources']['automatic_parameters']==['n_threads'])
  before=model();patch(dict(if_revision=before['revision']-1,n_batch=1024),409)
  check('stale CAS leaves snapshot unchanged',model()==before)
  for k,v in [('n_ctx',1),('n_batch',0),('cache_type_k','invalid'),('offload_kqv',1)]:
   patch({k:v},400);check('invalid '+k+' is atomic',model()==before)
  patch(dict(load_profile='auto'))
  check('legacy profile reset remains compatible',model()['resources']['n_ctx']==0 and model()['resources']['n_gpu_layers']==-1)
  patch(dict(load_profile='manual',preserve_resource_overrides=True,n_ctx=8192,n_gpu_layers=0 if a.backend=='cpu' else 0,n_batch=None,n_ubatch=None,n_threads=None,automatic_parameters=[]))
  check('manual partial inherits other fields','n_batch' not in model()['resources'])
  s.api(s.route+'/load',{})
  c=s.api(s.route+'/configuration')
  check('loaded revision exposes actual allocation',c['configuration']['n_ctx']['effective']==8192)
  patch(dict(n_ctx=4096))
  c=s.api(s.route+'/configuration')
  check('pending revision hides obsolete allocation',c['configuration']['n_ctx']['effective'] is None)
  s.api(s.route+'/unload',{});s.api(s.route+'/load',{})
  check('reload applies explicit context',s.api(s.route+'/configuration')['configuration']['n_ctx']['effective']==4096)
  s.api(s.route+'/unload',{})
  before=model();s.stop()
  s.log=(s.state/'server.log').open('a',encoding='utf8')
  s.process=subprocess.Popen([str(a.server),'serve','--data-dir',str(s.state)],env=s.env,stdout=s.log,stderr=s.log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
  until=time.monotonic()+120
  while True:
   try:s.api('/health',timeout=1);break
   except OSError:
    if time.monotonic()>until:raise TimeoutError('restart')
    time.sleep(.1)
  check('restart preserves preferences and revision',model()==before)
  patch({**{v['name']:None for v in c['parameters']},'automatic_parameters':[],'load_profile':c['defaults']['load_profile'],'preserve_resource_overrides':True})
  check('reset all removes individual overrides',not any(v['name'] in model()['resources'] for v in c['parameters']))
  r['status']='PASS';save()
 finally:s.stop()
