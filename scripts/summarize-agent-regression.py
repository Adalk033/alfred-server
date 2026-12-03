"""Summarize all Nexus attempts without replacing the original trial results.

Recheck the six existing synthetic artifacts against the original CLI verifier.
No inference, credentials, model loading, or edits to artifacts are performed.
"""
import argparse
import hashlib
import json
import subprocess
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cli-root', required=True, type=Path)
    parser.add_argument('--evidence', type=Path, default=Path(__file__).resolve().parents[1] / 'docs/architecture/evidence')
    args = parser.parse_args()
    names = [
        'phase11-agent-nexus-final.json',
        'phase11-agent-nexus-repaired.json',
        'phase11-agent-nexus-12k.json',
        'phase11-agent-nexus-last.json',
        'phase11-agent-nexus-guided.json',
    ]
    reports = [(name, json.loads((args.evidence / name).read_text(encoding='utf-8'))) for name in names]
    initial = reports[0][1]
    rows = []
    evaluate = """
import {readFileSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
const {inspectHtml} = await import(pathToFileURL(process.argv[1]));
const {options} = await import(pathToFileURL(process.argv[2]));
const html = readFileSync(process.argv[3], 'utf8');
const findings = inspectHtml(html, options);
if (!/how (?:it )?works/i.test(html)) findings.push('Missing how-it-works explanation');
console.log(JSON.stringify({findings}));
process.exitCode = findings.length ? 1 : 0;
"""
    for first in initial['runs']:
        identity = (first['model'], first['repetition'])
        history = []
        for name, report in reports:
            for attempt in report['runs']:
                if (attempt['model'], attempt['repetition']) == identity:
                    history.append({
                        'evidence': name, 'context_tokens': report['context_tokens'],
                        'artifact_pass': attempt.get('artifact_pass', False),
                        'exit_code': attempt.get('exit_code'),
                        'client_result': attempt.get('report', {}).get('result'),
                        'assisted_follow_up': attempt.get('assisted_follow_up', False),
                    })
        workspace = Path(initial['workspace_root']) / f"{identity[0].split('/')[1]}-nexus-{identity[1]}"
        artifact = workspace / 'index.html'
        checked = subprocess.run([
            'node', '--input-type=module', '-e', evaluate,
            str(args.cli_root / 'src/verifiers/html.js'), str(args.cli_root / 'test/fixtures/nexus.js'), str(artifact),
        ], capture_output=True, text=True, encoding='utf-8', check=False)
        if checked.returncode not in (0, 1) or not checked.stdout.strip():
            raise RuntimeError(checked.stderr or 'Verifier did not produce a result')
        evaluation = json.loads(checked.stdout)
        files = sorted(path.name for path in workspace.iterdir() if path.name != '.git')
        rows.append({
            'model': identity[0], 'repetition': identity[1], 'history': history,
            'artifact_sha256': hashlib.sha256(artifact.read_bytes()).hexdigest(),
            'artifact_path': str(artifact), 'artifacts': files, 'evaluation': evaluation,
            'artifact_pass': checked.returncode == 0 and files == ['index.html'],
        })
    result = {
        'schema_version': 1, 'fixture': 'nexus', 'evaluation_scope': 'original deterministic HTML constraints; subjective visual quality not proven',
        'fresh_autonomous': {'runs': len(initial['runs']), 'artifact_pass': sum(bool(row.get('artifact_pass')) for row in initial['runs']),
                             'client_finished': sum(row.get('report', {}).get('result') == 'finished' for row in initial['runs'])},
        'latest': {'runs': len(rows), 'artifact_pass': sum(row['artifact_pass'] for row in rows),
                   'client_finished': sum(row['history'][-1]['client_result'] == 'finished' for row in rows),
                   'assisted_cases': sum(any(attempt['assisted_follow_up'] for attempt in row['history']) for row in rows)},
        'cases': rows,
    }
    target = args.evidence / 'phase11-agent-summary.json'
    target.write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    print(json.dumps({key: result[key] for key in ['fresh_autonomous', 'latest']}))


if __name__ == '__main__':
    main()
