"""Opt-in 256 MiB checkpoint costs and functional equivalence on a temporary server. No KV/text persisted."""
import argparse
import json
import tempfile
import urllib.request
from pathlib import Path
from advanced_inference_validation import Experiment, fixture, sha256, atomic_write_evidence

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('server',type=Path)
p.add_argument('gguf',type=Path)
p.add_argument('output',type=Path)
p.add_argument('--lines',type=int,default=80)
p.add_argument('--checkpoint-mib',type=int,choices=[0,64,256],default=256)
p.add_argument('--only-tools',action='store_true',help='Directed cold/rewind/repeat/tool-definition transition')
a=p.parse_args()
a.prefix_checkpoint_mib=a.checkpoint_mib
if a.output.exists():p.error('Use a new output')
a.server,a.gguf=a.server.resolve(strict=True),a.gguf.resolve(strict=True)
a.backend,a.profile,a.gpu_layers='cuda','auto',-1
a.batch,a.ubatch,a.threads,a.threads_batch,a.flash_attn=512,64,0,0,-1
a.cache_k=a.cache_v='f16';a.context_limit,a.timeout,a.max_tokens=16384,240,512
a.thinking,a.reasoning_effort='off',None
report=dict(binary_sha256=sha256(a.server),model=a.gguf.name,checkpoint_mib=a.checkpoint_mib,
            policy='existing opt-in; no adaptive policy enabled',only_tools=a.only_tools,rows=[],status='in_progress')
def save():atomic_write_evidence(a.output,report)
with tempfile.TemporaryDirectory(prefix='alfred-checkpoint115-') as root:
 s=Experiment(a,Path(root)/'server','checkpoint-cost')
 s.env.pop('GGML_OP_OFFLOAD_MIN_BATCH',None)
 try:
  s.start(8192)
  assert s.api('/api/v1/system/status')['calibration_api']>=3
  report['runtime_identity']={k:v for k,v in s.api('/api/v1/system/status').items()
                            if k in ('version','source_revision','binary_sha256','llama_commit')}
  report['plan']=s.plan
  key_a=s.key('public prefix A')['key'];key_b=s.key('public prefix B')['key']
  prompt,expected=fixture(a.lines)
  phases=('cold','rewind','repeat','tools_change') if a.only_tools else (
    'cold','rewind','repeat','edit','other_credential','other_rewind','other_repeat',
    'configuration_change','history_extension','history_compaction','instruction_change','tools_change')
  for phase in phases:
   if phase=='edit':
    replacements=dict(begin='DENEB-3928',middle='RIGEL-6157',end='ALTAIR-8472')
    for field,value in replacements.items():prompt=prompt.replace(expected[field],value)
    expected=replacements
   if phase=='configuration_change':
    s.api(s.route+'/unload',{})
    req=urllib.request.Request(s.base+s.route+'/settings',json.dumps(dict(n_ubatch=32)).encode(),
     {'Authorization':'Bearer '+s.admin,'Content-Type':'application/json'},method='PATCH')
    with urllib.request.urlopen(req,timeout=240) as r:json.load(r)
    s.api(s.route+'/load',{})
   key=key_b if not a.only_tools and phase in ('other_credential','other_rewind','other_repeat','configuration_change',
                          'history_extension','history_compaction','instruction_change','tools_change') else key_a
   extra={}
   if phase=='history_extension':
    extra['messages']=[dict(role='user',content=prompt),dict(role='assistant',content=json.dumps(expected)),
      dict(role='user',content='Recall the three identifiers from the archive. Return only the same JSON object.')]
   if phase=='instruction_change':prompt='New instruction: preserve the three requested fields and output JSON only.\n'+prompt
   if phase=='tools_change':
    caps=s.api('/v1/models/'+s.model_id)['alfred']['capabilities']
    if not caps.get('tool_calls',False):
     report['rows'].append(dict(phase=phase,status='UNSUPPORTED',reason='not_advertised'));save();continue
    extra=dict(tools=[dict(type='function',function=dict(name='public_archive_lookup',
      description='Synthetic tool definition. Do not call it.',parameters=dict(type='object',
       properties=dict(id=dict(type='string')),required=['id'],additionalProperties=False)))],tool_choice='none')
   preflight=s.count(prompt,**extra)
   result=s.generate(prompt,expected,preflight,key=key,**extra)
   metrics=result.get('engine_metrics',{});plan=metrics.get('resource_plan',{})
   timings=result.get('response',{}).get('timings',{})
   row=dict(phase=phase,quality=result['quality']['status'],protocol=result['protocol_status'],
    native_preflight=preflight,http_ms=result['client_http_ms'],timings=timings,
    checkpoint={k:v for k,v in plan.items() if k.startswith('prefix_checkpoint') or k=='checkpoint_budget_bytes'},
    server_metrics={k:metrics.get(k) for k in ('server_latency_ms','prefill_tokens_per_second',
      'decode_tokens_per_second','engine_ttft_ms','cached_prompt_tokens')})
   report['rows'].append(row);save()
   assert row['quality']=='PASS' and row['protocol']=='PASS',phase
   assert plan.get('prefix_checkpoint_bytes',0)<=a.checkpoint_mib*1048576
   if phase in ('cold','other_credential','configuration_change'):assert timings['cached_n']==0
   print(phase,row['quality'],timings.get('prefix_cache_status'),flush=True)
  report['restoration_observed']=any(x.get('timings',{}).get('prefix_cache_status')=='checkpoint_restored' for x in report['rows'])
  report['status']='PASS'
 except Exception as error:
  report['status']='FAIL';report['error_type']=type(error).__name__
  raise
 finally:
  try:
   s.api(s.route+'/unload',{});report['resources_after_unload']=s.api('/api/v1/system/resources')
  except Exception:pass
  save();s.stop()
print(report['status'])
