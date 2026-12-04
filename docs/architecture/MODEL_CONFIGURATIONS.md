# Model intelligence and dynamic controls

Registry version 1, sources reviewed 2026-12-03. `src/app/model_profiles.cpp` centralizes family detection, sampling by mode, template control probes and request resolution. Recommendations use manufacturer model cards and the embedded GGUF template; no external application code or dependency is included.

## Identity and provenance

Identification requires GGUF architecture **and** GGUF model identity (`general.name` or `general.basename`), never the filename. The first two adapters deliberately target Inkling-2-Mini with `inkling2`/`inkling2_loop`, and Qwen3.5-9B with `qwen35`. An unrecognized identity retains general server defaults and reports an unvalidated profile. Quantization is read independently from `general.file_type`; commercial family, internal architecture and quantization are separate fields.

`inspect_gguf` publishes GGUF version, name/base/size label, architecture, tensor count, native context, layers, scalar and bounded array architecture metadata, tokenizer, special token IDs, template hash and sampling metadata. Missing optional IDs/context/layers are `null`, rather than invented observations. The runtime is text-only: a model's native multimodality does not imply that this server can accept images. Existing registered manifests receive descriptive metadata upgrades only after their approved paths, sizes and modification times pass validation. Persistent defaults and resources are preserved.

## Recommendations

Primary sources: [Qwen3.5-9B manufacturer card](https://huggingface.co/Qwen/Qwen3.5-9B), [Inkling-2-Mini manufacturer card](https://huggingface.co/thinkingmachines/Inkling-2-Mini), and the [manufacturer's Inkling template](https://huggingface.co/thinkingmachines/Inkling-2-Mini/blob/main/chat_template.jinja). These are dated source observations, not a claim of a newly measured optimum. The Qwen card contains task-specific alternatives; the adapter selects its general-task recommendations and exposes the source and limitations. Actual model quality and resource profiles require separate hardware trials.

| Model/mode | Temperature | Top P | Top K | Min P | Repeat penalty | Presence penalty |
|---|---:|---:|---:|---:|---:|---:|
| Inkling general (also present in local GGUF sampling metadata, except repeat penalty) | 1.0 | 1.0 | 0 | 0 | 1.0 | unchanged general default |
| Qwen thinking, general task | 1.0 | 0.95 | 20 | 0 | 1.0 | 1.5 |
| Qwen non-thinking, general task | 0.7 | 0.8 | 20 | 0 | 1.0 | 1.5 |

The established neutral API reasoning default is preserved: Qwen uses non-thinking, and effort-based models use the lowest detected effort when thinking is not explicitly enabled. This is a compatibility default, distinct from Inkling's native template default (`high`, 0.9). Effort does not promise a fixed token budget or a hard reasoning-off switch.

## Request controls

`enable_thinking` accepts a boolean. `reasoning_effort` accepts a model-validated string or number. They can also appear under `chat_template_kwargs`; equal aliases are accepted, conflicting aliases return an HTTP 400 validation error. Arbitrary template kwargs are rejected. A control unsupported by the loaded model returns `unsupported_capability` before prompt generation. `reasoning_budget` is explicitly unavailable: this runtime has no mechanism that guarantees a separate reasoning-token quota.

These values are applied through llama-common's actual template inputs, with JSON-encoded kwargs. No generic instructions or personality are injected into user messages. The native model template itself may emit its trained effort directive; that is the model's defined control mechanism.

Capability publication distinguishes detected/native/runtime support from validation. A boolean reasoning parser flag alone is insufficient evidence for a toggle: the probe compares actual rendered prompts with thinking enabled and disabled. Effort levels are obtained through llama-common capability detection and rendered independently. The `max`/`xhigh` alias can be retained only if it matches a detected non-default rendering. Numeric effort is advertised only after distinct 0.2/0.35 renders, accepted 0/0.99 boundaries and rejected out-of-range values. `validation=template_render_verified` establishes template application, while `inference_validation=pending` avoids certifying behavioral quality merely from a template probe.

`controls` includes type, values, default, dependencies, restrictions, provenance, validation and lifecycle. Controls apply per request, without model reload. `enable_thinking` is available for a genuinely toggled template; an effort-based model cannot silently turn an unsupported boolean off request into a low-effort request. Native Inkling effort levels include `none`, `minimal`, `low`, `medium`, `high`, `xhigh`, and alias `max`, with a continuous 0–0.99 range when the actual template passes the probes. The `none` label does not independently establish zero reasoning tokens.

## Resolution and lifecycle

Administrator output limits remain enforced by the request schema and service. Explicit non-null request sampling values take precedence over persistent model preferences; GGUF sampling recommendations take precedence over family recommendations; general defaults fill the remainder. New imports keep GGUF recommendations separate from explicit preferences. Settings writes record explicit preference keys. Legacy stored defaults retain their values and report `legacy_model_defaults` because their original provenance is ambiguous; this compatibility choice avoids silently overwriting prior manual settings.

The server's CPU-only backend policy rejects per-model GPU offload settings. An omitted output budget limited by the administrator reports `administrator_limit` and its configured model default in the trace; an explicit over-limit budget is rejected by the request schema.

The service first fills per-model defaults, then the resolver applies the selected family/mode only to fields not explicitly chosen by a request or persistent model preference. Every resolved sampling parameter records requested/effective values, source, support, lifecycle and reload requirement in `configuration_trace`. Zero-valued samplers, `seed=0`, `false` reasoning controls and `repeat_last_n=-1` remain explicit values. Presence/frequency penalties use the real llama sampler. The scoped sampler is restored after each request.

Sampling and reasoning controls are request-scoped. Context/cache/batch controls require a new context, and the current service conservatively reloads the model for a changed registered resource revision. Model-device placement and mmap/mlock are model-loading parameters. Dynamic controls do not imply parallel inference slots or context shifting; these require separate implementation and validation.

## Verification

`test_model_profiles` exercises family identity checks, upstream Inkling/Qwen Jinja fixtures, dynamic control detection, numeric effort application, unsupported controls, conflicting aliases, request-zero preservation, persistent defaults and sampling by mode. This is a schema/template/resolver test, not a substitute for real GGUF inference. Real GGUF execution remains a separate opt-in integration check.
