"""Separate cold advisory planning, warm allocation and unload observations. No inference."""
import argparse
import json
import tempfile
import time
from pathlib import Path
from advanced_inference_validation import Experiment, sha256

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path);p.add_argument('gguf',type=Path);p.add_argument('output',type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cuda')
a=p.parse_args()
if a.output.exists():p.error('Use a new output')
a.server,a.gguf=a.server.resolve(strict=True),a.gguf.resolve(strict=True)
a.profile,a.gpu_layers='auto',0 if a.backend=='cpu' else -1
a.batch,a.ubatch,a.threads,a.threads_batch,a.flash_attn=512,64,0,0,-1
a.cache_k=a.cache_v='f16';a.context_limit,a.timeout,a.max_tokens=131072,300,512
a.thinking,a.reasoning_effort='off',None
r=dict(binary_sha256=sha256(a.server),backend=a.backend,model=a.gguf.name,
       measurement='One cold advisory graph, then warm-plan allocation; OS file cache not flushed',http=[])
with tempfile.TemporaryDirectory(prefix='alfred-load117-') as folder:
    s=Experiment(a,Path(folder)/'server','load')
    original=s.api
    def timed(route,*args,**kwargs):
        start=time.perf_counter()
        value=original(route,*args,**kwargs)
        if route.endswith(('/plan','/load','/unload')):
            r['http'].append(dict(operation=route.rsplit('/',1)[-1],elapsed_ms=(time.perf_counter()-start)*1000))
        return value
    s.api=timed
    try:
        loaded=s.start(4096,plan_only=True)
        r['before_load_resources']=s.api('/api/v1/system/resources')
        # start already performed the cold advisory query; allocation revalidates.
        r['cold_plan']=loaded
        s.api(s.route+'/load',{})
        r['allocated_plan']=s.api(s.route+'/plan')
        assert r['allocated_plan']['allocation_verified'] and r['allocated_plan']['allocated_context_length']==4096
        r['loaded_resources']=s.api('/api/v1/system/resources')
        state=s.api('/api/v1/system/status')
        r['identity']={k:state.get(k) for k in ('version','source_revision','binary_sha256','llama_commit')}
        model=s.api(s.route);r['model_identity']={k:model[k] for k in ('sha256','hash_kind')}
        s.api(s.route+'/unload',{})
        r['after_unload_resources']=s.api('/api/v1/system/resources')
        assert s.api('/api/v1/system/status')['state']!='loaded'
        r['status']='PASS'
    except Exception as error:
        r['status']='FAIL';r['error_type']=type(error).__name__;raise
    finally:
        s.stop();a.output.write_text(json.dumps(r,indent=2)+'\n',encoding='utf8')
