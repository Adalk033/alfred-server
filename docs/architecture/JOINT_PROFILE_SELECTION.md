# Joint profile selection

Server 1.0.14 adds opt-in measured selection of `n_batch`, `n_ubatch`,
`cache_type_k` and `cache_type_v`. Existing numeric/string preferences retain
their behavior. Threads, Flash Attention and weight placement remain constraints
or existing runtime policies; they are not jointly calibrated in this version.

## Preferences and precedence

PATCH `/api/v1/models/{admin_id}/settings`:

```json
{"automatic_parameters":["n_batch","n_ubatch"],"calibration_workload":"short_chat","calibration_budget":96}
```

The list is explicit opt-in, not an interpretation of missing preferences. Stored
numbers remain the fallback. A later explicit resource PATCH removes that field
from the automatic list. Combining a non-null explicit value and automatic opt-in
for the same field in one PATCH is rejected. `null` for one of these four resource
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

Schema 5 stores the four configured resource inputs, native allocation, timing,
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
API. Run it on an idle test server. It temporarily changes model preferences,
unloads between candidates, preflights native feasibility, measures candidates
sequentially, and restores preferences in `finally`. It does not create an
exclusive maintenance lock against other administrators. A process crash or
server shutdown can prevent restoration; preserve the starting preferences
before using it outside an isolated test state.

```powershell
# Set ALFRED_ADMIN_KEY securely in the environment; never pass it as an argument.
python scripts/calibrate_resources.py http://127.0.0.1:8080 mdl_0123456789abcdef out/new-search.json --fields n_batch n_ubatch cache_type_k cache_type_v --workload short_chat --budget 96 --candidates 4 --seconds 600 --activate
```

At most four representative candidates are used (reference, 256/64, 512/128,
512/64 with Q8 for opted-in KV fields). Fixed fields are preserved; duplicates and
inconsistent batch pairs are omitted. Each calibration has the server's existing
three-minute deadline; the search has its own time limit, stops starting work
with less than 30 seconds left, and requests cancellation on timeout, with a
15-second grace period. Restoration and network latency are additional overhead.
Without `--activate`, the original automatic list/workload/budget semantics are retained. If no automatic list existed, restoration stores an empty list (`[]`). Older binaries may conservatively invalidate a calibration after new preference fields are introduced; the records remain preserved.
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

Tool-task calibration, native-counted progressive occupancy, semantic code tests,
broader independent validation, thread/FA/placement search and Desktop controls
remain pending. Inkling's 96/64/offload96 experiment is not a global default.
MTP, DFlash2 and 8/24-hour stability remain `DEFERRED_BY_USER`; existing harnesses
and final-consolidation criteria remain applicable.
