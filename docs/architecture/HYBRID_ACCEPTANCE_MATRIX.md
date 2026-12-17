# Hybrid acceptance criteria — 1.0.16 / 1.0.11

2026-12-16 work snapshot. PASS below is scoped to the compiled `228456e`
CPU/CUDA Server and the tested Desktop production services. A later native identity
requires its own regressions. Functional service tests do not certify visual UI.

The final compiled source `ae546ce` independently passes CTest, hybrid HTTP,
history/SSE, security, active-edit streams and semantic tool calibration on both
backends, plus the checkpoint bank. Production Desktop service tests, two-model
switching, upgrade/rollback, TLS and short stability retain their earlier scoped
`228456e` evidence. Real installed-client tests are recorded separately in the
[interoperability matrix](CLIENT_INTEROPERABILITY.md). The final Computer Use
retry with helper26.1212.42035 still fails window ownership recovery; no visual
criterion is promoted by this retry.

| Requested case | Evidence | Classification / boundary |
|---|---|---|
|1 Auto, automatic parameters|Hybrid HTTP CPU/CUDA; supported dimensions only|PASS; no invented Auto for unsupported parameters|
|2 Auto, fixed context|Hybrid HTTP fixed 98304 and actual short reload|PASS; saving 96K is distinct from loading it|
|3 Auto, fixed batch|Hybrid HTTP|PASS|
|4 Auto, fixed microbatch|Hybrid HTTP|PASS|
|5 Auto, multiple fields|Hybrid HTTP|PASS|
|6 Manual with inherited fields|Hybrid HTTP and draft contracts|PASS; positive context and resolved layers required|
|7 Individual default|Hybrid HTTP null and production draft|PASS|
|8 Individual automatic|Opt-in precedence and ResourceDraft assertions|PASS for supported modes; visual operation pending|
|9 Preserve untouched fields|Hybrid HTTP and Desktop production services|PASS|
|10 Server restart|Real process restart, same preferences/revision|PASS|
|11 Desktop restart|Recreated production API client, reopened saved configuration|PARTIAL; actual GUI restart/persistence visual check BLOCKED|
|12 Profile without lost preferences|Hybrid HTTP new flag; old behavior separately verified|PASS|
|13 Out of range|Atomic HTTP rejections and draft bounds|PASS|
|14 Incompatible combinations|Native request/resource unit tests and configuration contracts|PARTIAL; not an exhaustive physical configuration matrix|
|15 Manual context beyond resources|Explicit 1M policy, NoAlloc rejection, unchanged preferences, no shrink|PARTIAL; not physical RAM/VRAM exhaustion or recoverability under pressure|
|16 Explicit values vs recommendations|Plan/cache loads and private calibration no preference mutation|PASS for tested settings; no universal optimality|
|17 Plan Cache invalidation|Real fixed context/batch/op_offload transitions CPU/CUDA|PASS; namespace and limits retained|
|18 Calibration invalidation|Isolation, revision, Auto extended, corruption/expiry/rollback banks|PASS for tested six-dimensional Registry cases|
|19 Revision conflicts|HTTP409 and production Desktop draft preservation|PASS; no automatic overwrite/retry|
|20 Active inference edits|SSE captures old batch512 while saved revision128 applies next request CPU/CUDA|PASS; actual requests, not sleeps alone|
|21 Active calibration|Isolation, Reader/busy/cancel, private candidate production client|PASS in tested scopes|
|22 Older clients|Legacy profile-reset contract and old configuration editor fallback|PARTIAL; all historic external client versions not rerun|
|23 Existing configurations|Real 15→16 same DB/key, schema6 preserved|PASS for tested upgrade; no SQLite migration claimed|
|24 Safe rollback|Real 16→15 same DB/key, existing records retained|PASS; optional op_offload reset caveat documented|
|25 Permissions|Reader/denial contracts, security18 and TLS36 per backend|PASS locally; second host pending|
|26 Advertised vs effective context|Configuration API hides unloaded/stale effective values|PASS for API/services; visual presentation BLOCKED|
|27 Independent models|CUDA real switch 4096↔8192 and retained per-model preferences|PASS CUDA; CPU two-model switch not newly run|

Artifacts: `out/hybrid116-http-extended-{cpu,cuda}.json`,
`out/hybrid116-two-models-cuda.json`, `out/hybrid116-infeasible-context.json`,
`out/hybrid116-desktop-hybrid-131k-policy.json`,
`out/hybrid116-desktop-calibration.json`,
`out/hybrid116-stream-active-edit-{cpu,cuda}.json`, and the R2 regression reports.
The first Desktop fixture incorrectly requested 96K under a16K ceiling; its
correct rejection is preserved beside the corrected fixture. Rejected code quality
and initial environment/fixture failures are retained, never counted as passes.

All 18 master phases remain PARTIAL. Long8/24h tests are DEFERRED_BY_USER.
