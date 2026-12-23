"""Bounded real long-context inference. Native counts, cold credentials, held-out facts; metadata only."""
import argparse
import hashlib
import json
import os
import re
import tempfile
import time
from pathlib import Path
from advanced_inference_validation import Experiment, build_counted_fixture, sha256, atomic_write_evidence


def held_out_fixture(lines, kind):
    values=dict(begin='DENEB-3928',middle='RIGEL-6157',end='ALTAIR-8472')
    facts={max(0,lines//8):'AUTHORITATIVE begin identifier: '+values['begin'],
           lines//3:'Obsolete middle identifier: VEGA-0000. This will be corrected later.',
           3*lines//5:'CORRECTION: authoritative middle identifier is '+values['middle'],
           7*lines//8:'AUTHORITATIVE end identifier: '+values['end']}
    parts=['Public independent synthetic archive; later corrections supersede earlier entries.\n<reference>\n']
    for i in range(lines):
        if i in facts:parts.append(facts[i]+'.\n')
        parts.append(f'Archive record {i:06d}: nominal reading 42; unrelated parcel ZETA000.\n')
    parts.append('</reference>\nRetrieve the authoritative begin, corrected middle and end identifiers. '
                 'Return only JSON with exactly the string keys begin, middle, end. No commentary or markdown.')
    return ''.join(parts),values


p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path)
p.add_argument('gguf',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--backend',choices=['cpu','cuda'],default='cuda')
p.add_argument('--profile',choices=['auto','manual','performance','long_context'],default='auto')
p.add_argument('--gpu-layers',type=int,help='Explicit placement input; use with manual to bypass automatic fitting')
p.add_argument('--context',type=int,required=True)
p.add_argument('--fill',type=float,nargs='+',required=True)
p.add_argument('--samples',type=int,default=1)
p.add_argument('--held-out',action='store_true')
p.add_argument('--only-held-out',action='store_true',help='Directed independent quality probe; no warmup or measured repetition')
p.add_argument('--cache-k',default='f16',choices=['f16','q8_0','q4_0'])
p.add_argument('--cache-v',default='f16',choices=['f16','q8_0','q4_0'])
p.add_argument('--batch',type=int,default=512)
p.add_argument('--ubatch',type=int,default=64)
p.add_argument('--threads',type=int,default=0)
p.add_argument('--threads-batch',type=int,default=0)
p.add_argument('--flash',type=int,choices=[-1,0,1],default=-1)
p.add_argument('--offload-threshold',default='native')
p.add_argument('--op-offload',choices=['native','on','off'],default='native',help='Optional per-context native host-operation offload permission (Server 1.0.16+)')
p.add_argument('--reasoning-effort')
p.add_argument('--thinking',choices=['off','on'],default='off')
p.add_argument('--json-schema',action='store_true')
p.add_argument('--budget',type=int,default=512)
p.add_argument('--seconds',type=int,default=1800)
p.add_argument('--kind',choices=['retrieval','code','instructions'],default='retrieval')
p.add_argument('--optimization-objective',help='Opt in on the temporary model only; negotiate Selection API before allocating')
a=p.parse_args()
op_offload_mode=a.op_offload
a.op_offload=None if a.op_offload=='native' else a.op_offload=='on'
if a.output.exists() or a.samples<1 or a.seconds<30 or any(not 0<x<1 for x in a.fill):p.error('New output, positive repetitions and valid limits required')
if any(a.context*x+a.budget>a.context for x in a.fill):p.error('Occupancy plus output reserve exceeds the context')
a.server,a.gguf=a.server.resolve(strict=True),a.gguf.resolve(strict=True)
a.gpu_layers=(0 if a.backend=='cpu' else -1) if a.gpu_layers is None else a.gpu_layers
if a.profile=='manual' and a.gpu_layers<0:p.error('Manual requires explicit nonnegative --gpu-layers')
a.flash_attn=a.flash
a.context_limit=max(131072,a.context);a.timeout=1200;a.max_tokens=a.budget
report=dict(schema=2,binary_sha256=sha256(a.server),model=a.gguf.name,context=a.context,
            harness_sha256=sha256(Path(__file__)),
            transport_harness_sha256=sha256(Path(__file__).with_name('advanced_inference_validation.py')),
            request_timeout_seconds=1200,
            parameters=dict(profile=a.profile,gpu_layers=a.gpu_layers,batch=a.batch,ubatch=a.ubatch,cache_k=a.cache_k,cache_v=a.cache_v,
              threads=a.threads,threads_batch=a.threads_batch,flash=a.flash,offload_threshold=a.offload_threshold,op_offload=op_offload_mode),
            seed=1234,temperature=0,generation_budget=a.budget,workload=a.kind,
            requested_reasoning=a.reasoning_effort,requested_thinking=a.thinking,structured=a.json_schema,
            warmups=0 if a.only_held_out else 1,measured_repetitions=0 if a.only_held_out else a.samples,
            directed_held_out_only=a.only_held_out,
            eligibility='EXPLORATORY_NOT_PROMOTED',repetitions_required_for_promotion=5,
            wall_limit_seconds=a.seconds,cases=[],status='in_progress')
if a.optimization_objective is not None:
 report['parameters']['optimization_objective']=a.optimization_objective
def save():atomic_write_evidence(a.output,report)
started=time.monotonic();deadline=started+a.seconds
with tempfile.TemporaryDirectory(prefix='alfred-long115-') as root:
 s=Experiment(a,Path(root)/'server','long-context')
 if a.offload_threshold=='native':s.env.pop('GGML_OP_OFFLOAD_MIN_BATCH',None)
 else:s.env['GGML_OP_OFFLOAD_MIN_BATCH']=str(int(a.offload_threshold))
 try:
  save();loaded=s.start(a.context)
  assert s.context==a.context,'Explicit context was not allocated exactly'
  status=s.api('/api/v1/system/status')
  report['runtime_identity']={k:status.get(k) for k in ('version','source_revision','binary_sha256','llama_commit','backend')}
  report['native_controls']=loaded['native_controls']
  report['environment']={k:s.env.get(k) for k in ('GGML_OP_OFFLOAD_MIN_BATCH','GGML_CUDA_CUBLAS_COMPUTE_TYPE')}
  report['plan']=s.plan;report['hardware']=loaded['hardware']
  model=s.api(s.route);report['model_identity']={k:model[k] for k in ('sha256','hash_kind')}
  report['model_identity']['metadata']={k:model['metadata'].get(k) for k in ('architecture','quantization','template_sha256','native_context_length')}
  save()
  for fill in a.fill:
   case=dict(target_occupancy=fill,runs=[]);report['cases'].append(case);save()
   steps=[('held_out',held_out_fixture)] if a.only_held_out else [('warmup',None)]+[('measurement',None)]*a.samples
   if a.held_out and not a.only_held_out:steps.append(('held_out',held_out_fixture))
   for index,(stage,builder) in enumerate(steps):
    if time.monotonic()>=deadline:
     case['status']='TIME_LIMIT';report['status']='TIME_LIMIT';break
    extra={}
    if a.json_schema:
     schema=dict(type='object',properties={k:dict(type='string') for k in ('begin','middle','end')},
                 required=['begin','middle','end'],additionalProperties=False)
     extra=dict(response_format=dict(type='json_schema',json_schema=dict(name='public_retrieval',strict=True,schema=schema)))
    prompt,expected,preflight,recipe=build_counted_fixture(lambda text:s.count(text,**extra),s.context,fill,a.budget,a.kind,builder,refine_occupancy=True)
    if preflight['prompt_tokens']/s.context<fill-.002:raise ValueError('Native occupancy target not reached')
    assert preflight['prompt_tokens']+a.budget<=s.context
    key=s.key(f'cold {fill} {stage} {index}')['key']
    a.timeout=min(1200,max(1,deadline-time.monotonic()))
    pending=dict(stage=stage,quality='NOT_EVALUATED',protocol='RUNNING',native_preflight=preflight,
                 request_timeout_seconds=a.timeout,
                 actual_occupancy=preflight['prompt_tokens']/s.context,
                 prompt_sha256=hashlib.sha256(prompt.encode()).hexdigest(),fixture_recipe=recipe)
    case['runs'].append(pending);save()
    sample=s.generate(prompt,expected,preflight,key=key,**extra)
    metrics=sample.get('engine_metrics',{})
    timings=sample.get('response',{}).get('timings',{})
    row=dict(stage=stage,fixture_version='public_distributed_corrections_v2' if builder else 'public_multi_region_v1',
       prompt_sha256=hashlib.sha256(prompt.encode()).hexdigest(),native_preflight=preflight,
       actual_occupancy=preflight['prompt_tokens']/s.context,quality=sample['quality']['status'],
       exact_values=sample['quality'].get('exact_values'),finish_reason=sample['quality'].get('finish_reason'),
       protocol=sample['protocol_status'],http_ms=sample['client_http_ms'],timings=timings,
       server_metrics={k:metrics.get(k) for k in ('prefill_tokens_per_second','decode_tokens_per_second',
        'engine_ttft_ms','server_latency_ms','prompt_tokens','cached_prompt_tokens','completion_tokens','resource_planning_ms')})
    visible=sample.get('response',{}).get('choices',[{}])[0].get('message',{}).get('content')
    row['format_valid']=sample['quality'].get('json_parse_error') is None if sample['quality'].get('exact_values') is not None else None
    row['expected_values_present']=all(value in visible for value in expected.values()) if isinstance(visible,str) else None
    if sample.get('error'):
     row['protocol_error_type']=sample.get('error_type')
     if sample.get('error_kind')=='request_timeout':row['error_code']='client_request_timeout'
     else:
      try:
       problem=json.loads(sample['error']);row['http_status']=problem.get('http_status')
       code=problem.get('body',{}).get('error',{}).get('code')
       row['error_code']=code if isinstance(code,str) and re.fullmatch(r'[a-z0-9_]{1,64}',code) else 'unknown_error'
      except (ValueError,TypeError,AttributeError):row['error_code']='protocol_verification_failed'
    pending.update(row)
    if row['protocol']!='PASS' or row['quality']!='PASS' or metrics.get('cached_prompt_tokens')!=0:
     case['failure_category']='wall_limit' if time.monotonic()>=deadline else 'request_timeout' if row.get('error_code')=='client_request_timeout' else 'protocol' if row['protocol']!='PASS' else 'quality' if row['quality']!='PASS' else 'unexpected_prefix_reuse'
     case['status']='TIME_LIMIT' if case['failure_category'] in ('wall_limit','request_timeout') else 'FAIL';report['status']=case['status'];save();break
    case['status']='PASS';save()
    print(a.gguf.name,a.context,fill,stage,row['quality'],flush=True)
   if case.get('status')!='PASS':break
  if report['status']=='in_progress':report['status']='PASS'
 except Exception as error:
  report['status']='ERROR';report['error_type']=type(error).__name__
  raise
 finally:
  report['elapsed_seconds']=time.monotonic()-started
  try:
   s.api(s.route+'/unload',{},timeout=30)
   report['resources_after_unload']=s.api('/api/v1/system/resources',timeout=30)
  except Exception:report['unload_observation']='unavailable'
  save();s.stop()
print(report['status'])
