"""Native capability evidence is binary-bound; fresh template variants survive upgrade/restart."""
import argparse
import json
import sqlite3
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from advanced_inference_validation import Experiment, sha256
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from opencode_models import overlay

p=argparse.ArgumentParser(description=__doc__)
for name in ('old','new','gguf','output'):p.add_argument(name,type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cpu')
a=p.parse_args()
if a.output.exists():p.error('Use a new output')
a.old,a.new,a.gguf=[v.resolve(strict=True) for v in (a.old,a.new,a.gguf)]
a.server=a.old;a.profile='auto';a.gpu_layers=0 if a.backend=='cpu' else -1
a.batch,a.ubatch,a.threads,a.threads_batch,a.flash_attn=512,64,0,0,-1
a.cache_k=a.cache_v='f16';a.context_limit,a.timeout,a.max_tokens=16384,240,256
a.thinking,a.reasoning_effort='off',None
r=dict(old_sha256=sha256(a.old),new_sha256=sha256(a.new),backend=a.backend,cases=[])
def check(name,value):
    assert value,name
    r['cases'].append(dict(name=name,status='PASS'))
    a.output.write_text(json.dumps(r,indent=2)+'\n',encoding='utf8')
with tempfile.TemporaryDirectory(prefix='alfred-capabilities117-') as folder:
    s=Experiment(a,Path(folder)/'server','capability')
    def public():return s.api('/v1/models/'+s.model_id)
    def variants(row):
        model=overlay(dict(data=[row]),'alfred')['providers']['alfred']['models'][row['id']]
        return sorted(v['id'] for v in model.get('variants',[]))
    def snapshot():
        databases=list(s.state.rglob('*.db'))+list(s.state.rglob('*.sqlite3'))+list(s.state.rglob('*.sqlite'))
        assert len(databases)==1
        db=sqlite3.connect(databases[0])
        try:return json.loads(db.execute('SELECT value FROM documents WHERE kind=? AND id=?',('models',s.route.rsplit('/',1)[-1])).fetchone()[0])
        finally:db.close()
    def restart(binary):
        s.stop();s.log=(s.state/'server.log').open('a',encoding='utf8')
        s.process=subprocess.Popen([str(binary),'serve','--data-dir',str(s.state)],env=s.env,
            stdout=s.log,stderr=s.log,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
        until=time.monotonic()+120
        while True:
            try:s.api('/health',timeout=1);return
            except OSError:
                if s.process.poll() is not None or time.monotonic()>until:raise
                time.sleep(.1)
    try:
        s.start(4096)
        before=s.api(s.route);expected=variants(public())
        check('baseline has native reasoning variants',bool(expected))
        restart(a.new);row=public()
        check('legacy native capabilities not promoted across runtime',row['alfred']['capabilities'] is None)
        check('fresh template inspection is current',row['alfred']['metadata']['inspection_current'] is True)
        check('variants preserved without allocating weights',variants(row)==expected and s.api('/api/v1/system/status')['state']!='loaded')
        check('old snapshot retained privately without being advertised',snapshot()['capabilities']==before['capabilities'] and s.api(s.route)['capabilities'] is None)
        s.api(s.route+'/load',{});saved=snapshot()
        check('new native snapshot bound to runtime and digest',isinstance(saved['capabilities_identity'],str) and len(saved['capabilities_identity'])==64 and len(saved['capabilities_sha256'])==64)
        check('bounded history preserves original snapshot',any(v['capabilities']==before['capabilities'] for v in saved['capability_history']) and len(saved['capability_history'])<=4)
        reader=s.key('capability reader')['key']
        check('private binding and history do not leak through model read',not any(k in s.api(s.route,key=reader) for k in ('capabilities_identity','capabilities_sha256','capability_history')))
        restart(a.new);row=public()
        check('same binary can reuse verified snapshot after restart',isinstance(row['alfred']['capabilities'],dict) and variants(row)==expected)
        for mode in ('payload','identity','invalid_digest_type'):
            s.stop()
            databases=list(s.state.rglob('*.db'))+list(s.state.rglob('*.sqlite3'))+list(s.state.rglob('*.sqlite'))
            assert len(databases)==1
            db=sqlite3.connect(databases[0])
            try:
                admin=s.route.rsplit('/',1)[-1]
                value=json.loads(db.execute('SELECT value FROM documents WHERE kind=? AND id=?',('models',admin)).fetchone()[0])
                if mode=='payload':value['capabilities']['untrusted_fixture_marker']=True
                elif mode=='identity':value['capabilities_identity']='0'*64
                else:value['capabilities_sha256']=123
                db.execute('UPDATE documents SET value=? WHERE kind=? AND id=?',(json.dumps(value),'models',admin));db.commit()
            finally:db.close()
            restart(a.new);row=public()
            check(mode+' mismatch never promotes native snapshot',row['alfred']['capabilities'] is None and variants(row)==expected)
            s.api(s.route+'/load',{})
        r['status']='PASS'
    finally:
        s.stop();a.output.write_text(json.dumps(r,indent=2)+'\n',encoding='utf8')
