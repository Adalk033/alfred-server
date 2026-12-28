"""Curate public execution-provenance evidence from complete isolated pressure banks."""
import argparse
import csv
import json
import re
from pathlib import Path
from advanced_inference_validation import sha256
from joint_optimization_contract import measured_execution_matches


def summarize(path, require_distinct_fallback=False, require_job_schema=False):
    raw = json.loads(path.read_text(encoding='utf-8-sig'))
    assert raw['status'] == 'PASS' and raw['expected'] == 'safe'
    assert raw['reservation_released_finally'] and raw['own_monitor_stopped']
    record = raw['measured_record']
    assert record['measurement_schema'] == 7 and record['verified_repetitions'] >= 5
    assert record['validation_status'] == 'held_out_pass' and record['validation_repetitions'] == 1
    fingerprint = record['validation_execution_fingerprint']
    assert len(fingerprint) == 64 and len(record['samples']) == record['verified_repetitions']
    assert all(sample['execution_fingerprint'] == fingerprint for sample in record['samples'])
    assert raw['runtime_identity']['binary_sha256'] == raw['binary_sha256']
    if require_job_schema:
        assert raw.get('last_run_schema') == record['measurement_schema']
    assert raw['physical_reservation']['cuda_malloc_verified']
    assert raw['physical_reservation']['cuda_memset_synchronized']
    reservation = raw['physical_reservation']
    delta = reservation['before']['free_bytes'] - reservation['after']['free_bytes']
    assert delta >= reservation['bytes'] * .9
    assert [case['state'] for case in raw['cases']] == ['baseline', 'pressure', 'recovery']
    cases = []
    for case in raw['cases']:
        plan = case['plan']
        matches = measured_execution_matches(record, plan)
        source = case['configuration']['selection_source']
        assert case['measured_execution_matches'] is matches
        assert plan['calibration_evidence']['execution_verification']['matches_measurement'] is matches
        assert source != 'measured_calibration' or matches
        if require_job_schema and source=='configured_fallback':
            assert case['persistent_document_preserved'] is True
            assert case['placement_document_sha256']==raw['cases'][0]['placement_document_sha256']
        assert case['quality']['status'] == case['protocol'] == 'PASS'
        assert plan['allocation_verified'] and plan['effective']['n_ctx'] == 8192
        footprint = {kind: {field: sum(row[field] for row in plan['allocated_memory'] if row['kind'] == kind)
            for field in ('model_bytes', 'context_bytes', 'compute_bytes')} for kind in ('device', 'host')}
        cases.append(dict(state=case['state'], effective=plan['effective'], measured_execution_matches=matches,
            selection_source=source, placement_replayed=plan['calibration_evidence'].get('placement_replayed', False),
            placement_cache={key: plan.get('placement_cache', {}).get(key) for key in ('hit', 'source', 'reason', 'persistent', 'persistence_status')},
            planning_metrics={key: plan.get('planning_metrics', {}).get(key) for key in ('total_ms', 'fit_calls', 'measure_calls', 'fit_ms', 'measure_ms')},
            placement_document_sha256=case.get('placement_document_sha256'),
            persistent_fallback_document_preserved=case.get('persistent_document_preserved'),
            rejection_reason=plan['calibration_evidence'].get('rejection_reason'), logical_buffers=footprint,
            quality='PASS', protocol='PASS'))
    assert any(case['measured_execution_matches'] and case['selection_source'] == 'measured_calibration' for case in cases)
    if require_distinct_fallback:
        assert cases[1]['selection_source'] == 'configured_fallback'
        assert cases[1]['effective']['n_ubatch'] != record['resource_inputs']['n_ubatch']
        assert raw['cases'][1]['configuration']['configured'] == cases[1]['effective']['n_ubatch']
    telemetry = path.with_suffix('.gpu.csv')
    assert sha256(telemetry) == raw['telemetry_sha256']
    with telemetry.open(encoding='utf-8') as stream:
        samples = list(csv.DictReader(stream, skipinitialspace=True))
    assert samples
    ranges = {}
    for column in ('temperature.gpu', 'clocks.current.sm', 'clocks.current.memory'):
        name = next(key for key in samples[0] if key.split(' [')[0] == column)
        values = [float(re.search(r'\d+(?:\.\d+)?', row[name])[0]) for row in samples]
        ranges[column] = dict(min=min(values), max=max(values))
    candidates = []
    for candidate in raw['search']['candidates']:
        summary = dict(status=candidate['status'], resources=candidate['resources'])
        if candidate['status'] == 'verified':
            measured = candidate['record']
            assert measured['verified_repetitions'] >= 5 and measured['validation_status'] == 'held_out_pass'
            summary.update(cold_samples=measured['verified_repetitions'], held_out='PASS',
                metrics={key: measured[key] for key in ('prefill_tps_median', 'decode_tps_median', 'latency_ms_median')},
                effective=measured['allocation']['effective'],
                logical_buffers={kind: {field: sum(row[field] for row in measured['allocation']['allocated_memory'] if row['kind']==kind)
                    for field in ('model_bytes','context_bytes','compute_bytes')} for kind in ('host','device')})
        candidates.append(summary)
    identity_keys = ('version', 'source_revision', 'binary_sha256', 'llama_commit', 'calibration_execution_api')
    return dict(status='VALIDATED_SCOPED', raw_file=path.name, raw_sha256=sha256(path),
        curator_sha256=sha256(Path(__file__)), job_measurement_schema=raw.get('last_run_schema'),
        job_schema_consistency_required=require_job_schema,
        binary_sha256=raw['binary_sha256'], runtime={key: raw['runtime_identity'].get(key) for key in identity_keys},
        harness_sha256=raw['harness_sha256'], observer_sha256=raw['execution_observer_sha256'],
        weights=raw['weight_files'], pressure_bytes=reservation['bytes'], observed_driver_delta_bytes=delta,
        candidates=candidates,
        measurement_schema=record['measurement_schema'], cold_samples=record['verified_repetitions'], held_out='PASS',
        measured_execution_fingerprint=fingerprint,
        measured_metrics={key: record[key] for key in ('decode_tps_median', 'prefill_tps_median', 'latency_ms_median', 'ttft_ms_median')},
        measured_inputs=record['resource_inputs'], cases=cases, distinct_numeric_fallback_verified=require_distinct_fallback,
        reservation_released=True, own_monitor_stopped=True, telemetry_samples=len(samples),
        telemetry_sha256=raw['telemetry_sha256'], global_telemetry_ranges=ranges,
        limits=['Static buffers are logical allocation, not continuous WDDM residency or resident host RAM.',
            'Global telemetry is not decode-exclusive; clocks and external load were not fixed.',
            'Directed bounded quality checks do not certify every task, long context, active Flash Attention or a global optimum.'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bank', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--require-distinct-fallback', action='store_true')
    parser.add_argument('--require-job-schema', action='store_true')
    args = parser.parse_args()
    if args.output.exists(): parser.error('New evidence output required')
    result = summarize(args.bank, args.require_distinct_fallback, args.require_job_schema)
    args.output.write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
    print(result['status'])


if __name__ == '__main__':
    main()
