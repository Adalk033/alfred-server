"""Verify generated packages and payloads without running or installing a setup."""
import argparse
import json
from pathlib import Path
from advanced_inference_validation import sha256


def verify(directory):
    directory=directory.resolve(strict=True)
    payload=directory/'payload'
    manifest_path=payload/'package-manifest.json'
    manifest=json.loads(manifest_path.read_text(encoding='utf-8-sig'))
    paths=set()
    for entry in manifest['files']:
        path=(payload/entry['path']).resolve(strict=True)
        if not path.is_relative_to(payload) or path==manifest_path:
            raise AssertionError('Manifest path escapes payload or includes itself')
        relative=path.relative_to(payload).as_posix().casefold()
        if relative in paths:raise AssertionError('Duplicate manifest path')
        paths.add(relative)
        if not path.is_file() or path.stat().st_size!=entry['bytes'] or sha256(path)!=entry['sha256']:
            raise AssertionError('Payload file does not match manifest: '+relative)
        if path.suffix.lower() in ('.gguf','.db','.sqlite','.sqlite3','.key','.dpapi','.snapshot','.pdb','.lib'):
            raise AssertionError('Private/model/development artifact in payload')
    actual={p.relative_to(payload).as_posix().casefold() for p in payload.rglob('*') if p.is_file() and p!=manifest_path}
    if actual!=paths:raise AssertionError('Unmanifested or missing payload files')
    if manifest['product']=='Alfred Server' and 'vcomp140.dll' not in paths:
        raise AssertionError('Server package omits OpenMP runtime')
    setups=list(directory.glob('*setup.exe'))
    if len(setups)!=1:raise AssertionError('Expected one generated setup')
    return dict(status='PASS',product=manifest['product'],version=manifest['version'],
        source_commit=manifest['source_commit'],files=len(paths),
        manifest_sha256=sha256(manifest_path),setup=str(setups[0]),setup_sha256=sha256(setups[0]),
        metadata=manifest['metadata'])


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--package-dir',type=Path,action='append',required=True)
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    if a.output.exists():p.error('New output required')
    report={'scope':'offline payload/manifest verification; setups never executed','packages':[]}
    try:
        for directory in a.package_dir:report['packages'].append(verify(directory))
        report['status']='PASS'
    except Exception as error:
        report.update(status='FAIL',error_type=type(error).__name__)
        raise
    finally:a.output.write_text(json.dumps(report,indent=2),encoding='utf8')
    print(json.dumps({'status':report['status'],'packages':len(report['packages'])}))


if __name__=='__main__':main()
