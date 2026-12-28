# Alfred Server 1.0.20 candidate

Execution-aware calibration stores a complete static allocation contract across
five cold samples and held-out validation. Compatible measured placements are
replayed through a private no_alloc graph and current RAM/VRAM admission gates.
Unusable measured executions retain configured numeric fallbacks; only explicitly
automatic fields may change. Actual allocations are verified separately from
estimates. Compiled source fc3b276 passes CPU/CUDA CTest17/17, packaged JSON and
restart, real Qwen512MiB/1GiB pressure with unchanged measured-placement persistence,
and Muse text/reasoning/tool/Schema checks. Five reload/JSON cycles at32768 and
bounded real OpenCode/Hermes client checks pass, with earlier failures retained.
The V1 OpenCode exporter now exposes observed temperature support so explicit
agent settings reach the API. Its helper is separate from the compiled source.
These isolated installers validate loopback HTTP; native HTTPS was not configured.
All18 phases remain partial. Identities, measurements, limits and next work are
in the [current continuation](docs/CONTINUATION_1227_EXECUTION_REGISTRY_VALIDATION.md).
Candidate19 measurements below retain their original executable identities.

## 1.0.19 candidate evidence

Selection API1 adds seven explicit optimization objectives over compatible,
quality-gated calibrations. Joint administrative search considers coupled
microbatch/thread/KV candidates, checks private no_alloc plans before measurement,
and omits infeasible or equivalent work. Ordinary conversations never calibrate.
Individual Manual preferences remain constraints. Conservative selection uses
F16 for automatic KV fields; explicit KV choices remain unchanged.

Balanced selection anchors its5% latency interval to the fastest compatible
candidate, avoiding order-dependent chains of progressively slower records.
CPU/CUDA CTest17/17, final payload checks and GPU integration results are tracked
in the [current continuation](docs/CONTINUATION_1222_JOINT_AUTOMATIC_OPTIMIZATION.md).
All18 phases remain partial; a selected measured candidate is not a global optimum.

New candidate19 directed retrieval probes reach124518 input tokens in a131072
window on both Qwen4 and the existing Muse GGUF. Each occupancy has one held-out
response, with exact structured values, normal termination and no cached prefix.
These are bounded quality observations, not Registry promotion or certification
of every workload in that window. Placement/configuration cohorts remain separate;
see [Qwen](docs/architecture/evidence/qwen-context119-1222.json) and
[Muse](docs/architecture/evidence/muse-context131119-1222.json).

Alfred Server is a standalone C++20 inference server for GGUF models. It exposes the Chat Completions API under `/v1` and an administration API under `/api/v1`, with persistent Bearer authentication. It runs independently of Desktop, the CLI, PDFium, and client conversation history.

