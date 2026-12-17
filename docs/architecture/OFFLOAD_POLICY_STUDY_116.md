# Offload study boundaries — 2026-12-16

The pinned native source is `1579b02545274244eb159d204218d8dfab37baf0`.
`ggml_cuda_op_offload_min_batch()` reads the environment once into a function-static
integer (default32); device initialization captures that value. The device offload
predicate compares its operation batch size with the captured threshold. Therefore
changing a process environment variable between requests cannot establish a
different native threshold for an already initialized backend.

Native context construction passes `op_offload` to scheduler creation. Alfred's
new model-level boolean is the corresponding per-context permission, with the
existing native true default. It is included in estimate/load inputs, public
configured values and Plan Cache identity. It is not an observation of individual
kernels, PCIe transfers, host expert placement or an automatic CPU/GPU selector.

The read-only Unsloth reference distinguishes a short host-expert threshold policy
and a separate wider-microbatch policy. Its source comments refer to a different
GPU, bus, quantization and runtime patch. That evidence cannot select defaults on
this RTX5070 nor establish that Alfred's pinned engine contains the same patches.
No source was copied and no Unsloth code was changed. The historical runtime
`963971fd8` provenance remains unresolved; exact baseline reproduction is pending.

This iteration keeps process-static threshold experiments isolated and compares
op_offload on/off in separate fresh processes with the same requested model,
98304 context,25% occupancy,Q8 K/V,microbatch64, native threshold. Each point uses
warmup, one measurement and held-out with real tokenizer counts and synthetic facts.
Actual buffers and placement must be compared before interpreting rate changes.
One pair is exploratory and cannot determine a production default or universal
optimal setting. No default/policy changes follow automatically from the study.

Nsight Compute2026.4 is present; Nsight Systems was not found. Kernel/transfer
profiling has not yet been obtained. Tool presence is not profiling evidence and
no driver/global performance-counter settings were changed. Follow-up profiling
must use one owned local process, bounded captures and explicit request/phase
correlation; capture actual prompt/decode kernels and staging rather than counting
model-load warmup as inference. Measure host/device compute, transfers, synchronization,
working set/private bytes and runtime buffers separately. Preserve quality and
reasoning/tool behavior across configurations before selecting a policy.

## Completed exploratory pair

Both settings passed all three quality stages. Measured prefill was319.00tokens/s
(on) and326.06(off), decode57.40 and58.59. Requested GPU layers were49 in both,
but this is not equal tensor placement: on allocated6358506624GPU weight bytes
and1393850880host bytes; off allocated6671703424GPU and1080654336host bytes.
Device context1830453248 and compute459776768bytes matched. The measured rate
difference cannot be attributed causally to op_offload: automatic placement and
available global VRAM differed. Retain both outcomes, no default change, no claim
of engine speedup or optimal offload. Follow-up needs controlled tensor placement,
comparable free-device budget and at least five independent quality-gated samples.
