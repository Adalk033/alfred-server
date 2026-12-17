# Oportunidades verificadas y decisiones117

Complementa las auditorías [llama.cpp](RUNTIME_MIGRATION_LLAMA_1_2_0.md) y
[Studio935-beta](UNSLOTH_0_1_935_REVIEW.md). Presencia en fuente no equivale a
capacidad activada ni a aceleración medida. No se copió código de Studio.

| Origen/versión | Capacidad/API | Arquitecturas | Beneficio esperado | Evidencia actual | Riesgo/complejidad | Diseño y decisión |
|---|---|---|---|---|---|---|
|llama1.2.0|Kernels CUDA de bias/controlador Inkling|Inkling2|Menos trabajo temporal/copias|Commits79fb30779/422534bd7; A/B32K +8,84% decode en el punto medido|Medio/baja integración; alto validar|Nativo enlazado; comparación integral, sin atribuir la ganancia a un solo kernel|
|llama1.2.0|Tiles/layout MUL_MAT_ID|MoE en Blackwell|Prefill/decode más eficientes|622b72154/4530d1c83 en fuente|Medio/baja integración|Se aprovechan por grafo nativo; no garantizan expertos residentes|
|llama1.2.0|KV tiled/asimétrica CPU|Atención compatible CPU|Menos memoria o mejor tasa|94f0743eb y construcción nativa; combinaciones no certificadas|Medio/media validación|Conservar formatos públicos y rechazo de incompatibilidad; no nuevos defaults|
|llama1.2.0|MoE cache y scratch prefill|MoE soportados|Reducir transferencias/reciclar memoria|f8b2ea0be y cambios fuente|Alto/alta|Investigar API pública estable y costes; no activar opciones de llama-server por analogía|
|llama1.2.0|n_layer_swa getter|Modelos SWA|Diagnóstico estructural más preciso|llama.h revisado|Bajo/baja|Oportunidad administrativa; no reemplaza asignación real ni certifica contexto|
|llama1.2.0|Estados llama_state_seq_*|Híbridos/recurrentes compatibles|Reutilizar prefijos con rewind|API y memoria recurrente central sin diff frente1579|Alto/alta validación|Conservar opt-in0/cap256MiB; adaptación depende de amortización, presión, aislamiento y calidad|
|llama1.2.0|FA efectiva|Dependiente de backend/KV|Observabilidad real|Sin getter público fiable|Alto si se infiere/baja mantener|Conservar unknown; Auto no equivale a activo; no integrar recomendación no medida|
|Studio935-beta|Catálogo contexto nativo descargado|GGUF|Descubrimiento coherente|f4472efffa|Bajo/baja|Ya existe distinción en Alfred; conservarla, sin copiar implementaciónAGPL|
|Studio935-beta|MicrobatchQwen4 y memoriaQSA|Qwen4|Mejor uso de cómputo/memoria|f21fe8970b en hardware distinto|Alto/media|Alfred usa no_alloc nativo; comparar candidatos compatibles localmente, no importar umbrales|
|Studio935-beta|Coste caché expertos/PCIe|MoE híbrido|Menos fallos/coste H2D|Estudio de fuente, sin profiling5070|Alto/alta|Investigación propia; RAM y VRAM separadas, sin paginación silenciosa ni máximo de capas indiscriminado|
|Alfred117|POST configuration/preview|Todas las que el planner soporte|Evaluar restricciones y fallback antes de guardar|CPU/CUDA finales19 casos por backend+5 gruposC#|Medio/media|Implementado con aislamiento y CAS, no_alloc, sin persistencia ni carga automática|
|llama1.2.0/Studio935|Especulación/DSpark/MTP|Variables|Fuera del alcance autorizado|Cambios fuente presentes|Experimental/alta|DEFERRED_BY_USER; no habilitar producción ni modificar defaults|
|llama-server1.2.0|Servicio/MCP/UI/auto-compaction|Aplicación upstream|Funciones de otro servidor|Release y fuente upstream|Alto/alta|No son APIs de biblioteca equivalentes al diseño de Alfred; no anunciar integración|

No se ha demostrado que el scheduler, fitter, Registry o snapshots propios
puedan eliminarse conservando seguridad, aislamiento, persistencia, cancelación,
compatibilidad y rollback. La simplificación realizada comparte validación y
aplicación de calibración entre preview y activación; no sustituye componentes
probados por supuestos equivalentes. Los beneficios de rendimiento pendientes
son hipótesis hasta obtener mediciones comparables con calidad aprobada.
El [A/B medido](RUNTIME_BENCHMARK_117.md) registra también una regresión Qwen4
híbrida de~27% bajo control Manual equivalente. La sonda Nsight está bloqueada
por ERR_NVGPUCTRPERM; no hay atribución causal ni cambios globales del controlador.
