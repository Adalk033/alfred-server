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

Without a stored preference or request override, the established neutral API reasoning default is preserved: Qwen uses non-thinking, and effort-based models use the lowest detected effort. This is a compatibility default, distinct from Inkling's native template default (`high`, 0.9). Effort does not promise a fixed token budget or a hard reasoning-off switch.

## Request controls

`enable_thinking` accepts a boolean. `reasoning_effort` accepts a model-validated string or number. They can also appear under `chat_template_kwargs`; equal aliases are accepted, conflicting aliases return an HTTP 400 validation error. Arbitrary template kwargs are rejected. A control unsupported by the loaded model returns `unsupported_capability` before prompt generation. `reasoning_budget` is unavailable in Alfred. The pinned upstream llama-common sampler has `reasoning_budget_tokens` and `common_sampler_reasoning_budget_force`, which force a closing sequence when compatible template tags exist. Alfred does not integrate that policy. It is not a native guarantee of the model's weights or an independently measured reasoning-token quota; no unsupported request field is advertised as functional.

These values are applied through llama-common's actual template inputs, with JSON-encoded kwargs. No generic instructions or personality are injected into user messages. The native model template itself may emit its trained effort directive; that is the model's defined control mechanism.

Capability publication distinguishes detected/native/runtime support from validation. A boolean reasoning parser flag alone is insufficient evidence for a toggle: the probe compares actual rendered prompts with thinking enabled and disabled. Effort levels are obtained through llama-common capability detection and rendered independently. The `max`/`xhigh` alias can be retained only if it matches a detected non-default rendering. Numeric effort is advertised only after distinct 0.2/0.35 renders, accepted 0/0.99 boundaries and rejected out-of-range values. `validation=template_render_verified` establishes template application, while `inference_validation=pending` avoids certifying behavioral quality merely from a template probe.

`controls` includes type, values, default, dependencies, restrictions, provenance, validation and lifecycle. Controls apply per request, without model reload. `enable_thinking` is available for a genuinely toggled template; an effort-based model cannot silently turn an unsupported boolean off request into a low-effort request. Native Inkling effort levels include `none`, `minimal`, `low`, `medium`, `high`, `xhigh`, and alias `max`, with a continuous 0–0.99 range when the actual template passes the probes. The `none` label does not independently establish zero reasoning tokens.

## Persistent native preferences

The existing model settings endpoint accepts canonical `enable_thinking` and `reasoning_effort` fields in addition to sampling and resources. A non-null value is saved in `manifest.defaults`, with its key recorded in `explicit_default_keys`. JSON `null` removes that preference and its explicit provenance; it does not request an off mode. Clearing one preference preserves other saved values. Arbitrary template kwargs and a separate reasoning budget are not persistent controls.

Settings validate the request schema and the model's inspected native template capabilities before saving, without allocating weights. The thinking preference must be boolean and requires an independently detected native toggle. Effort must belong to the template's detected levels or verified numeric range. For example, a Qwen thinking preference is valid, while an Inkling `enable_thinking=false` preference is rejected because that template has no independent toggle. Inference validates the chosen values again against the loaded runtime's capabilities.

Omitted request controls inherit the saved native preferences. Explicit request values, including `false` and numeric zero, override them only for that request. The configuration trace retains the original requested value (`null` when omitted), the effective value and `model_preferences`, `request` or `legacy_default` as the source. An unsupported thinking toggle has a `null` effective default and explains its absence, rather than advertising a false off switch. Qwen's configured sampling mode follows its saved thinking preference; explicit persistent sampling values remain higher priority than that mode's recommendations.

## Resolution and lifecycle

Administrator output limits remain enforced by the request schema and service. Explicit non-null request sampling values take precedence over persistent model preferences; GGUF sampling recommendations take precedence over family recommendations; general defaults fill the remainder. New imports keep GGUF recommendations separate from explicit preferences. Settings writes record explicit preference keys. Legacy stored defaults retain their values and report `legacy_model_defaults` because their original provenance is ambiguous; this compatibility choice avoids silently overwriting prior manual settings.

The server's CPU-only backend policy rejects per-model GPU offload settings. An omitted output budget limited by the administrator reports `administrator_limit` and its configured model default in the trace; an explicit over-limit budget is rejected by the request schema.

The service first fills per-model defaults, then the resolver applies the selected family/mode only to fields not explicitly chosen by a request or persistent model preference. Every resolved sampling parameter records requested/effective values, source, support, lifecycle and reload requirement in `configuration_trace`. Zero-valued samplers, `seed=0`, `false` reasoning controls and `repeat_last_n=-1` remain explicit values. Presence/frequency penalties use the real llama sampler. The scoped sampler is restored after each request.

