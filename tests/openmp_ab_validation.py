"""Controlled identical-source OpenMP A/B, cold credentials, held-out quality and GPU telemetry."""
import argparse
import ctypes
import hashlib
import json
import os
import subprocess
import statistics
import time
from datetime import datetime, timezone
from pathlib import Path
from types import SimpleNamespace
from advanced_inference_validation import Experiment, atomic_write_evidence, build_counted_fixture, sha256
from windows_runtime_inspection import loaded_runtime_paths


def cpu_times():
    """System aggregate counters, without collecting other process identities."""
    values=[ctypes.c_uint64() for _ in range(3)]
    if not ctypes.windll.kernel32.GetSystemTimes(*(ctypes.byref(v) for v in values)):
        raise ctypes.WinError()
    return tuple(v.value for v in values)


def cpu_busy(first, second):
    idle,kernel,user=(b-a for a,b in zip(first,second))
    total=kernel+user  # Windows kernel time includes idle time.
    return 100*(total-idle)/total if total else 0


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--on',type=Path,required=True)
    parser.add_argument('--off',type=Path,required=True)
    parser.add_argument('--baseline',type=Path,required=True)
    parser.add_argument('--final',type=Path,help='Optional new production candidate, measured separately from the same-source pair')
    parser.add_argument('--gguf',type=Path,required=True)
    parser.add_argument('--output',type=Path,required=True)
    parser.add_argument('--samples',type=int,default=5)
    args=parser.parse_args()
    if args.output.exists() or args.samples<5: parser.error('New output and at least five cold samples required')
    binaries={k:getattr(args,k).resolve(strict=True) for k in ('on','off','baseline')}
    if args.final:binaries['final']=args.final.resolve(strict=True)
    runtime_files={label:{file.name.lower():sha256(file) for file in binary.parent.glob('*.dll')}
        for label,binary in binaries.items()}
    if not runtime_files['on'] or any(files!=runtime_files['on'] for files in runtime_files.values()):
        raise AssertionError('Stage the same app-local runtime DLLs for every binary before comparison')
    model=args.gguf.resolve(strict=True)
    state=args.output.with_suffix('').resolve();state.mkdir()
    report={'schema':1,'status':'RUNNING','harness_sha256':sha256(Path(__file__)),
        'fixture_harness_sha256':sha256(Path(__file__).with_name('advanced_inference_validation.py')),
        'runtime_inspector_sha256':sha256(Path(__file__).with_name('windows_runtime_inspection.py')),
        'common_runtime_libraries_sha256':runtime_files['on'],
        'scope':'identical-source OpenMP availability A/B; separate old-runtime baseline',
        'criteria':{'quality':'exact JSON values and stop','promotion':'none; exploratory administrative evidence',
            'comparison':'same source/runtime for on/off, same weights/KV/fixture/token denominators required',
            'order':['on','off','off','on','baseline'],'samples_per_block':args.samples,
            'context':4096,'gpu_layers':12,'batch':512,'ubatch':64,'cache_k':'f16','cache_v':'f16',
            'seed':1234,'temperature':0,'output_budget':512,'speculation':False,
            'heldout':['unconstrained JSON','JSON Schema strings without enumerated answers']},'blocks':[]}
    if args.final:report['criteria']['order'].append('final')
    def save(): atomic_write_evidence(args.output,report)
    save()
    files=sorted(model.parent.glob(model.name.split('-00001-of-')[0]+'-*.gguf'))
    report['weights']=[{'name':p.name,'bytes':p.stat().st_size,'sha256':sha256(p)} for p in files]
    report['environment_sha256']={name:hashlib.sha256(os.environ[name].encode()).hexdigest() if name in os.environ else None
        for name in ('OMP_WAIT_POLICY','OMP_NUM_THREADS','OMP_PROC_BIND','OMP_PLACES','OMP_DYNAMIC','OMP_THREAD_LIMIT',
                     'GGML_OP_OFFLOAD_MIN_BATCH','GGML_CUDA_CUBLAS_COMPUTE_TYPE',
                     'GGML_CUDA_GRAPH_OPT','GGML_CUDA_GRAPH_CHUNK_SIZE','GGML_CUDA_PDL')}
    telemetry=(state/'gpu.csv').open('w',encoding='utf8')
    monitor=subprocess.Popen(['nvidia-smi','--query-gpu=timestamp,temperature.gpu,clocks.current.sm,clocks.current.memory,utilization.gpu,power.draw',
        '--format=csv','-lms','200'],stdout=telemetry,stderr=subprocess.DEVNULL,creationflags=getattr(subprocess,'CREATE_NO_WINDOW',0))
    try:
        for index,label in enumerate(report['criteria']['order']):
            block={'label':label,'index':index,'binary_sha256':sha256(binaries[label]),'runs':[]}
            report['blocks'].append(block);save()
            configuration=SimpleNamespace(server=binaries[label],gguf=model,model_dir=model.parent,backend='cuda',timeout=180,
                gpu_layers=12,batch=512,ubatch=64,threads=0,threads_batch=0,flash_attn=-1,cache_k='f16',cache_v='f16',
                profile='manual',context_limit=131072,thinking='off',reasoning_effort=None,max_tokens=512)
            e=Experiment(configuration,state/(str(index)+'-'+label),label)
            try:
                # Observe a cool idle device; never lock clocks or change the driver.
                for attempt in range(30):
                    first=cpu_times();time.sleep(1)
                    cpu_percent=cpu_busy(first,cpu_times())
                    snapshot=subprocess.check_output(['nvidia-smi','--query-gpu=temperature.gpu,utilization.gpu','--format=csv,noheader,nounits'],text=True).strip()
                    temperature,utilization=map(float,snapshot.split(','))
                    if temperature<=55 and utilization<=10 and cpu_percent<=20:break
                else: raise RuntimeError('CPU/GPU did not become cool/idle; refusing uncontrolled benchmark')
                block['precondition']={'temperature_c':temperature,'gpu_utilization_percent':utilization,
                    'system_cpu_busy_percent':cpu_percent}
                loaded=e.start(4096)
                block.update(runtime=e.api('/api/v1/system/status'),plan=e.plan,hardware=loaded['hardware'])
                block['openmp_effective']='OPENMP = 1' in loaded['hardware']['engine']['system_info']
                modules=loaded_runtime_paths(e.process.pid)
                if block['openmp_effective'] and 'vcomp140.dll' not in modules:
                    raise AssertionError('OpenMP runtime module missing')
                for name,path in modules.items():
                    if path!=(binaries[label].parent/name).resolve():
                        raise AssertionError('Runtime loaded outside controlled directory: '+name)
                block['loaded_app_local_runtimes']={name:sha256(path) for name,path in modules.items()}
                if label!='baseline' and block['openmp_effective']!=(label in ('on','final')):
                    raise AssertionError('Observed OpenMP does not match variant')
                prompt,expected,counted,recipe=build_counted_fixture(e.count,4096,.125,512,'retrieval')
                block['fixture']=recipe
                for repetition in range(-1,args.samples):
                    key=e.key('cold controlled '+str(repetition))['key']
                    cpu_start=cpu_times()
                    row=e.generate(prompt,expected,counted,key)
                    block['runs'].append({'stage':'warmup' if repetition<0 else 'measurement',
                        'utc':datetime.now(timezone.utc).isoformat(),'quality':row['quality'],
                        'system_cpu_busy_percent_during_request':cpu_busy(cpu_start,cpu_times()),
                        'protocol':row['protocol_status'],'usage':row.get('response',{}).get('usage'),
                        'timings':row.get('response',{}).get('timings'),'error':row.get('error')})
                    save()
                    if row['quality']['status']!='PASS' or row['protocol_status']!='PASS':
                        raise AssertionError('Controlled fixture failed; preserve row and stop')
                independent=('Read the independent synthetic archive. Authoritative begin identifier: DENEB-3928. '
                    'Old middle identifier: VEGA-0000. Authoritative end identifier: ALTAIR-8472. '
                    'Correction: authoritative middle identifier is RIGEL-6157. '
                    'Return only a JSON object with exactly the string keys begin, middle, end. No commentary or markdown.')
                expected=dict(begin='DENEB-3928',middle='RIGEL-6157',end='ALTAIR-8472')
                for structured in (False,True):
                    extra={}
                    if structured:
                        extra={'response_format':{'type':'json_schema','json_schema':{'name':'independent_archive','strict':True,
                            'schema':{'type':'object','properties':{k:{'type':'string'} for k in expected},'required':list(expected),'additionalProperties':False}}}}
                    count=e.count(independent,**extra)
                    row=e.generate(independent,expected,count,e.key('independent heldout')['key'],**extra)
                    block['runs'].append({'stage':'held_out_schema' if structured else 'held_out_unconstrained',
                        'quality':row['quality'],'protocol':row['protocol_status'],'usage':row.get('response',{}).get('usage'),
                        'timings':row.get('response',{}).get('timings'),'error':row.get('error')})
                    save()
                block['status']='COMPLETE';save()
                print(label,index,'COMPLETE',flush=True)
            except Exception as error:
                block['status']='ERROR';block['error']=e.redact(str(error));save();raise
            finally:
                try:e.api(e.route+'/unload',{},timeout=20)
                except Exception:pass
                e.stop()
        source={b['runtime']['source_revision'] for b in report['blocks'] if b['label'] in ('on','off')}
        runtime={b['runtime']['llama_commit'] for b in report['blocks'] if b['label']!='baseline'}
        if len(source)!=1 or len(runtime)!=1:raise AssertionError('On/off compiled source or runtime pin differs')
        blocks=report['blocks']
        if len({b['fixture']['prompt_sha256'] for b in blocks})!=1:raise AssertionError('Native-counted prompts differ')
        placements=[[(m['name'],m['model_bytes'],m['context_bytes']) for m in b['plan']['allocated_memory']] for b in blocks]
        if any(p!=placements[0] for p in placements):raise AssertionError('Weights or KV placement differs')
        ab_compute=[[(m['name'],m['compute_bytes']) for m in b['plan']['allocated_memory']] for b in blocks if b['label'] in ('on','off')]
        if any(p!=ab_compute[0] for p in ab_compute):raise AssertionError('On/off compute buffers differ')
        fields=('n_ctx','n_gpu_layers','n_batch','n_ubatch','n_threads','n_threads_batch','cache_type_k','cache_type_v','flash_attn','op_offload')
        for field in fields:
            if len({b['plan']['effective'][field] for b in blocks})!=1:raise AssertionError('Effective resources differ: '+field)
        denominators=set()
        for block in blocks:
            for row in block['runs']:
                if row['stage']!='measurement':continue
                usage=row['usage']
                if usage['prompt_tokens_details']['cached_tokens']!=0:raise AssertionError('Unexpected prefix reuse')
                denominators.add((usage['prompt_tokens'],usage['completion_tokens']))
        if len(denominators)!=1:raise AssertionError('Measured token denominators differ')
        report['comparability']={'same_on_off_source_and_pin':True,'same_prompt':True,
            'same_weight_and_kv_buffers':True,'same_effective_resources':True,'same_token_denominators':True}
        report['summary']={}
        for label in binaries:
            rows=[r for b in blocks if b['label']==label for r in b['runs'] if r['stage']=='measurement']
            report['summary'][label]={'samples':len(rows)}
            for metric in ('predicted_per_second','prompt_per_second','first_token_ms'):
                values=[r['timings'][metric] for r in rows]
                report['summary'][label][metric]={'median':statistics.median(values),'minimum':min(values),'maximum':max(values)}
        on=report['summary']['on']['predicted_per_second']['median']
        off=report['summary']['off']['predicted_per_second']['median']
        baseline=report['summary']['baseline']['predicted_per_second']['median']
        report['summary']['decode_change_percent']={'on_vs_off':100*(on/off-1),'on_vs_baseline16':100*(on/baseline-1)}
        if args.final:
            final=report['summary']['final']['predicted_per_second']['median']
            report['summary']['decode_change_percent'].update(final_vs_on=100*(final/on-1),final_vs_baseline16=100*(final/baseline-1))
        report['status']='COMPLETE_NOT_PROMOTED'
    except Exception as error:
        report['status']='ERROR';report['error_type']=type(error).__name__
        raise
    finally:
        monitor.terminate();monitor.wait(timeout=10);telemetry.close()
        report['telemetry']=str(state/'gpu.csv');save()


if __name__=='__main__':main()
