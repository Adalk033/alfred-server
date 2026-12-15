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

FIELDS = ('n_batch', 'n_ubatch', 'cache_type_k', 'cache_type_v', 'n_threads', 'n_threads_batch')


def candidates(baseline, fields, limit=4, thread_limit=None):
    """Small representative set, not a Cartesian product."""
    result = []
    if any(name in fields for name in ('n_threads','n_threads_batch')):
        variants=[{},dict(n_threads=4,n_threads_batch=4),dict(n_threads=8,n_threads_batch=8),
                  dict(n_threads=12,n_threads_batch=8)]
    else:
        variants=[{},dict(n_batch=256,n_ubatch=64),dict(n_batch=512,n_ubatch=128),
                  dict(n_batch=512,n_ubatch=64,cache_type_k='q8_0',cache_type_v='q8_0')]
    for changes in variants:
        row = dict(baseline)
        row.update({name:value for name,value in changes.items() if name in fields})
        if row['n_ubatch'] > row['n_batch']:continue
        if thread_limit and any(row.get(name,0)>thread_limit for name in ('n_threads','n_threads_batch')):continue
        if row not in result:result.append(row)

    return result[:limit]


def search(api, route, fields, workload, budget=96, limit=4, seconds=600,
           activate=False, save=lambda value: None):
    capabilities=api('/api/v1/system/status')
    if capabilities.get('calibration_api', 0) < 3:
        raise RuntimeError('Calibration API v3 is required; upgrade Server to use six-field isolated search')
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
    for row in candidates(baseline, fields, limit, capabilities.get('calibration_thread_limit')):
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
                try:code=json.load(error).get('error',{}).get('code','unknown_error')
                except (ValueError,TypeError,AttributeError):code='unknown_error'
                if not isinstance(code,str) or not re.fullmatch(r'[a-z0-9_]{1,64}',code):code='unknown_error'
                entry.update(status='conflict' if error.code==409 else 'request_failed',http_status=error.code,error_code=code)
                if code=='calibration_timeout':
                    entry['status']='time_limit';report['stopped']='calibration_deadline';save(report);break
                save(report);raise
            entry.update(status='quality_failed',last_run=api(route+'/calibration')['last_run'])
        except (TimeoutError,socket.timeout):
            try:api(route+'/calibration/cancel',{})
            except urllib.error.HTTPError as error:
                if error.code!=409:raise
            entry['status']='time_limit';report['stopped']='client_timeout';save(report);break
        report['elapsed_seconds']=time.monotonic()-started
        save(report)
    if activate and not report.get('stopped') and any(c.get('status')=='verified' for c in report['candidates']):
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
