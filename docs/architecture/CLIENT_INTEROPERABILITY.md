# Optional client interoperability — 1.0.16

## Runtime117 continuation

The117 block independently passes nine offline OpenCode generator cases and
installed V1 static transport with five generated variants, plus two-turn Hermes
AIAgent static transport with equal history carriers. These are new transport
checks without native inference. The following116 native results remain
historical. The macOS2.5.1 variant incident remains unresolved by the Windows V1
finding; a precise candidate refresh procedure is in CLIENT_SETUP_OPENCODE.md.
Full client CLI/gateway, tools, compaction, cancellation and model switching
retain their pending scope until separately exercised on117.

Audit date: 2026-12-16. These integrations are optional and do not become mandatory
dependencies of the Server test suite. No customary client profile was modified.

| Surface | Observed distribution | Result / scope |
|---|---|---|
| OpenCode installed CLI | 1.19.6, Windows npm native executable | V1 configuration required; five native controls verified on loopback static transport |
| Dynamic provider plugin | `opencode-dynamic-custom-providers-v2@1.0.0` metadata | Requires OpenCode >=2.0.21 <3; installation in the current profile was not established |
| OpenCode V1 extended effort | `xhigh` selected in a controlled profile | SDK omitted the field; failed evidence retained; generator disables unverified extended V1 variants |
| Hermes installed distribution | 1.0.4, commit `3158e0779add50282a6fa69e16e4eb2a26a9a623` | Installed AIAgent completed two static and two real GPT-OSS low turns, zero tools; not full CLI/gateway |
| Hermes history | Local custom endpoint policy | Repeats the same assistant reasoning in both `reasoning_content` and `reasoning` |
| Alfred history adapter | Compiled `ae546ce`; CTest and real HTTP/SSE CPU/CUDA | Explicit assistant-only alias normalized once; conflicts/types/oversize rejected; output remains `reasoning_content` |
| OpenCode installed CLI real inference | GPT-OSS low, isolated Server and generated runtime catalog | PASS completed visible answer; tools denied; not an all-model or multi-turn certification |
| Client tools, compaction, cancellation, recovery, switch | Additional integration block | PENDING; existing earlier evidence is preserved, not silently rerun or promoted |

The audited Windows OpenCode global configuration contained a schema reference
only; no configured dynamic provider/plugin was established. Parent project
configuration and relevant environment overrides were checked. This does not
explain a historical incident on a different machine or profile by itself.

## Version and transport distinctions

