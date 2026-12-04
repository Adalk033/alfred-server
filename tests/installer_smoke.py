"""Opt-in Windows setup lifecycle QA in an isolated directory, never over an existing installation."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time
import urllib.request
import winreg


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--setup', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--hold-desktop', action='store_true', help='Keep the isolated Desktop open until it is closed during visual QA')
    args = parser.parse_args()
    repo = Path(__file__).resolve().parents[1]
    setup = args.setup.resolve()
    assert setup.is_relative_to(repo / 'out/installers'), 'Use a setup generated in this checkout'
    manifest = json.loads((setup.parent / 'payload/package-manifest.json').read_text(encoding='utf-8-sig'))
    product = manifest['product']
    server = product == 'Alfred Server'
    app_id = '{D5ED05C6-63E4-4DAA-A38B-7BD21AA1E07C}' if server else '{BE45BE5C-BA8D-4D36-AB89-03D9ED358CB7}'
    registry_path = 'Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\' + app_id + '_is1'

    def registration():
        try:
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, registry_path, 0, winreg.KEY_READ | winreg.KEY_WOW64_64KEY) as key:
                return {name: winreg.QueryValueEx(key, name)[0] for name in ['DisplayName', 'DisplayVersion', 'InstallLocation']}
        except FileNotFoundError:
            return None

    assert registration() is None, 'Existing installation found; QA refuses to replace it'
    group = Path(os.environ['APPDATA']) / 'Microsoft/Windows/Start Menu/Programs' / product
    assert not group.exists(), 'Existing Start Menu group found; QA refuses to change it'
    root = Path(tempfile.mkdtemp(prefix='setup-qa-', dir=repo / 'out'))
    installed = root / product
    data = root / 'isolated-user-data'
    data.mkdir()
    sentinel = data / 'preserve.txt'
    sentinel.write_text('preserve application data', encoding='utf-8')
    report = {'product': product, 'setup': str(setup), 'setup_sha256': hashlib.sha256(setup.read_bytes()).hexdigest(),
              'root': str(root), 'installed': str(installed), 'checks': []}
    args.output.parent.mkdir(parents=True, exist_ok=True)

    def save():
        args.output.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')

    def check(name, condition):
        assert condition, name
        report['checks'].append({'case': name, 'status': 'PASS'})
        save()

    def execute(program, arguments, name):
        completed = subprocess.run([str(program), *arguments], timeout=240, creationflags=subprocess.CREATE_NO_WINDOW)
        check(name, completed.returncode == 0)

    def verify_files():
        for entry in manifest['files']:
            file = installed / entry['path']
            assert file.resolve().is_relative_to(installed.resolve()), 'Manifest path escapes install directory'
            assert file.is_file() and hashlib.sha256(file.read_bytes()).hexdigest() == entry['sha256'], entry['path']

    flags = ['/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/SP-', '/TASKS=', f'/DIR={installed}']
    child = None
    marker_created = False
    save()
    try:
        execute(setup, [*flags, f'/LOG={root / "install.log"}'], 'install-exit-zero')
        registered = registration()
        check('windows-app-registration', registered is not None and registered['DisplayName'] == product and
              registered['DisplayVersion'] == manifest['version'] and Path(registered['InstallLocation']).resolve() == installed.resolve())
        verify_files()
        check('all-payload-hashes-match', True)
        shortcuts = sorted(path.name for path in group.glob('*.lnk'))
        check('start-menu-shortcuts', product + '.lnk' in shortcuts and 'Desinstalar ' + product + '.lnk' in shortcuts)
        report['shortcuts'] = shortcuts
        shortcut_path = group / (product + '.lnk')
        ps = "$link=(New-Object -ComObject WScript.Shell).CreateShortcut($env:ALFRED_QA_SHORTCUT); @{target=$link.TargetPath;arguments=$link.Arguments;working_directory=$link.WorkingDirectory}|ConvertTo-Json -Compress"
        link_info = json.loads(subprocess.check_output(['powershell.exe', '-NoProfile', '-NonInteractive', '-Command', ps],
            env={**os.environ, 'ALFRED_QA_SHORTCUT': str(shortcut_path)}, text=True, encoding='utf-8'))
        report['application_shortcut'] = link_info
        check('shortcut-resolves-installed-executable',
            str(installed / 'alfred-server.exe') in link_info['arguments'] if server else
            Path(link_info['target']).resolve() == (installed / 'Alfred.Desktop.exe').resolve())
        report['payload_file_count'] = len(manifest['files'])
        env = {key: value for key, value in os.environ.items() if not key.startswith('ALFRED_')}
        system_root = os.environ['SystemRoot']
        env['PATH'] = str(installed) + os.pathsep + str(Path(system_root) / 'System32') + os.pathsep + system_root
        if server:
            env['ALFRED_SERVER_DATA_DIR'] = str(data)
            executable = installed / 'alfred-server.exe'
            bootstrap = subprocess.run([str(executable), 'keys', 'bootstrap'], env=env, capture_output=True, text=True,
                                       timeout=30, check=True, creationflags=subprocess.CREATE_NO_WINDOW)
            key = json.loads(bootstrap.stdout)['key']
            with socket.socket() as listener:
                listener.bind(('127.0.0.1', 0))
                port = listener.getsockname()[1]
            base = f'http://127.0.0.1:{port}'
            model = Path(env['APPDATA']) / 'Alfred/models/Qwen3.5-9B-Q5_K_M.gguf'
            assert model.is_file(), 'The existing Qwen GGUF is required for this opt-in CUDA QA'

            def request(route, body=None):
                req = urllib.request.Request(base + route, data=None if body is None else json.dumps(body).encode(),
                                             headers={'Authorization': 'Bearer ' + key, 'Content-Type': 'application/json'})
                with urllib.request.urlopen(req, timeout=120) as response:
                    return json.load(response)

            with (root / 'server.log').open('w', encoding='utf-8') as log:
                child = subprocess.Popen([str(executable), 'serve', '--offline', '--port', str(port), '--model',
                                          'local/installer-smoke=' + str(model)], env=env, stdout=log, stderr=log,
                                         creationflags=subprocess.CREATE_NO_WINDOW)
                for attempt in range(300):
                    try:
                        request('/health')
                        break
                    except OSError:
                        if child.poll() is not None:
                            raise RuntimeError('Installed Server exited during startup')
                        time.sleep(0.1)
                else:
                    raise TimeoutError('Installed Server did not become healthy')
                check('installed-server-health-minimal-path', True)
                result = request('/v1/chat/completions', {'model': 'local/installer-smoke',
                    'messages': [{'role': 'user', 'content': 'Reply with the single word ready.'}],
                    'max_completion_tokens': 32, 'temperature': 0, 'seed': 0})
                check('installed-server-real-gguf-inference', result['usage']['completion_tokens'] > 0 and
                      result['usage']['total_tokens'] == result['usage']['completion_tokens'] + result['usage']['prompt_tokens'])
                report['inference_usage'] = result['usage']
                request('/api/v1/system/stop', {})
                child.wait(timeout=30)
                check('installed-server-orderly-shutdown', child.returncode == 0)
                child = None
        elif args.hold_desktop:
            env['ALFRED_DESKTOP_DATA_DIR'] = str(data)
            child = subprocess.Popen([str(installed / 'Alfred.Desktop.exe')], env=env, creationflags=subprocess.CREATE_NO_WINDOW)
            report['visual_qa_pending'] = True
            save()
            print(json.dumps({'visual_qa_pending': True, 'installed': str(installed)}), flush=True)
            child.wait(timeout=240)
            check('installed-desktop-orderly-close', child.returncode == 0)
            report['visual_qa_pending'] = False
            child = None
        marker = installed / 'preserve-unowned-file.txt'
        marker.write_text('unowned file', encoding='utf-8')
        marker_created = True
        execute(setup, [*flags, f'/LOG={root / "upgrade.log"}'], 'upgrade-exit-zero')
        verify_files()
        check('upgrade-retains-user-data', marker.read_text() == 'unowned file' and sentinel.read_text() == 'preserve application data')
        report['status'] = 'PASS'
    except BaseException as error:
        report['status'] = 'FAIL'
        report['error'] = str(error)
        raise
    finally:
        try:
            if child is not None and child.poll() is None:
                child.terminate()
                child.wait(timeout=30)
            uninstaller = installed / 'unins000.exe'
            # Resolve and check the absolute target before invoking recursive removal.
            assert installed.resolve().is_relative_to((repo / 'out').resolve())
            if uninstaller.is_file():
                execute(uninstaller, ['/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', f'/LOG={root / "uninstall.log"}'], 'uninstall-exit-zero')
                check('uninstall-removes-only-app-registration', registration() is None)
                check('uninstall-preserves-user-data', sentinel.read_text() == 'preserve application data')
                if marker_created:
                    check('uninstall-preserves-unowned-file', marker.is_file() and marker.read_text() == 'unowned file')
                check('uninstall-removes-app-executable', not (installed / ('alfred-server.exe' if server else 'Alfred.Desktop.exe')).exists())
                check('uninstall-removes-created-shortcuts', not group.exists())
        except BaseException as error:
            report['status'] = 'FAIL'
            report['cleanup_error'] = str(error)
            raise
        finally:
            save()
    print(json.dumps({'product': product, 'status': report['status'], 'checks': len(report['checks'])}))


if __name__ == '__main__':
    main()
