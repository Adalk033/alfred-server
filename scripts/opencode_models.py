"""Generate an OpenCode V2 model overlay from a trusted Alfred /v1/models JSON on stdin."""
import argparse
import json
import sys


def model_overlay(row):
    meta = row['alfred']
    caps = meta.get('capabilities') or {}
    controls = caps.get('controls', {})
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
    return model


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('provider', help='Existing OpenCode provider ID')
    parser.add_argument('--variants-only',action='store_true',
                        help='Leave dynamic limits to the discovery plugin (requires discover=true)')
    args = parser.parse_args()
    if not args.provider.strip() or '/' in args.provider or '#' in args.provider:
        parser.error('Expected a provider ID without / or #')
    catalog = json.load(sys.stdin)
    models = {r['id']:model_overlay(r) for r in catalog['data'] if r.get('owned_by')=='local'}
    if not models:
        parser.error('Expected at least one local Alfred model')
    if args.variants_only:
        models = {name:{k:v for k,v in model.items() if k!='limit'}
                  for name,model in models.items() if model.get('variants')}
        if not models:
            parser.error('No supported variants. Load the target models and refresh discovery first.')
    print(json.dumps({'providers':{args.provider:{'models':models}}}, indent=2))