OpenCode V1 uses singular `provider`, a variant object, and SDK options. V2 uses
plural `providers`, variants as an array, and `body`. The exact 1.19.6 compatibility
reader discards unsupported V2 provider configuration rather than translating it.
See [the pinned V1 reader](https://github.com/anomalyco/opencode/blob/v1.19.6/packages/opencode/src/config/v2-compat.ts),
[the pinned SDK transforms](https://github.com/anomalyco/opencode/blob/v1.19.6/packages/opencode/src/provider/transform.ts),
[current V2 model documentation](https://opencode.ai/docs/models), and
[the V2 plugin documentation](https://github.com/b3nw/opencode-dynamic-custom-providers/blob/main/packages/v2/README.md).

The controlled installed V1 CLI sent raw `reasoning_effort` values low/medium/high
and boolean `enable_thinking`. A literal `extraBody` option remained nested on the
wire; it is not a substitute for native fields. An explicit synthetic title
isolated the main request from the client's independent low-effort title request.
An effort chosen for one request must not be inferred from an auxiliary request.
The generated toggle-only overlay also passed a two-request automatic-title probe
without injecting unsupported effort. Completed assistant text events, not echoed
prompt substrings, determine the visible-answer verdict. Empty or disabled variant
selections fail rather than reporting an unexercised PASS.
Extended V2 levels remain dependent on model capability and actual V2 transport;
this audit does not certify a newly installed V2 client.

The private Hermes log was scanned read-only. Forty parameter error mentions were
`messages.reasoning`, five were `reasoning_effort`; these counts are overlapping
technical observations, not counts of independent user failures. No log lines,
conversation text, credential values, or auth headers are published. Installed
Hermes sanitization code mirrors the canonical carrier for local custom endpoints;
its unknown-field recovery does not recognize Alfred's `Unsupported parameter`
wording. The two-turn production component probe reproduced equal carriers.
The global medium effort setting is a possible source of incompatible effort
requests on models without native effort support; model-specific inference remains
necessary before attributing those five errors.

## Reproducible evidence

- `tests/test_opencode_models.py`: offline synchronization, capability changes,
  deletion, idempotence, independent providers, credential exclusion.
- `tests/opencode_transport_contract.py`: optional installed CLI, isolated XDG
  profile, synthetic project, denied tools, loopback fixture. `--generated
  --canonical --variants low medium high on off` exercises production generation.
- `tests/hermes_transport_contract.py`: optional installed AIAgent component,
  isolated Hermes home, no enabled toolsets, Python network connections restricted
  to the loopback fixture, with a scoped standard-library socketpair exception for
  the Windows event loop. Default mode has no native inference; explicit `--server`
  and `--gguf` opt in to a real temporary Server and an inference-only model key.
  Child output is not published. Both real-client proxies terminate at SSE DONE.
- Work artifacts: `out/hybrid116-opencode-generated-wire.json`,
  `out/hybrid116-opencode-v1-canonical-titled-wire.json` (extended-level failure),
  `out/hybrid116-hermes-component-wire.json`, `out/interop116-hermes-real-r4.json`,
  `out/interop116-opencode-real.json`, and sanitized audit metadata.

Parser tests and real HTTP/SSE history regressions passed on the compiled identity.
The two real Hermes turns returned HTTP200, equal reasoning carriers and exact
visible answers. Initial transport/self-pipe diagnostics and a six-character
visible-answer rejection remain preserved. The fixture was clarified to forbid
punctuation/extra words, keeping exact READY as the criterion. The failed visible
answer was not relabeled PASS. A separate fixture error selected disabled low on a
toggle-only model and exercised zero variants; it is explicitly INVALID_FIXTURE,
and the probe now rejects this condition. Real-client tests must use temporary
Server state, a model-scoped minimum key, controlled synthetic fixtures, and
explicitly bounded tool execution. Do not change production profiles or silently
drop unknown request fields. Never export full prompts/reasoning/auth or tokens.

See [OpenCode setup](../CLIENT_SETUP_OPENCODE.md) and
[Hermes setup](../CLIENT_SETUP_HERMES.md).

## Seven-family capability and evidence boundaries

The vocabulary/tool declarations below retain the earlier native-capability
[snapshot](evidence/capability-matrix-108-1213.json); they are not seven newly
certified installed-client integrations. Read current runtime controls, defaults
and model preferences from Alfred before selecting a variant. Persistent model
defaults and explicit request overrides are separate; coupled controls can conflict.

| Family | Native reasoning vocabulary in retained snapshot | Tools declared | New 1.0.16 scope |
|---|---|---|---|
| Gemma4 | Thinking toggle, no effort enum | Yes | Earlier API evidence retained; installed clients pending |
| GPT-OSS | low,medium,high | Yes | Real OpenCode CLI and Hermes component low; long64K/96K; client tools pending |
| Inkling2 | none,minimal,low,medium,high,max,xhigh | Yes | Uniform96K/95% and offload probes; installed clients pending |
| Llama3.2 | No verified reasoning control | Yes | CPU/CUDA HTTP/SSE tool history and semantic calibration; installed clients pending |
| Mistral | No verified reasoning control | No | Earlier stream/schema evidence retained; unsupported tools must be rejected |
| Qwen3.5 | Thinking toggle, no effort enum | Yes | Long64K/96K/128K probes; installed clients pending |
| Qwen4 | low,high,xhigh and coupled off | Yes | Long96K/128K90/95%; installed V1 cannot transmit xhigh; prior V2 evidence retained |

The historical Llama tool fixture failed despite a declared tool capability; that
failure remains in its source snapshot. New Llama tests pass their own bounded
fixtures, not every tool schema or task. Never infer reasoning support from a
client's generic menu or capability declaration alone. In V1, unavailable extended
efforts are disabled rather than mapped silently to another value. Desktop's
native reasoning-default editor remains pending; no fake thinking option is added.

Curated delivery evidence: [client metadata](evidence/release116-client-interoperability.json),
[scoped validation](evidence/release116-validation.json), and
[exact payload identity](evidence/release116-delivery.json).
