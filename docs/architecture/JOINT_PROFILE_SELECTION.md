# Joint profile selection

## Server119: bounded joint search and explicit objectives

Selection API1 advertises `optimization_objectives` in status/configuration and
accepts `optimization_objective` in a revision-checked settings PATCH or private
preview. Values: balanced, max_context, low_latency, generation_throughput,
prompt_throughput, low_memory, conservative_quality. Null inherits balanced.
Objective changes reuse compatible measurements rather than changing execution
identity. A new binary still invalidates previous binaries' records.

The native selector works over the same-task/budget/fixture quality-gated Pareto
frontier. Balanced memory tie-breaking uses one interval anchored to the fastest
compatible latency, independent of record ordering. Low Memory orders device
bytes, then host bytes and latency; it does not sum RAM and VRAM into a capacity.
Conservative quality admits only F16 for opted-in KV fields; explicit quantized
KV stays a constraint. Every selectable record requires held-out and the current
fixture, including historical measurement schemas. Manual still bypasses application.

The administrative client proposes at most eight coupled candidates. Inkling's
architecture prioritizes256 as a hypothesis; other architectures prioritize128.
These are candidate priorities, never fixed global defaults or imported historical
measurements. Private no_alloc preview checks current model-specific weights,
compute and context buffers, RAM/VRAM reserves and placement. Equivalent effective
plans/footprints are skipped. A quality failure of the reference stops the search;
activation requires matching five-sample/held-out metadata and a revision check.
Omitting the CLI objective inherits the stored model objective; an explicit
objective becomes a saved preference only when activation is requested.
No preview writes preferences or a Plan Cache entry.

The six measured opt-ins below remain the supported dimensions. Context and GPU
fit retain their native policies; FA and operation offload are preserved constraints,
not newly measured dimensions. The selected input parameters and observed allocation
must be inspected separately when available memory or placement differs.
See [current evidence and pending scope](../CONTINUATION_1222_JOINT_AUTOMATIC_OPTIMIZATION.md).


## Historical Server117 and earlier contracts

Server117 shares candidate configuration and Registry application between normal
activation and unsaved draft preview. Manual precedence and six measured opt-ins
are unchanged. This adds safe evaluation before saving; it does not complete
FA/placement selection, measured Low Memory or all task objectives. New runtime
identity invalidates automatic use of116 evidence. See [draft preview](DRAFT_PREVIEW.md).


Server 1.0.15 extends the 1.0.14 opt-in measured selection of `n_batch`, `n_ubatch`,
`cache_type_k` and `cache_type_v` with `n_threads` and `n_threads_batch`. Existing
numeric/string preferences retain their behavior. Flash Attention and weight
placement remain constraints or existing runtime policies. See
[API 3 isolation and compatibility](CALIBRATION_ISOLATION.md).

## Preferences and precedence

PATCH `/api/v1/models/{admin_id}/settings`:

```json
{"automatic_parameters":["n_batch","n_ubatch"],"calibration_workload":"short_chat","calibration_budget":96}
```

The list is explicit opt-in, not an interpretation of missing preferences. Stored
numbers remain the fallback. A later explicit resource PATCH removes that field
from the automatic list. Combining a non-null explicit value and automatic opt-in
for the same field in one PATCH is rejected. `null` for one of these six resource
fields removes its stored preference and inherits the server default. Manual
retains all configured values. Request sampling cannot change load resources.

Context selection retains the existing policies: explicit context is never
reduced; Auto may keep a larger freshly feasible window than a shorter measured
candidate. A short calibration does not validate the allocated window. Performance
still uses its existing full-GPU placement policy; this release does not make
large models fit by silently changing that policy.

## Measurement and selection

POST `calibration/run` accepts `workload` and `max_completion_tokens`, one of
96/192/256/512. The selected budget is separately configured by
`calibration_budget` (default 96). Raising a measurement's budget never silently
promotes it over a record measured at 96. Original fixtures at 96 retain their
v2 identities; other methods are versioned with task and budget.

Schema 6 stores the six configured resource inputs, native allocation, timing,
occupancy and quality metadata. There is one warmup, five measured cold-prefix
requests, then a separate held-out validation. Exact answer, normal termination,
native allocation and timings must all pass. Code analysis checks a numeric
two-function pipeline; reasoning checks arithmetic; long chat uses twelve prior
exchanges and a final correction; long document retrieval checks three facts at
distributed positions and moves them for held-out validation. These are public
synthetic fixtures, not a universal benchmark or a high-occupancy claim.

