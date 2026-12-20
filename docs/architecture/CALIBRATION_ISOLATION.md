# Administrative calibration isolation · Server 1.0.15


Runtime117 preserves API3/schema6. Environment/binary identity keeps116 records
historical/stale under117 without deleting them. Upgrade and rollback with the
same temporary store/key and interrupted-job recovery are exercised separately
in the runtime continuation. The new [draft preview](DRAFT_PREVIEW.md) resolves
compatible recommendations against a private candidate without running a
calibration, writing preferences or promoting historical evidence. More tasks,
architectures and high-occupancy calibration remain pending.


`GET /api/v1/system/status` advertises `calibration_api: 3`, the six
`calibration_resources`, and `calibration_thread_limit` (logical processors).
The administrative search client refuses older APIs. It does not PATCH settings
to evaluate or restore candidates.

`POST /api/v1/models/{admin_id}/calibration/run` accepts optional `resources`
(batch, microbatch, K/V type and generation/batch threads), `expected_revision`,
and `timeout_seconds` (1–180). Candidates use a private model configuration under
an exclusive inference reservation. Production resources, provenance, revision,
defaults and previous calibration records are preserved on rejection or abort.
Successful records are published atomically through the existing store operation;
the temporary engine is unloaded before releasing the reservation. Normal
inference subsequently loads the production configuration. No temporary candidate
publishes placement history or capabilities into the production model registry.

Admission uses a shared/exclusive gate covering queued and active inference.
Calibration fails busy rather than interrupting a normal request. During a job,
new inference and conflicting model/settings/load/unload/import/download/control
operations fail with HTTP 409 `calibration_busy`. Background download publication
does not proceed through that reservation. Status reports `calibrating` and hides
the experimental resource plan. Existing permission checks and model ACL apply;
no new user role or public inference permission is introduced.

`POST .../calibration/cancel` requests cancellation. Disconnect, stop and deadline
also cancel evaluation. Failed jobs retain prior verified records. A subsequent
startup marks a persisted unfinished job `failed/interrupted_restart`; there is
no temporary settings restoration to overwrite a later user edit. The persisted
state remains `calibrating` during finalization for compatibility with 1.0.14
recovery. Cleanup failures stop the service rather than exposing the candidate.
Timeout reports HTTP 409 `calibration_timeout`. Settings PATCH accepts transient
`if_revision`; stale edits and stale `expected_revision` return HTTP 409
`configuration_conflict`. Neither precondition is persisted as a preference.

Selection is explicitly opted in through `automatic_parameters`. Its supported
fields are `n_batch`, `n_ubatch`, `cache_type_k`, `cache_type_v`, `n_threads` and
`n_threads_batch`. Explicit values disable automatic selection for that field;
null restores inherited fallback; Manual bypasses measured selection. Thread zero retains the
native default. Search compares at most four representative candidates, not a
Cartesian product; thread search uses native, 4/4, 8/8 and 12/8, filtered by the
reported logical processor bound. Other fields remain pinned unless requested.

Measurement schema 6 records all six configured inputs. Identity schema/policy 4
includes binary, hardware, model and template identity, non-variable preferences,
and hashes of startup `GGML_OP_OFFLOAD_MIN_BATCH` and
`GGML_CUDA_CUBLAS_COMPUTE_TYPE`. No arbitrary environment text is logged.
Incompatible older records remain stored as stale; rollback can select its own
compatible record without restoring the credentials database. Five cold measured
samples and independent held-out quality remain mandatory for promotion. Short
fixtures do not prove high-occupancy accuracy. Flash Attention active remains
unknown where the native API provides no reliable getter; automatic FA selection
is not enabled. Q4 KV still requires occupied-context evidence.

Checkpoints remain RAM-only, opt-in, default zero, maximum 256 MiB. Resource-plan
telemetry adds nullable `prefix_checkpoint_capture_ms/bytes` and
`prefix_checkpoint_restore_ms/bytes`, plus capture/restore status. `not_attempted`
and null are not a zero-cost measurement. Timing includes allocation/native state
IO and synchronization, potentially pending GPU work; it is not isolated DMA time.
No adaptive checkpoint policy is enabled by adding this instrumentation.

See the [consolidation report](../CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md)
for measured scope, failures, pending coverage and exact binary identities.

## Desktop 1.0.11 y configuración independiente

Ver [contrato de configuración híbrida](HYBRID_CONFIGURATION.md): modos independientes, herencia real, CAS, compatibilidad, contexto fijo y límites de la previsualización. Calibration API 3 y Registry schema 6 se conservan; no hay promoción de benchmarks exploratorios.

## Fixture semántica de herramientas (1.0.16)

`tool_roundtrip` comprueba exactamente nombre y argumentos de una llamada a
`lookup_parcel`, incluidos distractores y una zona distinta en el held-out.
Inyecta una respuesta pública constante sin ejecutar ninguna herramienta. La
continuación debe devolver un identificador nuevo, disponible exclusivamente en
esa respuesta. No se guardan argumentos, IDs de llamada ni textos generados en
el registro de evidencia.

Cada muestra usa dos inferencias frías y dos ámbitos efímeros distintos. Divide
el presupuesto total entre ambas, conserva cinco muestras, calentamiento y
held-out, aplica cuotas y cancelación a las dos, y verifica que los recursos
efectivos coincidan. Latencia y tasas abarcan ambas inferencias; TTFT corresponde
al primer token de la primera. La ocupación es el mínimo de ambos prompts, para
no promocionar KV agresivo por una ocupación mayor de una sola vuelta. Las
métricas de cada vuelta se distinguen dentro de `tool_roundtrip`; la identidad
de fixture es `public_tool_roundtrip_v1_total_budget_<N>`. La calidad debe pasar
en ambas vueltas antes de publicar un registro. Es cobertura específica, no
soporte universal de herramientas por familia ni validación de toda la ventana.
