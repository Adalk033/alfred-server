# Optional client interoperability — 1.0.16 work in progress

Audit date: 2026-12-16. These integrations are optional and do not become mandatory
dependencies of the Server test suite. No customary client profile was modified.

| Surface | Observed distribution | Result / scope |
|---|---|---|
| OpenCode installed CLI | 1.19.6, Windows npm native executable | V1 configuration required; five native controls verified on loopback static transport |
| Dynamic provider plugin | `opencode-dynamic-custom-providers-v2@1.0.0` metadata | Requires OpenCode >=2.0.21 <3; installation in the current profile was not established |
| OpenCode V1 extended effort | `xhigh` selected in a controlled profile | SDK omitted the field; failed evidence retained; generator disables unverified extended V1 variants |
| Hermes installed distribution | 1.0.4, commit `3158e0779add50282a6fa69e16e4eb2a26a9a623` | Installed AIAgent component completed two synthetic turns, zero tools; not full CLI or model inference |
| Hermes history | Local custom endpoint policy | Repeats the same assistant reasoning in both `reasoning_content` and `reasoning` |
| Alfred history adapter | Source change, not yet release validated | Accept explicit assistant-only alias once, reject conflicting values/types/oversize; canonical output remains `reasoning_content` |
| Real models, compaction, cancellation, switch | New client integration block | PENDING; existing earlier evidence is preserved, not silently rerun or promoted |

The current Windows OpenCode global configuration contained a schema reference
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
  to the loopback fixture. No native inference. Child output is not published.
- Work artifacts: `out/hybrid116-opencode-generated-wire.json`,
  `out/hybrid116-opencode-v1-canonical-titled-wire.json` (extended-level failure),
  `out/hybrid116-hermes-component-wire.json`, and sanitized audit metadata.

Before promoting an adapter, run parser unit tests and real HTTP/SSE history
regressions on the newly compiled identity. Real-client tests must use temporary
Server state, a model-scoped minimum key, controlled synthetic fixtures, and
explicitly bounded tool execution. Do not change production profiles or silently
drop unknown request fields. Never export full prompts/reasoning/auth or tokens.

See [OpenCode setup](../CLIENT_SETUP_OPENCODE.md) and
[Hermes setup](../CLIENT_SETUP_HERMES.md).