[Connect a Mac and Unsloth Studio over HTTPS](docs/private-network/README.md) · [Troubleshoot connections](docs/private-network/README.md#diagnóstico-rápido)

Extended stability runs of 8 and 24 hours are `DEFERRED_BY_USER` until final consolidation. Existing harnesses remain available; short stability and CPU/CUDA regressions continue. This deferral does not validate prolonged stability or block test installers. See the [resource continuation](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md).

## What's new in 1.0.18 candidate

Windows CUDA builds detect OpenMP using the NVCC host-compiler flag and reject
requested support that is not effective. Installers now bundle the matching x64
OpenMP redistributable alongside CRT. CPU/CUDA CTest pass17/17; packaged inference,
restart and Registry rollback pass in isolated profiles. No automatic installation.
The installer build helper renews stale OpenMP probes and explicitly enables
OpenMP/tests while disabling diagnostic tracing; real CPU/CUDA configure contracts
pass from contradictory synthetic caches. The user workflow stays `./installer.ps1`.

A same-source, same-runtime, same-library Qwen4 control measures17.49 tokens/s
with OpenMP and12.34 without it. The candidate measures17.62 versus17.60 for
the preserved1.0.16 baseline. New short held-out and JSON Schema checks pass;
this does not certify every model or long-context workload. See the
[controlled evidence, identities and pending work](docs/CONTINUATION_1221_OPENMP_PHASES_AND_MUSE.md).

Diagnostic-only NVTX scopes separate model load, prefill and decode. Normal
builds leave tracing disabled. Muse's bounded progression passes allocated
windows through131072, with independent retrieval quality through65536 input
tokens; this does not certify the full window or promote Registry. Resource
tuning retains Auto placement changes. The iteration and all18 phases remain
partial; see the linked continuation for identities and limits.

## What's new in 1.0.17

The official llama.cpp v1.2.0 is pinned to
`7b923e60af99239b876f33c192b736623ab573cf`, with an isolated preserved 1.0.16
baseline. Template provenance uses the updated native API. Source overrides must
match the exact pin. No speculative feature is enabled by the dependency update.

An authenticated, revision-checked configuration preview estimates unsaved drafts
without allocating weights or persisting preferences, catalog state or plans.
Desktop 1.0.12 negotiates this capability, keeps saved/draft estimates distinct,
and rejects stale responses. An idle unloaded engine is required.
See [preview semantics and manual visual QA](docs/architecture/DRAFT_PREVIEW.md)
and the [runtime continuation](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md)
for measured scope, exact identities, preserved failures and remaining criteria.
Visual QA remains blocked. Automatic placement/Low Memory/adaptive checkpoints
and unmeasured performance improvements are not claimed complete.

Persisted capability snapshots are bound to the current executable, model and
template identity and payload digest. Private history is bounded; stale snapshots
are never advertised as current native capabilities.

**Historical1.0.17 regression:** Qwen4 hybrid decode was about27% slower in the
recorded comparison. The candidate18 control above isolates missing OpenMP;
keep the preserved1.0.16 baseline available. See the
[measured benchmark and limits](docs/architecture/RUNTIME_BENCHMARK_117.md).

## What's new in 1.0.16

Granular model configuration separates load profiles from individual preferences.
Configuration API 2 publishes actual supported modes, bounds and provenance for
fifteen resource fields without loading weights. New Desktop edits use revision
checks and preserve independent context, batch and other overrides when changing
profiles. Null resets only the named preference; legacy clients retain their
existing profile-reset behavior.

`op_offload` is an explicit per-context native control with its existing true
default, distinct from the process-global offload threshold. It participates in
planning identity and remains an applied input rather than observed kernel placement.
Calibration adds semantic tool arguments and a synthetic tool-result continuation,
with five cold measurements and held-out validation and no tool execution.
API 3/schema 6, Plan Cache v2, reservations and checkpoint limits are preserved.

Assistant history accepts `reasoning` as an explicit alias of `reasoning_content`.
Equal carriers normalize once; conflicting values, invalid roles/types and unknown
fields remain errors. Responses keep the canonical `reasoning_content` field.

See the [hybrid configuration contract](docs/architecture/HYBRID_CONFIGURATION.md)
and [continuation report](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md).
The report distinguishes implemented, validated, experimental and pending criteria;
all 18 phases remain partial. Installer verification is recorded there when complete.

The test installers have verified manifests (Server43 files, Desktop595) and the
Server payload passes real inference and restart with only its own directory and
Windows on PATH. They were not installed. Exact artifacts, hashes and compiled
source identities are in the [delivery record](docs/architecture/evidence/release116-delivery.json).
Visual QA remains blocked by the window-capture helper; see the report for all
remaining criteria.

Optional client setup: [OpenCode](docs/CLIENT_SETUP_OPENCODE.md),
[Hermes](docs/CLIENT_SETUP_HERMES.md), and the
[versioned interoperability matrix](docs/architecture/CLIENT_INTEROPERABILITY.md).
The OpenCode overlay generator now supports explicit V1/V2 formats and idempotent
catalog synchronization without writing the customary configuration. Installed V1
extended effort omission and Hermes reasoning-history carriers are documented with
isolated transport evidence. The installed OpenCode CLI and Hermes AIAgent
component also pass their scoped GPT-OSS low inference probes; full client flows
and all-model certification remain pending.

## Changes introduced in 1.0.15

Administrative calibration evaluates private resource candidates under an exclusive
reservation without changing production preferences. Revision checks protect
activation and settings edits; cancellation, disconnect, deadlines and startup
recovery preserve prior records. API 3 and measurement schema 6 add opt-in measured
thread selection and bind evidence to the native process environment. Existing
manual values remain fallbacks. Flash Attention active stays unknown when the
native API cannot observe it; automatic FA selection remains pending.

Real cold-context studies exercise Inkling at 98,304 tokens with 50/75% occupancy
and Qwen4 at 98,304/131,072 with 75% occupancy, including independent facts and corrections. Inkling reached 90% and a directed 95% held-out after a retained time limit; Qwen3.5 and GPT-OSS passed 32K/75% retrieval probes.
Experimental Q8 and microbatch comparisons retain quality gates and actual native
memory allocations. These studies are not automatically promoted or a validation
of every window. Checkpoints retain the opt-in default zero and 256 MiB maximum,
with new nullable capture/restore cost telemetry.

See the [consolidation report, QA, installer and pending criteria](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md)
and [administrative isolation contract](docs/architecture/CALIBRATION_ISOLATION.md).
Desktop 1.0.10 adds safe calibration state, cancellation and scope diagnostics; all 18 phases remain partial.

## Changes introduced in 1.0.14

Calibration Registry can jointly select batch, microbatch and compatible KV formats from measured, quality-gated candidates. `automatic_parameters` is explicit opt-in; existing numeric preferences remain fallbacks, later explicit changes take precedence, and Manual keeps configured values. The bounded administrative search tests at most four candidates; normal completions never launch a benchmark.

New public fixtures cover multi-turn history, distributed document retrieval, code dataflow and arithmetic. Records distinguish task, fixture version and 96/192/256/512-token budgets, require five cold-prefix measurements plus held-out validation, and preserve rejected quality results in test evidence. Selection compares a Pareto frontier within equivalent conditions and exposes measured provenance. Short fixtures do not validate an entire context window. Threads, Flash Attention, placement search, high occupancy and Desktop controls remain pending.

See the [delivery report, measurements and remaining work](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) and [selection contract and administrative commands](docs/architecture/JOINT_PROFILE_SELECTION.md). Plan Cache retains its current resource checks, reserves and reconsideration thresholds. Desktop remains at 1.0.9.

## Changes introduced in 1.0.13

Automatic-context loads can reuse a reconstructed placement candidate after unloading, switching models or restarting Server. Registered models persist versioned metadata and a checksum; each hit rebuilds the native no-allocation graph and checks current RAM/VRAM and reserves. Periodic reconsideration, resource growth, changed identity or failed allocation trigger invalidation or full fitting. This stores no conversations or checkpoints.

Calibration now distinguishes short chat, synthetic document retrieval, code-literal retrieval and structured output. Five cold-prefix measurements and a separate held-out fixture must pass exact quality checks before a record is eligible. Task selection uses relevant latency, TTFT or decode measurements and preserves explicit resource settings. Joint tuning of KV, batch and threads remains pending evidence; a short fixture does not validate a full context window.

See the [automatic resources report](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) for real-load/restart measurements, quality rejections, rollback and remaining work. Desktop remains at 1.0.9.

## Changes introduced in 1.0.12

Actual loads can reuse a bounded, process-local placement candidate for an explicit context in an automatic profile. Every hit rebuilds the no-allocation graph and checks current RAM/VRAM with the existing reserve before allocating; a rejected candidate returns to full fitting. `placement_cache` and `planning_metrics` expose this distinction. The cache is not persistent, does not cover automatic context selection, and does not certify long-context quality.

The optional native planner trace identifies large scheduler inputs and reads exact tensor sizes/shapes from GGUF metadata without recording tensor values or conversations. See the [resource optimization report](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) for evidence, commands and unfinished work. Experimental offload thresholds remain isolated to diagnostic processes.

## Changes introduced in 1.0.11

Assistant history accepts nullable `reasoning_content` with strict role, type and size checks. The native template preserves, converts or omits prior reasoning; it is never appended to visible content. Token budgeting and prefix matching use the effective rendered history. Synthetic multi-turn reasoning and tool continuations passed with Qwen4, Qwen3.5, Inkling, GPT-OSS and Gemma. A subsequent user-reported OpenCode session on macOS with Qwen4 xhigh passed reasoning history, tools, compaction and continuation; this is user-reported evidence, not an automated remote test.

Rejected inference requests now produce bounded, structured diagnostics without conversation content or authentication secrets. Administrative status adds the configured source revision, resource queries refresh VRAM after model lifecycle changes, and resource plans expose partial tensor placement so a GPU layer count cannot hide CPU experts.

The [engine optimization report](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) records the Inkling compute-memory discontinuity, controlled scheduler experiments, regression evidence, installers and remaining work. Automatic policies have not been promoted from planning estimates. Desktop remains at 1.0.9; MTP and DFlash2 remain deferred.

## Changes introduced in 1.0.10

An automatic load now saves one historical slot size per model in the existing local store. After restart, `alfred.context.source=persisted_allocation` identifies an earlier observation. The active slot and session history take priority. Matching checks include the registered revision, weights, runtime binary, hardware and resource policy. The loader still checks available memory. Auto skips fixed probes above the administrative ceiling, including the 32768-token probe when a server allows only 16384. Historical capacity is neither a quality measurement nor a reservation.

Clients that reserve space before rendering can use `recommended_output` and `input_with_recommended_output` inside `alfred.context`. The recommendation leaves at least half the window for input. It does not change the hard output limit, the server default or explicit request validation.

[OpenCode V2 and Studio validation](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) covers deriving a local model configuration, refreshing discovery and testing synthetic request serialization.

## Changes introduced in 1.0.9

The public catalog exposes `alfred.context`. The administrative list exposes the same fields under `context` for available models. Check `source` before sizing a request.

- `allocated` reports the live slot. Otherwise an explicit context takes precedence over a previous allocation for the current registration, a compatible calibration selected at registration, and the conservative Auto floor, in that order.
- `previous_allocation` expires on re-registration or restart. A matching persisted observation or calibration may survive restart. Neither guarantees that memory is still available or that a long prompt has passed quality checks.
- `max_output` is bounded by the advertised window and the administrative output limit (8192 by default). `input_with_default_output` and `input_with_max_output` include template overhead in the input budget. Refresh discovery after loading and check actual prompt size. Requests above the administrative cap still fail with `output_limit_exceeded`.

## Changes introduced in 1.0.8

- New server profiles use Auto. Existing explicit limits survive upgrades. To remove a fixed context and layer count for one model, send `{"load_profile":"auto"}` to `PATCH /api/v1/models/{admin_id}/settings` with model management permission. This takes effect on the next load. A conventional chat request needs no Alfred parameters.
- The model catalog includes a discovery window even before loading. Check `alfred.context.source` and `alfred.context.effective` to distinguish an advertised hint from a live allocation. Server administrators can set `resources.context_limit` in server.json. It defaults to 131072 tokens. Increasing it requires separate memory and quality checks.
- Inkling uses compact sliding-window storage. Planning reports include fit and measurement durations. Repeated idle planning queries can reuse one recent estimate. Loads still perform independent resource checks.
- On the test RTX 5070, Inkling at 97536 context with F16 and a 1528-token prompt decoded at 58.6 tokens/s with microbatch 32 versus 22.0 with 256. Median time to first token increased from 4.0 to 10.8 seconds. Measure both before changing this setting.
- For exact JSON extraction with GPT-OSS, use a supported strict schema. At 49136 input tokens the free-form prompt produced extra prose in all four trials. All four schema responses matched the expected values.
- Structured responses support a bounded subset of strict object and array schemas on compatible native templates. Streaming, tools, custom stops and arbitrary grammars are excluded in this mode. See [compatibility and verification](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md).

## Previous changes in 1.0.7

- Auto can refit GPU placement for a larger conventional context after an initial successful fit. Qwen4 and GPT-OSS allocated 32,768 tokens on the test RTX 5070. Actual capacity depends on available host and device memory. See the [measurements and limits](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md).
- Server migrates the credential database to schema 4 after verifying a backup. Token budgets cover the request, generation, minute, day and month. Rotation preserves quota charges and concurrency. Read the rollback procedure before downgrading.
- [API key administration](docs/architecture/API_KEYS.md) supports revision-checked edits, suspension, reactivation, recent audit events and offline recovery. Existing keys remain valid. Key writes require a full administrator with all scopes, unrestricted model access and no expiry. Use a second administrator to change your own key.
- To recover lost access, stop Server and run `alfred-server keys recover --data-dir <absolute-path>` from a private local terminal as the data owner. Check the directory before confirming. Store the new secret securely.

## Previous changes in 1.0.6

- Automatic GPU placement checks available memory against the driver reading and retries when the model and draft context exceed the available budget.
- The calibration registry retains separate measurements for different context sizes, up to 64 records per model. Auto favors median latency for short replies. Performance favors generation speed.
- The [inference validation report](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) covers seven model families, long-context retrieval, and experimental multi-token prediction (MTP).

## Models and context

- The pinned [llama.cpp 1.1.1 revision](https://github.com/ggml-org/llama.cpp/commit/1579b02545274244eb159d204218d8dfab37baf0) supports Qwen4. The catalog groups GGUF shards and checks their integrity.
- Server checks whether saved calibrations still apply and honors explicit context settings. Running a calibration requires the additional `calibration:manage` permission.
- Set `resources.prefix_checkpoint_mib` to reserve up to 256 MiB for restoring compatible prefixes. The default is 0. See [validation results and limitations](MASTER_PROGRESS.md).
- MTP is experimental. Set `resources.mtp_draft_tokens` from 0 to 4. The default is 0 (disabled). With MTP enabled, both the effective batch and microbatch must accommodate the draft depth plus two tokens. DFlash2 is available only in [experimental probes](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md).

New configurations enable automatic fitting. Server preserves valid manual settings. See [model profiles and controls](docs/architecture/MODEL_CONFIGURATIONS.md), [memory and context planning](docs/architecture/RESOURCE_PLANNER.md), and [JSON and SSE metrics](docs/architecture/INFERENCE_TELEMETRY.md).

## Private network access

[Private access](docs/private-network/README.md) supports native HTTPS with TLS 1.3, PEM certificates, and an IPv4 client allowlist. It is disabled by default. Plain HTTP is restricted to loopback.

To build with HTTPS, follow the [static OpenSSL instructions](THIRD_PARTY_NOTICES.md) and set `ALFRED_TLS_ROOT` in CMake. Caddy remains an alternative.

## Build on Windows

The reference setup uses Visual Studio 2026 with the v145 toolset, CMake, and CUDA 13.5 for the RTX 5070 (`120a`). Choose the command for your backend.

```powershell
./scripts/build-server.ps1 -Backend cuda -CudaArchitecture 120a -Tests
./scripts/build-server.ps1 -Backend cpu -Tests
```

Set `-VisualStudioRoot` to your installation directory. The reference `H:` drive is optional. A CUDA build requires the CUDA toolchain and fails explicitly if it is missing. Use `-Backend cpu` for a CPU build.

CMake pins dependencies by commit. The first build needs access to their repositories. The script selects only a matching llama.cpp checkout from the cache or `out/dependencies/llama_cpp*`; `-LlamaSource <path>` selects and validates one explicitly. Offline builds require the exact pinned checkout and cached/local sources for the other dependencies. Without `-OfflineDependencies`, stale disconnected flags and obsolete source overrides cannot prevent FetchContent updates. Downloaded llama.cpp sources use a directory per pin, preserving earlier checkouts. Release executables go to `<BuildDirectory>/Release`, ignoring old benchmark output redirects. The build is independent of sibling repositories. Running the CUDA build directly requires the CUDA DLLs on `PATH`. The installer bundles them alongside the executable.

If a cached engine lacks the Qwen4 template, point `-LlamaSource C:/path/to/llama.cpp` at a local checkout of commit `1579b02545274244eb159d204218d8dfab37baf0`. CMake caches the path in the build directory. When changing revisions, update that checkout or choose a new build directory. Check the server version with `./cmake-build-server-cuda/Release/alfred-server.exe version`.

## Windows x64 installer

Run `./installer.ps1` to build Release, run CTest, and generate `out/installers/<run>/Alfred-Server-v1.0.17-win-x64-cuda-sm120a-setup.exe`. Use `-OfflineDependencies` when all pinned sources are available. `-BuildDirectory <path>` and `-LlamaSource <path>` are forwarded to the build. To check configuration without compilation, use `./scripts/build-server.ps1 -Backend cuda -CudaArchitecture 120a -ConfigureOnly`. Install Inno Setup 6 or 7, or specify `-InnoCompiler <ISCC.exe>`. Use `-SkipBuild` to package an existing Release build.

The per-user installer adds a Windows Apps entry, shortcuts, and an uninstaller. It leaves services and automatic startup unconfigured and excludes GGUF files and credentials. See [installation and first steps](docs/INSTALLATION.md).

## API and operations

[Startup and credentials](docs/architecture/SERVER.md) · [API reference](docs/architecture/API.md) · [OpenAPI](docs/architecture/openapi.json) · [Models](docs/architecture/MODELS.md) · [Quotas](docs/architecture/USAGE.md) · [Providers](docs/architecture/PROVIDERS.md)

Server keeps keys out of process arguments. It never executes tools or falls back to a remote provider. OpenRouter support is deferred.

## License and history

The original Apache 2.0 license is preserved in LICENSE.txt. Dependencies retain their licenses in their source trees. See [third-party notices](THIRD_PARTY_NOTICES.md). Relevant history was extracted from commit `df8137a3ac9d85e9c1ed4e543896b829eef14c82` without rewriting the original repository or publishing to remotes.
