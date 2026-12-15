"""Bounded administrative calibration. Run only on an idle server you administer.

Uses public fixtures in the server; never submits user conversations. Preferences
are temporarily changed and restored. No search runs in normal completions.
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
    started = time.monotonic()
    deadline = started + seconds
    original = api(route)['resources']
    report = dict(schema=1, workload=workload, generation_budget=budget,
                  automatic_parameters=fields, candidate_limit=limit,
                  time_limit_seconds=seconds, candidates=[], restored=False,
                  original_preferences={name: original.get(name) for name in (*FIELDS, 'automatic_parameters')})
    save(report)
    # Changing preferences invalidates other sessions' placement: administrative,
    # sequential operation only. Hold all non-search preferences fixed.
    try:
        api(route + '/settings', {'automatic_parameters': []}, method='PATCH')
        api(route + '/unload', {})
        plan = api(route + '/plan')
        baseline = {name: plan['configuration'][name]['configured'] for name in FIELDS}
        for row in candidates(baseline, fields, limit):
            if deadline - time.monotonic() < 30:
                report['stopped'] = 'time_limit'
                break
            entry = dict(resources=row)
            report['candidates'].append(entry)
            api(route + '/unload', {})
            api(route + '/settings', row, method='PATCH')
            preflight = api(route + '/plan')
            entry['preflight_status'] = preflight.get('status')
            if preflight.get('status') not in ('estimated_fit', 'loaded'):
                entry['status'] = 'infeasible'
                save(report)
                continue
            try:
                measured = api(route + '/calibration/run',
                    dict(workload=workload, max_completion_tokens=budget),
                    timeout=min(185, max(1, deadline-time.monotonic())))
                entry.update(status='verified', record=measured['record'])
            except urllib.error.HTTPError as error:
                if error.code == 409:
                    run = api(route+'/calibration')['last_run']
                    if run and run.get('reason') == 'calibration_interrupted':
                        entry.update(status='interrupted',last_run=run)
                        report['stopped'] = 'calibration_deadline'
                        break
                if error.code != 422:
                    raise
                entry.update(status='quality_failed',
                             last_run=api(route+'/calibration')['last_run'])
            except (TimeoutError, socket.timeout):
                try:
                    api(route+'/calibration/cancel', {})
                except urllib.error.HTTPError as error:
                    if error.code != 409:
                        raise
                # A bounded grace period lets the worker release its resources.
                until = time.monotonic()+15
                while api(route+'/calibration')['last_run']['state'] == 'calibrating':
                    if time.monotonic() > until:
                        raise TimeoutError('Calibration cancellation still pending')
                    time.sleep(.1)
                entry['status'] = 'time_limit'
                break
            save(report)
    finally:
        api(route + '/unload', {})
        api(route + '/settings', {name: original.get(name) for name in FIELDS}, method='PATCH')
        api(route + '/settings', {'automatic_parameters': original.get('automatic_parameters', [])}, method='PATCH')
        report['restored'] = True
        report['elapsed_seconds'] = time.monotonic()-started
        save(report)
    if activate:
        api(route + '/settings', dict(automatic_parameters=fields,
            calibration_workload=workload, calibration_budget=budget), method='PATCH')
    report['selection'] = api(route + '/calibration')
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
    print('Calibration complete; preferences restored; evidence: '+str(args.output))


if __name__ == '__main__':
    main()
