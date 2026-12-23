"""Capture a synthetic inference with fixed phase markers; never a throughput benchmark."""
import argparse
import json
import os
import subprocess
from pathlib import Path
from types import SimpleNamespace
from advanced_inference_validation import Experiment, build_counted_fixture, sha256


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--server',type=Path,required=True)
    p.add_argument('--gguf',type=Path,required=True)
    p.add_argument('--nsys',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True,help='New evidence directory')
    p.add_argument('--graph-granularity',choices=('graph','node'),default='node')
    p.add_argument('--require-cpu-counters',action='store_true',help='Require observed Windows CPU accounting in all three phases')
    a=p.parse_args()
    a.output=a.output.resolve();a.output.mkdir(exist_ok=False)
    args=SimpleNamespace(server=a.server.resolve(strict=True),gguf=a.gguf.resolve(strict=True),
        backend='cuda',timeout=240,gpu_layers=12,batch=512,ubatch=64,threads=0,
        threads_batch=0,flash_attn=-1,cache_k='f16',cache_v='f16',profile='manual',
        context_limit=131072,thinking='off',reasoning_effort=None,max_tokens=512)
    original=subprocess.Popen
    def profiled(command,*pos,**kw):
        if len(command)>1 and command[1]=='serve':
            command=[str(a.nsys.resolve(strict=True)),'profile','--trace=cuda,nvtx',
                '--cuda-graph-trace='+a.graph_granularity,
                '--sample=none','--cpuctxsw=none','--output='+str(a.output/'trace'),*command]
        return original(command,*pos,**kw)
    subprocess.Popen=profiled
    e=Experiment(args,a.output/'state','phase-trace')
    report={'scope':'instrumented synthetic trace; profiling overhead, not performance evidence',
        'binary_sha256':sha256(args.server),'gguf_sha256':sha256(args.gguf),
        'harness_sha256':sha256(Path(__file__)),'cuda_graph_granularity':a.graph_granularity,'status':'RUNNING'}
    if os.name=='nt':
        import ctypes
        report['windows_elevated']=bool(ctypes.windll.shell32.IsUserAnAdmin())
    try:
        loaded=e.start(4096)
        report.update(runtime=e.api('/api/v1/system/status'),plan=e.plan,hardware=loaded['hardware'])
        manifest=e.api(e.route)
        report['model_identity']={k:manifest[k] for k in ('sha256','hash_kind','total_size_bytes')}
        report['model_identity']['files']=[{k:part[k] for k in ('filename','sha256','size_bytes')}
                                          for part in manifest['files']]
        report['model_identity']['metadata']={k:manifest['metadata'].get(k) for k in
            ('architecture','quantization','template_sha256','native_context_length')}
        prompt,expected,count,recipe=build_counted_fixture(e.count,4096,.125,512,'retrieval')
        result=e.generate(prompt,expected,count,e.key('synthetic phase trace')['key'])
        report.update(fixture=recipe,quality=result['quality'],protocol=result['protocol_status'],
            timings=result.get('response',{}).get('timings'),error=result.get('error'))
        e.api('/api/v1/system/stop',{})
        e.process.wait(timeout=120)
        if not (a.output/'trace.nsys-rep').is_file():raise RuntimeError('Nsight report missing')
        report['status']='CAPTURED' if result['protocol_status']=='PASS' else 'PROTOCOL_FAILED'
    except Exception as error:
        report.update(status='ERROR',error=e.redact(str(error)))
        raise
    finally:
        try:
            if e.process and e.process.poll() is None:
                e.api('/api/v1/system/stop',{},timeout=5);e.process.wait(timeout=120)
        except Exception:pass
        e.stop();subprocess.Popen=original
        (a.output/'report.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    subprocess.run([str(a.nsys),'export','--type=sqlite','--output='+str(a.output/'trace.sqlite'),
        str(a.output/'trace.nsys-rep')],check=True,timeout=180)
    analyzer=Path(__file__).resolve().parents[1]/'scripts/analyze-inference-trace.py'
    import sys
    subprocess.run([sys.executable,str(analyzer),str(a.output/'trace.sqlite'),
        '--output',str(a.output/'phases.json')],check=True,timeout=60)
    if a.require_cpu_counters:
        phases=json.loads((a.output/'phases.json').read_text())['phases']
        accounting={name:[p['host_cpu_accounting'] for p in phases if p['phase']==name]
                    for name in ('alfred.model_load','alfred.prefill','alfred.decode')}
        complete=all(len(rows)==1 and rows[0]['status']=='observed' and
                     rows[0]['counters_ns']['process_user_ns']>0 for rows in accounting.values())
        report.update(cpu_accounting_required=True,cpu_accounting_complete=complete,phase_accounting=accounting)
        if not complete:report['status']='CPU_ACCOUNTING_MISSING'
        elif report.get('quality',{}).get('status')!='PASS':report['status']='QUALITY_FAILED'
        (a.output/'report.json').write_text(json.dumps(report,indent=2),encoding='utf8')
        if report['status']!='CAPTURED':raise RuntimeError('Required phase CPU accounting or quality gate failed; evidence preserved')
    print('CAPTURED_AND_ANALYZED',a.output,flush=True)


if __name__=='__main__':main()
