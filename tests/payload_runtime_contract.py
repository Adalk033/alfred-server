"""Packaged Server inference/restart with PATH limited to payload and Windows."""
import argparse
import json
import os
import subprocess
import tempfile
import time
from pathlib import Path
from advanced_inference_validation import Experiment, fixture, sha256
from windows_runtime_inspection import loaded_runtime_paths



p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path)
p.add_argument('gguf',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cpu')
p.add_argument('--reasoning-effort')
p.add_argument('--json-schema',action='store_true')
a=p.parse_args()
if a.output.exists():p.error('Use a new output')
a.server,a.gguf=a.server.resolve(strict=True),a.gguf.resolve(strict=True)
a.profile,a.gpu_layers='auto',0 if a.backend=='cpu' else -1
a.batch,a.ubatch,a.threads,a.threads_batch,a.flash_attn=512,64,0,0,-1
a.cache_k=a.cache_v='f16'
a.context_limit,a.timeout,a.max_tokens=16384,240,256
a.thinking='off'
r=dict(binary_sha256=sha256(a.server),backend=a.backend,cases=[],path_scope='payload + Windows only')
with tempfile.TemporaryDirectory(prefix='alfred-payload117-') as root:
    s=Experiment(a,Path(root)/'server','payload')
    windows=Path(os.environ['SystemRoot'])
    s.env['PATH']=os.pathsep.join(map(str,(a.server.parent,windows/'System32',windows)))
    try:
        s.start(4096)
        if os.name=='nt':
            modules=loaded_runtime_paths(s.process.pid)
            assert modules.get('vcomp140.dll')==(a.server.parent/'vcomp140.dll').resolve(), 'OpenMP was not loaded from payload'
            for name,path in modules.items():
                assert path==(a.server.parent/name).resolve(), 'Runtime resolved outside payload: '+name
            r['loaded_app_local_runtimes']={name:sha256(path) for name,path in modules.items()}
        r['identity']={k:v for k,v in s.api('/api/v1/system/status').items()
                       if k in ('version','source_revision','binary_sha256','llama_commit','pinned_native_source_revision')}
        for stage in ('initial','restart'):
            if stage=='restart':
                s.stop()
                s.log=(s.state/'server.log').open('a',encoding='utf8')
                s.process=subprocess.Popen([str(a.server),'serve','--data-dir',str(s.state)],env=s.env,
                    stdout=s.log,stderr=s.log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
                until=time.monotonic()+120
                while True:
                    try:s.api('/health',timeout=1);break
                    except OSError:
                        if s.process.poll() is not None or time.monotonic()>until:raise
                        time.sleep(.1)
                # Tokenizer preflight is metadata-only while unloaded. Obtain
                # a real allocation before demanding exact native counters.
                s.api(s.route+'/load',{})
            prompt,expected=fixture(20,'retrieval')
            extra={}
            if a.json_schema:
                schema=dict(type='object',properties={k:dict(type='string') for k in ('begin','middle','end')},
                            required=['begin','middle','end'],additionalProperties=False)
                extra=dict(response_format=dict(type='json_schema',json_schema=dict(name='public_payload',strict=True,schema=schema)))
            sample=s.generate(prompt,expected,s.count(prompt,**extra),key=s.key('payload '+stage)['key'],**extra)
            if sample['protocol_status']!='PASS' or sample['quality']['status']!='PASS':
                r['failed_stage']=stage
                r['synthetic_failure']=s.redact(sample)
            assert sample['protocol_status']=='PASS' and sample['quality']['status']=='PASS'
            r['cases'].append(dict(stage=stage,protocol='PASS',quality='PASS'))
        assert s.api('/api/v1/system/status')['binary_sha256']==r['binary_sha256']
        r['status']='PASS'
    except Exception as error:
        r['status']='FAIL';r['error_type']=type(error).__name__;raise
    finally:
        s.stop();a.output.write_text(json.dumps(r,indent=2)+'\n',encoding='utf8')