Candidates require matching model, binary, hardware, runtime, environment,
sampling defaults, fixed resources, task, fixture, budget and explicit context
when present. Only explicitly automatic fields may differ. A Pareto frontier
compares context, latency, TTFT, prefill, decode, host bytes and device bytes;
RAM and VRAM are separate axes. No dominance across tasks, budgets, fixtures or
environment identities. Auto prefers latency, with smaller device allocation
within a 5% latency interval; document/history workloads prefer TTFT;
Performance prefers decode; Long Context first prefers larger context. This
is not a universal optimum. Records remain bounded to 64 with existing
stale/dominated/dense-context retention. Older records are not rewritten as
new measurements. Automatic Q4 KV additionally requires measured occupancy of
at least 50% in every sample. The bounded search initially explores F16/Q8 only.

The legacy `source` field retains preference/default provenance; `selection_source` identifies the applied measured decision.

`configuration` explains `automatic_requested`, `selection_source`, recommendation,
fallback and actual/planned values. `calibration_evidence` identifies the record,
workload, fixture, automatic fields and chosen resources. With no compatible
record the configured fallback is retained; no benchmark runs in a completion.

## Bounded administrative search

`scripts/calibrate_resources.py` uses the existing authenticated administration
API 3. Run it on an idle test server. It sends private candidates sequentially
under a server-side exclusive reservation without changing model preferences.
Conflicting operations are rejected. Crash recovery never restores a stale
preference snapshot. Older servers are refused before any mutation.

```powershell
# Set ALFRED_ADMIN_KEY securely in the environment; never pass it as an argument.
python scripts/calibrate_resources.py http://127.0.0.1:8080 mdl_0123456789abcdef out/new-search.json --fields n_batch n_ubatch cache_type_k cache_type_v --workload short_chat --budget 96 --candidates 4 --seconds 600 --activate
```

At most four representative candidates are used (reference, 256/64, 512/128,
512/64 with Q8 for opted-in KV fields). Fixed fields are preserved; duplicates and
inconsistent batch pairs are omitted. If thread fields are requested, the small
set instead compares native, 4/4, 8/8 and 12/8, bounded by logical processors.
Each calibration has a deadline of at most three minutes; the search has its own
time limit, stops starting work with less than 30 seconds left, and requests
cancellation on timeout. Network latency is additional overhead.
Without `--activate`, preferences are untouched. Explicit activation uses a
revision precondition and never proceeds after a stopped search or without a
verified candidate. Records from incompatible binaries remain stored as stale.
The output records rejected candidates as well as accepted ones, with no prompts,
answers, reasoning or credentials.

## Plan Cache

The selected load values and the calibration fingerprint enter the existing
placement identity. The namespace stays `placement-candidates-v2`, with eight
entries, 900 seconds, resource-growth reconsideration (256 MiB GPU / 1 GiB RAM),
native no-allocation revalidation, current reserves and invalidation after failed
allocation. No threshold or SQLite schema change; no conversation or KV state
is serialized by the registry/cache.

## Remaining work

Tool-task calibration, progressive occupancy integrated into the Registry,
semantic code tests, broader independent validation, FA/placement search and
Desktop controls remain pending. Separate native-counted long-context studies
are exploratory until promotion criteria pass. Inkling's offload96 experiment
is not a global default.
MTP, DFlash2 and 8/24-hour stability remain `DEFERRED_BY_USER`; existing harnesses
and final-consolidation criteria remain applicable.
# Candidate1.0.20: execution identity and measured placement replay

Implementation is awaiting CPU/CUDA and real integration validation. Registry
measurement schema7 fingerprints the complete static execution across all five
samples and held-out: effective inputs/getters, named memory domains, ordered
tensor overrides, tensor split inputs and checkpoint budget. Free memory,
timings, tokens and private prefix state are excluded. Older rows remain stored
but are not promoted as schema7 evidence; binary identity remains independent.

Selection carries this expected contract to the planner. When a fresh plan
differs, one bounded replay resolves named buffer types in the current process
and remeasures the exact measured placement with no_alloc and current RAM/VRAM
reserves. It never shrinks an explicit context, overrides a fixed GPU constraint,
or replaces a larger selected automatic context merely to recover old scores.
Unavailable/infeasible measured execution restores configured values only for
opted-in fields, with one bounded numeric fallback before any weights allocate.
The rejected plan is retained; fallback cannot overwrite the selected record's
persistent placement namespace. No calibration runs in ordinary conversation.

`calibration_execution_api=1` adds `execution_verification` and `selection_state`
under `calibration_evidence`. An estimated match has actual `matches_measurement`
null. After allocation, getters and named buffers are compared again. A remaining
actual mismatch withdraws measured recommendations (`calibration_candidate_unverified`)
without a second weight allocation. This is static execution compatibility, not
new request quality, speed, physical residency or active Flash Attention proof.
`calibration_fallback_resources` explains configured fallbacks without disguising
them as selected measured inputs. Manual preferences and defaults are not saved
or rewritten by revalidation, replay or fallback. Checkpoints remain default0/cap256MiB.
