# Migración llama.cpp v1.2.0

## Referencias verificadas

Origen: `https://github.com/ggml-org/llama.cpp`, el mismo de FetchContent.
Anterior v1.1.1: `1579b02545274244eb159d204218d8dfab37baf0`.
Nuevo v1.2.0: `7b923e60af99239b876f33c192b736623ab573cf`.
Tag anotado: `d05926e610eaa78888e7ef07e34e8c2d3faa8a6c`.
Se verificaron tag y objeto peeled mediante `git ls-remote` y checkout detached.
La [release oficial](https://github.com/ggml-org/llama.cpp/releases/tag/v1.2.0)
identifica ese commit; no es la release v1.2.0 de ggml, que es otro proyecto.
El nuevo árbol incorpora ggml v1.3.0. Los paquetes upstream son referencias
de distribución: Alfred compila sus propios ejecutables, no los sustituye por
llama-server descargado.

Baseline preservada en `out/runtime117-baseline`, con copias CPU/CUDA e
instaladores Server16/Desktop11, SHA256, tamaños y caches CMake de compilación.
El [manifiesto](evidence/runtime117-baseline.json) separa HEAD documental,
revisión nativa y fuentes compiladas del [registro anterior](evidence/release116-delivery.json).
No se copiaron bases de datos ni credenciales. Los directorios nuevos son
`out/runtime117-{cpu,cuda}`, fuentes en `out/dependencies/llama_cpp-v1.2.0` y
salidas `out/runtime117-final-{cpu,cuda}`. No se recompila sobre las salidas116.

## Auditoría y adaptaciones

| Superficie | Cambio o revisión | Acción en Alfred |
|---|---|---|
| API llama.h | Getter n_layer_swa; ftype PTQ1; overflow de detokenize con INT32_MIN | API existente conservada; Alfred no llama llama_detokenize; no añadir formatos no validados a UI |
| common/chat.h | is_input pasa de booleano a método sobre marcas, con marca multimedia separada | Adaptar tokenización y redacción de diagnóstico a is_input(); preservar rechazo de special tokens en entrada |
| ggml.h | Nuevas operaciones y helpers; kernels internos reorganizados | Compilación estática íntegra, sin desactivar kernels para ocultar fallos |
| common/fit y estado recurrente/híbrido | Sin diff en fit.cpp/h y llama-memory{,-recurrent,-hybrid}.cpp entre los pins | Conservar fitter no_alloc y snapshots; no reemplazar políticas por funcionalidades de llama-server |
| CUDA/Blackwell | Tiles MoE más anchos y disposición por experto; fusiones BF16 | Disponibles al enlazar runtime, beneficio local pendiente de A/B |
| Inkling | Bias posicional fusionado y lectura in-place del controlador | Disponible mediante runtime; medir calidad, buffers y prefill/decode con mismos pesos |
| Qwen4 | Fused QKV y soporte de pesos Hadamard folded | No convertir ni modificar GGUF existentes; probar primer shard y grupo completo |
| CPU | Flash Attention tiled con KV cuantizada/asimétrica | Mantener formatos públicos f16/q8_0/q4_0 y validación nativa; no asumir todas las combinaciones |
| MoE cache | Lookup en grafo, I/O y reutilización de scratch de prefill | Investigar integración por API; no asumir que activar biblioteca activa las políticas de llama-server |
| Errores de batch | Error en lugar de abort para exceder batch/microbatch | Mantener validación previa, cancelación y recuperación acotada |
| Loaders y vocabulario | Cambios en loader y tokenización | Revalidar siete familias; no trasladar resultados de116 como actuales |
| Gramáticas/JSON/sampling | Sin diff en los archivos centrales revisados | Revalidar contratos de Alfred y semántica de salida; ausencia de diff no certifica comportamiento |
| SSE/servicio/MCP de llama-server | Nuevas rutas y UI upstream | No son endpoints nuevos de Alfred; conservar auth/scopes/ACL propios |
| Especulación/DSpark/MTP | Cambios internos presentes | DEFERRED_BY_USER, sin activación ni cambios de defaults |

La auditoría local completa se reproduce con `git log --oneline
1579b0254..v1.2.0` y `git diff 1579b0254 v1.2.0` en el checkout aislado.
`out/runtime120-changes.txt` conserva el índice de commits; el primer intento
de compilación detectó la incompatibilidad common/chat.h y se conserva en logs.

Flash Attention activa continúa **unknown**: no hay getter público de contexto
en llama.h. Auto es una entrada, no medición. `GGML_OP_OFFLOAD_MIN_BATCH` sigue
leyéndose en un static por proceso con default32; se conserva op_offload por
contexto, sin mutar variables globales ni reinicializar CUDA por mensaje.

## Identidad, evidencia y rollback

CMake exige que el HEAD de las fuentes nativas coincida con el pin, incluyendo
overrides offline. No basta con encontrar una plantilla Qwen4. Registry y Plan
Cache mantienen su contrato de compatibilidad por entorno/binario/runtime.
Los registros116 se conservan históricos y no se promocionan en117. Los
checkpoints son RAM del proceso: no sobreviven al cambio de ejecutable ni se
convierten en persistencia de conversaciones. La revisión del runtime anterior
permanece en el checkout y manifiesto de baseline.

Rollback de pruebas: parar solo el servidor temporal propio, ejecutar el binario
116 preservado con el mismo directorio temporal y sus credenciales, dejar que
el contrato invalide la evidencia incompatible. No restaurar una DB antigua.
Para recompilar116 usar su commit de Alfred y el pin1579 en otros directorios.
Los instaladores16/11 permanecen sin ejecutar. Para producción no se cambia
la instalación usual durante esta iteración.

Resultados nuevos, identidad compilada, pruebas, limitaciones y entrega se
registran en la continuación117. Ninguna mejora de RAM, VRAM, tasa o contexto
se deduce únicamente del changelog. No se elimina código de Alfred sin
equivalencia medida en seguridad, calidad, persistencia, cancelación y rollback.

## Resultado medido y aislamiento final

Ver [A/B y controles](RUNTIME_BENCHMARK_117.md): Qwen4 híbrido conserva una
regresión de decode cercana al27% con colocación manual equivalente; no se
atribuye únicamente a Auto. Los tiempos2f no se transfieren al binario final51c.
El final liga snapshots de capacidades al ejecutable/entorno/pesos/plantilla y
al digest del contenido, conserva historial privado y re-inspecciona metadatos
sin asignar pesos. Preview desactiva también el cache de colocación en memoria.
