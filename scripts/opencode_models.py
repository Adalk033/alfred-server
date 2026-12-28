"""Generate a credential-free OpenCode model overlay from Alfred /v1/models JSON."""
import argparse
import copy
import json
import math
import re
import sys
from pathlib import Path
from urllib.parse import urlsplit

NATIVE_VARIANTS = {'off','on','none','minimal','low','medium','high','max','xhigh'}
# Verified on installed OpenCode 1.19.6. Extended levels remain available in V2;
# its V1 compatible SDK silently omitted xhigh in the captured wire probe.
V1_EFFORTS = {'low','medium','high'}


def model_overlay(row, format='v2'):
    meta = row['alfred']
    caps = meta.get('capabilities') or {}
    controls = caps.get('controls', {})
    # Fresh native template probes preserve syntax-compatible variants while
    # weights are unloaded. They never promote historical runtime capabilities.
    if not caps and meta.get('metadata', {}).get('inspection_current') is True:
        controls = copy.deepcopy(meta['metadata'].get('discovered_controls', {}))
        for control in controls.values():
            control['supported'] = (control.get('native') is True and control.get('detected') is True
                                    and control.get('validation') == 'template_render_verified')
        caps = {'controls': controls, 'reasoning': 'effort' if controls.get('reasoning_effort', {}).get('supported')
                else 'toggle' if controls.get('enable_thinking', {}).get('supported') else 'unavailable'}
    variants = []
    toggle = controls.get('enable_thinking', {}).get('supported') is True
    effort = controls.get('reasoning_effort', {})
    if toggle:
        variants.extend(dict(id=name, body=dict(enable_thinking=value))
                        for name, value in [('off', False), ('on', True)])
    if effort.get('supported') is True:
        for level in effort.get('values') or caps.get('reasoning_effort_levels') or []:
            if level not in ('none', 'minimal', 'low', 'medium', 'high', 'max', 'xhigh'):
                continue
            body = dict(reasoning_effort=level)
            if toggle and level != 'none':
                body['enable_thinking'] = True
            variants.append(dict(id=level, body=body))
    ctx = meta['context']
    # Keep a useful input budget when the absolute output ceiling spans the window.
    window = row['context_length']
    maximum = row['max_output_tokens']
    limit = maximum if maximum <= window // 2 else ctx['recommended_output']
    model = dict(limit=dict(context=window, output=limit))
    if variants:
        model.update(variants=variants, compatibility=dict(reasoningField='reasoning_content',
                                                           requireReasoning=False))
    if format == 'v1':
        # V1 only forwards agent temperature when this model capability is
        # enabled. Publish support from a current runtime sampling observation;
        # do not force a user temperature or infer it from an unloaded template.
        sample_temperature = (caps.get('sampling_defaults') or {}).get('temp')
        if type(sample_temperature) in (str, int, float):
            try:
                observed_temperature = float(sample_temperature)
                if math.isfinite(observed_temperature) and 0 <= observed_temperature <= 2:
                    model['temperature'] = True
            except ValueError:
                pass
        mapped={name:{'disabled':True} for name in NATIVE_VARIANTS-{'off','on'}}
        for variant in variants:
            body=variant['body']
            if 'reasoning_effort' in body and body['reasoning_effort'] not in V1_EFFORTS:
                continue
            mapped[variant['id']]=body
        model.pop('compatibility',None)
        model['variants']=dict(sorted(mapped.items()))
        reasoning=caps.get('reasoning')
        if reasoning is not None:
            model['reasoning']=reasoning not in (False,None,'unavailable')
            if model['reasoning']:model['interleaved']={'field':'reasoning_content'}
        if isinstance(caps.get('tool_calls'),bool):model['tool_call']=caps['tool_calls']
    return model


def read_jsonc(text):
    out=[];quoted=False;escaped=False;i=0
    while i<len(text):
        ch=text[i]
        if quoted:
            out.append(ch)
            if escaped:escaped=False
            elif ch=='\\':escaped=True
            elif ch=='"':quoted=False
            i+=1;continue
        if ch=='"':quoted=True;out.append(ch);i+=1;continue
        if text[i:i+2]=='//':
            end=text.find('\n',i);i=len(text) if end<0 else end;continue
        if text[i:i+2]=='/*':
            end=text.find('*/',i+2)
            if end<0:raise ValueError('Unterminated JSONC comment')
            i=end+2;continue
        out.append(ch);i+=1
    text=''.join(out).lstrip('\ufeff');out=[];quoted=False;escaped=False
    for i,ch in enumerate(text):
        if quoted:
            out.append(ch)
            if escaped:escaped=False
            elif ch=='\\':escaped=True
            elif ch=='"':quoted=False
        elif ch=='"':quoted=True;out.append(ch)
        elif ch==',' and text[i+1:].lstrip().startswith(('}',']')):continue
        else:out.append(ch)
    return json.loads(''.join(out))


