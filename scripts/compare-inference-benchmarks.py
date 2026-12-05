"""Compare paired harness runs only when inference conditions match.

Output is a local result artifact, never a general model recommendation.
"""
import argparse
import json
from pathlib import Path
import statistics


def configuration(row):
    request = row['request']
    # Historical neutral engine defaults for penalties were both zero.
    fields = ('seed', 'temperature', 'top_p', 'top_k', 'min_p', 'repeat_penalty', 'max_tokens')
    result = {key: request.get(key) for key in fields}
    result.update({key: request.get(key, 0) for key in ('presence_penalty', 'frequency_penalty')})
    result['messages'] = request['messages']
    result['resources'] = row['requested_resources']
    for key in ('enable_thinking', 'reasoning_effort', 'chat_template_kwargs'):
        result[key] = request.get(key)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    before, after = (json.loads(path.read_text(encoding='utf-8-sig')) for path in (args.before, args.after))
    report = {'before': str(args.before.resolve()), 'after': str(args.after.resolve()),
              'before_binary_sha256': before['binary_sha256'], 'after_binary_sha256': after['binary_sha256'],
              'groups': [], 'limitations': ['Small sample: median/range only, no tail percentiles or significance claim.',
                                           'HTTP success does not establish response quality.',
                                           'Thermal state, clocks and background system load are not controlled.']}
    for model in before['models']:
        contexts = sorted({row['context'] for row in before['runs'] if row['model'] == model})
        for context in contexts:
            old = [row for row in before['runs'] if row['model'] == model and row['context'] == context and not row['warmup']]
            new = [row for row in after['runs'] if row['model'] == model and row['context'] == context and not row['warmup']]
            item = {'model': model, 'context': context, 'comparable': True, 'reasons': []}
            if model not in after['models'] or before['models'][model]['sha256'] != after['models'][model]['sha256']:
                item['reasons'].append('model hash mismatch')
            if not old or len(old) != len(new):
                item['reasons'].append('missing or unequal repetitions')
            for left, right in zip(old, new):
                if left['status'] != 'PASS' or right['status'] != 'PASS':
                    item['reasons'].append('failed attempt')
                    continue
                if configuration(left) != configuration(right):
                    item['reasons'].append('different requested inference configuration')
                for key in ('prompt_tokens', 'completion_tokens', 'cached_prompt_tokens'):
                    if left['engine_metrics'].get(key) != right['engine_metrics'].get(key):
                        item['reasons'].append('different token denominator: ' + key)
            item['comparable'] = not item['reasons']
            if item['comparable']:
                for field in ('decode_tokens_per_second', 'prefill_ms', 'decode_ms', 'tokenize_ms'):
                    pairs = [[row['engine_metrics'][field] for row in rows] for rows in (old, new)]
                    medians = [statistics.median(values) for values in pairs]
                    item[field] = {'before_median': medians[0], 'after_median': medians[1],
                        'before_range': [min(pairs[0]), max(pairs[0])], 'after_range': [min(pairs[1]), max(pairs[1])],
                        'change_percent': (medians[1] / medians[0] - 1) * 100 if medians[0] else None}
            report['groups'].append(item)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + '\n', encoding='utf8')
    print(json.dumps(report['groups'], ensure_ascii=False))
    return int(any(not item['comparable'] for item in report['groups']))


if __name__ == '__main__':
    raise SystemExit(main())
