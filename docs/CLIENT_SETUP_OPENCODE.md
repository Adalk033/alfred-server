# OpenCode with Alfred

## Refresh on macOS without changing the customary profile automatically

Record `opencode --version`, the active configuration path and plugin version
first. The prior macOS2.5.1 incident remains independent of Windows1.19.6;
finding the Windows V1 mismatch does not resolve the macOS issue.

With the reviewed Alfred generator available, obtain a fresh public catalog
from the intended Server using an environment-held model-scoped key. Do not
put a key in command arguments or save response headers:

```sh
python3 - <<'PY' > public-models.json
import json, os, urllib.request
base = os.environ['ALFRED_BASE_URL'].rstrip('/')
request = urllib.request.Request(base + '/v1/models',
    headers={'Authorization': 'Bearer ' + os.environ['ALFRED_API_KEY']})
with urllib.request.urlopen(request, timeout=30) as response:
    print(json.dumps(json.load(response)))
PY
python3 scripts/opencode_models.py alfred --format v2 < public-models.json > alfred-overlay-candidate.json
```

Use v1 instead for a V1 client. If merging an existing reviewed JSONC candidate,
add `--base-config candidate-base.jsonc --prune`; the generator refuses literal
credentials. Check the public model IDs and native effort list against the fresh
catalog before applying anything. Preserve a backup of the actual active file.
The commands above only create candidate files. Reconcile the selected provider
in the active config deliberately, close and restart that OpenCode session so
the plugin is reloaded, then verify the available variants and inspect the
parameter received by the temporary Server. A menu selection alone is not proof
that reasoning_effort was sent. Do not delete global caches or reinstall the
client as an unverified workaround. Dynamic plugin discovery and a static
capability overlay must be refreshed together; plugin behavior on macOS2.5.1
remains pending an actual client trace from that host.

Server117 regression repeats the nine offline generator cases and the installed
Windows V1 static transport with generated low/medium/high/on/off variants.
These checks do not certify macOS/V2, GUI menus or every model after the upgrade.

Check `opencode --version` first. The installed Windows 1.19.6 client uses V1;
`opencode-dynamic-custom-providers-v2@1.0.0` requires OpenCode >=2.0.21 <3.
Do not copy V2 `providers` configuration into a V1 profile.

Fetch `/v1/models` using a model-scoped key and save the public catalog without
auth headers. Generate a candidate, review it, and use an isolated profile first:

```powershell
python scripts/opencode_models.py --help
Get-Content -Raw .\public-models.json | python scripts/opencode_models.py alfred --format v1 > .\alfred-overlay.json
Get-Content -Raw .\public-models.json | python scripts/opencode_models.py alfred --format v1 --base-config .\candidate-base.jsonc --prune > .\candidate.json
```

Use `--format v1` for 1.19.6; the default remains V2 for existing consumers.
`--base-config` accepts JSONC and produces a merged candidate on standard output.
`--prune` removes catalog-absent models only from the selected provider. Independent
providers, provider settings, and custom variant IDs are preserved. Generated
capability variants are recomputed, including loss of capabilities. These commands
do not write the customary configuration. Retain the original file for rollback.
V1 needs this synchronization command again when its catalog changes; no polling
service or automatic customary-profile writer is installed. V2 discovery and its
capability overlay remain separate contracts; do not assume the plugin copies all
Alfred extensions into native variants.
Literal keys, opaque headers, or credential-bearing URLs in a base file are
rejected; use `{env:ALFRED_API_KEY}` references or a standalone overlay.

V1 native controls verified on the installed CLI are low, medium, high, on and off,
only when the current catalog supports them. Extended levels, including `xhigh`,
are disabled in the V1 overlay: a selected `xhigh` was omitted by the installed
SDK. Do not report its selection in a menu as evidence of Server receipt.
`--variant` is a real CLI flag; slash-menu rendering was not visually verified.
V2 retains the native levels advertised by Alfred; its current installed transport
has not been newly validated here. Model reasoning must be native, not fabricated.

For a credential-free local probe, use `tests/opencode_transport_contract.py
--help`. Its installed-client mode uses temporary XDG folders, a loopback static
fixture, no model inference, and no allowed tools. A real Server/client test is a
separate criterion. See [the interoperability matrix](architecture/CLIENT_INTEROPERABILITY.md).

The installed 1.19.6 CLI also passed real GPT-OSS low inference with generated
runtime discovery and a minimum model-scoped key. The probe checks the completed
visible JSON text event, excludes error events and rejects zero eligible variants.
This does not certify tools, compaction, cancellation or every model on the CLI.