def reject_literal_credentials(value, headers=False):
    if isinstance(value,dict):
        for key,item in value.items():
            normalized=re.sub('[^a-z]','',key.lower())
            sensitive=normalized in {'apikey','xapikey','apitoken','authtoken','authorization','password','token','secret','clientsecret','accesstoken','refreshtoken','credential','credentials'} or headers and normalized not in {'accept','contenttype','useragent'}
            if sensitive and item not in (None,''):
                if not isinstance(item,str) or not re.fullmatch(r'(?:Bearer\s+)?\{env:[A-Za-z_][A-Za-z0-9_]*\}',item):
                    raise ValueError('Base configuration contains literal credentials or opaque headers; use environment references or a standalone overlay')
            if isinstance(item,str) and (normalized.endswith('url') or normalized=='endpoint'):
                url=urlsplit(item)
                if url.username or url.password or url.query or url.fragment:
                    raise ValueError('Base configuration contains URL credentials or opaque URL parameters; use a standalone overlay')
            reject_literal_credentials(item,normalized=='headers')
    elif isinstance(value,list):
        for item in value:reject_literal_credentials(item,headers)


def overlay(catalog, provider, format='v2', variants_only=False, base=None, prune=False):
    if not re.fullmatch(r'[A-Za-z0-9_.-]{1,64}',provider):raise ValueError('Expected a provider ID without /, # or whitespace')
    models={};catalog_ids=set()
    for row in catalog['data']:
        if row.get('owned_by')!='local':continue
        identity=row['id']
        if not isinstance(identity,str) or not identity or len(identity)>256 or any(c in identity for c in '#\r\n'):
            raise ValueError('Invalid public model ID')
        if identity in catalog_ids:raise ValueError('Duplicate public model ID')
        catalog_ids.add(identity)
        model=model_overlay(row,format)
        if variants_only:
            model={k:v for k,v in model.items() if k!='limit'}
            variants=model.get('variants',[])
            if not (any(not v.get('disabled') for v in variants.values()) if isinstance(variants,dict) else variants):continue
        models[identity]=model
    if not models and not (base is not None and prune and not variants_only):raise ValueError('No supported local models/variants. Load target models and refresh discovery; native declarations alone do not certify runtime support.')
    key='provider' if format=='v1' else 'providers'
    result=copy.deepcopy(base) if base is not None else {}
    reject_literal_credentials(result)
    opposite='providers' if key=='provider' else 'provider'
    if opposite in result:raise ValueError('Base configuration uses another OpenCode major format')
    providers=result.setdefault(key,{})
    if not isinstance(providers,dict):raise ValueError('Expected a provider mapping')
    target=providers.setdefault(provider,{})
    if not isinstance(target,dict):raise ValueError('Expected a provider object')
    existing=target.get('models',{})
    if not isinstance(existing,dict):raise ValueError('Expected a model mapping')
    updated={k:copy.deepcopy(v) for k,v in existing.items() if not prune or k in catalog_ids}
    for identity,generated in models.items():
        previous=copy.deepcopy(existing.get(identity,{}))
        if not isinstance(previous,dict):raise ValueError('Expected a model object')
        old_variants=previous.get('variants',{})
        for managed in ['variants','compatibility','reasoning','interleaved','tool_call']:
            previous.pop(managed,None)
        if format=='v1' and isinstance(old_variants,dict):
            custom={k:v for k,v in old_variants.items() if k not in NATIVE_VARIANTS}
            generated['variants']={**custom,**generated.get('variants',{})}
        elif format=='v2' and isinstance(old_variants,list):
            custom=[v for v in old_variants if isinstance(v,dict) and v.get('id') not in NATIVE_VARIANTS]
            if custom:generated['variants']=custom+generated.get('variants',[])
        previous.update(generated);updated[identity]=previous
    target['models']=updated
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('provider', help='Existing OpenCode provider ID')
    parser.add_argument('--variants-only',action='store_true',
                        help='Leave dynamic limits to the discovery plugin (requires discover=true)')
    parser.add_argument('--format',choices=['v1','v2'],default='v2',help='V2 stays the default; installed OpenCode 1.x requires V1')
    parser.add_argument('--base-config',type=Path,help='Read JSON/JSONC and print a merged candidate; never modifies the original')
    parser.add_argument('--prune',action='store_true',help='Remove absent models only from the named provider in the generated candidate')
    args = parser.parse_args()
    try:
        base=read_jsonc(args.base_config.read_text(encoding='utf8')) if args.base_config else None
        result=overlay(json.load(sys.stdin),args.provider,args.format,args.variants_only,base,args.prune)
    except (ValueError,KeyError,TypeError) as error:parser.error(str(error))
    print(json.dumps(result,indent=2))
