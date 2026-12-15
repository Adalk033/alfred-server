"""Bounded administrative calibration. Run only on an idle server you administer.

Uses public fixtures in the server; never submits user conversations. Preferences
are never changed to evaluate candidates. Activation is explicit and revision-checked.
Credentials come from ALFRED_ADMIN_KEY, never from command-line arguments.
"""
import argparse
import json
import os
import socket
import re
import time
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

FIELDS = ('n_batch', 'n_ubatch', 'cache_type_k', 'cache_type_v')


def candidates(baseline, fields, limit=4):
    """Small representative set, not a Cartesian product."""
    result = []
    for batch, ubatch, kv in ((None, None, None), (256, 64, None),
                             (512, 128, None), (512, 64, 'q8_0')):
        row = dict(baseline)
        for name, value in zip(FIELDS, (batch, ubatch, kv, kv)):
            if name in fields and value is not None:
                row[name] = value
        if row['n_ubatch'] > row['n_batch']:
            continue
        if row not in result:
            result.append(row)
    return result[:limit]


def search(api, route, fields, workload, budget=96, limit=4, seconds=600,
           activate=False, save=lambda value: None):
    if api('/api/v1/system/status').get('calibration_api', 0) < 2:
        raise RuntimeError('Server does not support isolated calibration candidates; upgrade before searching')
    started = time.monotonic()
    deadline = started + seconds
    model = api(route)
    original = model['resources']
    revision = model['revision']
    plan = api(route + '/plan')
    baseline = {name: plan['configuration'][name]['configured'] for name in FIELDS}
    report = dict(schema=2, workload=workload, generation_budget=budget,
        automatic_parameters=fields, candidate_limit=limit, time_limit_seconds=seconds,
        candidates=[], restored=True, preferences_modified=False, initial_revision=revision,
        isolation='server_ephemeral_resources')
    save(report)
    for row in candidates(baseline, fields, limit):
        if deadline - time.monotonic() < 30:
            report['stopped']='time_limit';break
        entry=dict(resources=row);report['candidates'].append(entry)
        try:
            measured=api(route+'/calibration/run',dict(workload=workload,
                max_completion_tokens=budget,resources=row,expected_revision=revision,
                timeout_seconds=min(180,max(1,int(deadline-time.monotonic())))),
                timeout=min(185,max(1,deadline-time.monotonic())))
            entry.update(status='verified',record=measured['record'])
        except urllib.error.HTTPError as error:
            if error.code!=422:
                entry.update(status='conflict' if error.code==409 else 'request_failed',http_status=error.code)
                save(report);raise
            entry.update(status='quality_failed',last_run=api(route+'/calibration')['last_run'])
        except (TimeoutError,socket.timeout):
            try:api(route+'/calibration/cancel',{})
            except urllib.error.HTTPError as error:
                if error.code!=409:raise
            entry['status']='time_limit';save(report);break
        report['elapsed_seconds']=time.monotonic()-started
        save(report)
    if activate:
        api(route+'/settings',dict(automatic_parameters=fields,calibration_workload=workload,
            calibration_budget=budget,if_revision=revision),method='PATCH')
    report['selection']=api(route+'/calibration')
    save(report)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('url')
    parser.add_argument('model', help='administrative mdl_ identifier')
    parser.add_argument('output', type=Path)
    parser.add_argument('--fields', nargs='+', choices=FIELDS, required=True)
    parser.add_argument('--workload', required=True)
    parser.add_argument('--budget', type=int, choices=(96,192,256,512), default=96)
    parser.add_argument('--candidates', type=int, choices=range(1,5), default=4)
    parser.add_argument('--seconds', type=int, choices=range(30,901), default=600)
    parser.add_argument('--activate', action='store_true')
    args = parser.parse_args()
    if not re.fullmatch(r'mdl_[a-f0-9]{16}', args.model):
        parser.error('Expected an administrative model identifier')
    url = urllib.parse.urlparse(args.url)
    if url.scheme != 'https' and not (url.scheme == 'http' and url.hostname in ('127.0.0.1','localhost','::1')):
        parser.error('HTTPS is required outside loopback')
    if args.output.exists():
        parser.error('Use a new output file')
    key = os.environ['ALFRED_ADMIN_KEY']
    def api(path, body=None, method=None, timeout=30):
        request = urllib.request.Request(args.url.rstrip('/')+path,
            data=None if body is None else json.dumps(body).encode(),
            headers={'Authorization':'Bearer '+key,'Content-Type':'application/json'}, method=method)
        with urllib.request.urlopen(request,timeout=timeout) as response:
            return json.load(response)
    def save(value):
        args.output.write_text(json.dumps(value,indent=2)+'\n',encoding='utf8')
    search(api, '/api/v1/models/'+args.model, args.fields, args.workload,
           args.budget, args.candidates, args.seconds, args.activate, save)
    print('Calibration complete; isolated candidates finished; evidence: '+str(args.output))


if __name__ == '__main__':
    main()