Sampling and reasoning controls apply per request without inherently requiring a model reload. Administrative settings currently advance the registered model revision, so changing a saved default conservatively reloads the model on its next use. Context/cache/batch controls require a new context; model-device placement and mmap/mlock are model-loading parameters. Dynamic controls do not imply parallel inference slots or context shifting; these require separate implementation and validation.

## Verification

`test_model_profiles` exercises family identity checks, upstream Inkling/Qwen Jinja fixtures, dynamic control detection, numeric effort application, unsupported controls, conflicting aliases, request-zero preservation, stored native preferences and sampling by mode. `test_model_manager` uses GGUF fixtures with those actual templates to validate persistence, type/range/capability errors, null removal and preservation of other preferences without loading weights. These are schema/template/resolver tests, not substitutes for real GGUF inference. Real GGUF execution remains a separate opt-in integration check.
## Compatibilidad con clientes externos

El nombre visible puede personalizarse mediante `display_name` en settings del modelo. El identificador público se fija en el manifiesto. Cambiar el nombre visible conserva el ID público y las referencias guardadas. Los registros migrados de Desktop mantienen su identificador anterior para permisos e historial.

Los controles nativos conservan sus defaults de servidor y overrides persistentes. Una solicitud HTTP puede establecer `reasoning_effort` para Inkling o `enable_thinking` para Qwen. La aceptación depende de la plantilla de la variante activa. `none` es un valor de esfuerzo y su efecto depende de la plantilla.

## Joint selection (1.0.14)

[Current selection contract](JOINT_PROFILE_SELECTION.md): explicit opt-in for batch, microbatch and KV; quality-gated same-task/budget/fixture Pareto candidates, measured provenance, numeric fallbacks and Manual precedence. Schema 5 adds configured resource inputs and versioned generation budgets. New long-chat/document/code-analysis/reasoning fixtures are implemented; tool and high-occupancy calibration remain pending. The sections below describe the historical 1.0.13 behavior. Plan Cache keeps its existing namespace, bounds, reserves and native revalidation.

## Task-specific calibration and selection (1.0.13)

`POST /api/v1/models/{id}/calibration/run` accepts an optional `workload`: `short_chat` (default), `document_retrieval`, `code`, or `structured_output`. Fixtures are public and bounded. Code measures retrieval of a string literal from a C++ snippet, not compilation or general coding ability. Documents use 32 synthetic archive lines, not a high-occupancy certification. Structured output uses a strict flat JSON schema. Unimplemented long-chat/reasoning/tool/high-occupancy calibration categories are not advertised as supported tasks.

Each run uses one warmup, five cold-prefix measurements and one separate held-out fixture. Output must match exactly (parsed object equality for structured JSON), stop normally, have verified allocation and measurable timings, and reuse zero tokens across calibration scopes. Held-out failure prevents promotion and preserves previous verified records. Samples store counters, occupancy, output budget, finish reason, prefill/decode/TTFT/latency, placement, identity, fixture version and quality; never prompts or output/reasoning. Schema 4 adds task and held-out metadata; legacy schema 3 remains eligible for its original short-chat scope. Maximum 64 records per model is unchanged. Dominance comparisons stay within one task; final eviction avoids deleting the sole representative of a workload when alternatives exist.

Administrators may set `calibration_workload` through model settings. This selects which compatible task evidence is considered and does not mutate KV, batch, threads or explicit context. Document retrieval ranks by median TTFT; Performance ranks other tasks by median decode, while Auto ranks their median latency (decode tie break). Long Context's registry view prefers the larger measured context, but its loader remains governed by the existing native/memory policy; short synthetic tasks are not treated as full-window quality validation.

Precedence is administrative limits/model capabilities, explicit parameters, profile policy, compatible measured context, revalidated placement, then full-fit fallback. The loader uses measured contexts for Performance and for Auto when not smaller than the freshly estimated candidate; Auto does not silently shrink a larger feasible window on short-fixture speed alone. Only context selection is measured at this stage: joint tuning of KV/batch/threads/Flash Attention is still pending evidence. `calibration_evidence` exposes a record fingerprint, task, fixture and quality scope. Changing the selected measurement or resources invalidates the placement identity. No model is reloaded to classify each incoming message.

No database schema migration is needed: versioned JSON records use existing atomic document transactions. Server 1.0.12 ignores schema 4 for selection and safely falls back; identity mismatch invalidates calibration after binary/environment changes. Old verified records are not misrepresented as new multidimensional validation.

## Configuración híbrida (1.0.16)

Ver [contrato de configuración híbrida](HYBRID_CONFIGURATION.md): modos independientes, herencia real, CAS, compatibilidad, contexto fijo y límites de la previsualización. Calibration API 3 y Registry schema 6 se conservan; no hay promoción de benchmarks exploratorios.
