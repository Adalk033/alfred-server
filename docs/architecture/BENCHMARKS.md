# Baseline y protocolo de comparación

## Baseline 2026-12-03 (antes de cambios de inferencia)

Fuente cruda: `evidence/baseline-inference.json`; harness `scripts/architecture-baseline.mjs`; fixtures y configuración quedan serializados en el resultado. 3 repeticiones de 6 casos por GGUF, contexto 4096, salida máxima 128, seed 1234, temperatura .2, GPU layers 99, batch 512 / microbatch 256. SHA-256 de ambos GGUF en `evidence/model-hashes.json`; no comparar IQ1_S con IQ1_M histórico.

| Modelo | HTTP/SSE completo | Terminación stop | Límite length |
|---|---:|---:|---:|
| Inkling IQ1_S | 18/18 | 14/18 | 4/18 |
| Qwen 9B Q5_K_M | 18/18 | 18/18 | 0/18 |

Inkling agotó presupuesto en contexto largo (3/3) y código (1/3). No es error del transporte ni evidencia de mejora/regresión: es el resultado bajo reserva 128, compartida con razonamiento. Su nivel mínimo de razonamiento no lo desactiva completamente. Las salidas están preservadas, incluyendo fallos.

Estas corridas utilizan el adaptador legacy con prompt de cliente implícito. No compararlas como A/B de rendimiento contra la ruta neutral, cuyo prompt es distinto. El primer request incluye costes iniciales de kernels; siguientes son candidatos a reutilización KV, cuyos tokens reales se registran en `metrics.tokens_reused`. No se presenta esta clasificación aproximada como benchmark puro de caché fría/caliente. Queda pendiente un grupo dirigido con prompt/estado controlado para RNG/KV.

## Criterios fijados antes de la comparativa final

Corrección y seguridad son gates: cero mezcla de credenciales, límites explícitos, cero herramientas ejecutadas por Server, cancelación y protocolo válido. Una regresión reproducible de latencia/throughput mayor de 20% en condiciones equivalentes exige investigación; es umbral de ingeniería, no promesa de mejora. Usar al menos 3 repeticiones, mediana/rango, denominadores iguales y separar carga, tokenización, prefill, decode y HTTP TTFT al primer contenido. Los cambios de protocolo/prompts se reportan como grupos distintos.

Medición RAM mediante API OS de Node: i5-14400F, 16 hilos lógicos, 34112798720 bytes RAM. GPU y driver confirmados con `nvidia-smi`; CIM no disponible en sandbox. Muestreo periódico de picos RAM/VRAM y A/B previo a optimizaciones todavía pendientes; no se inventan picos ni significancia estadística.

## Comparación final del mismo harness legacy

Se conservaron todos los intentos: `final-legacy-comparable.json` mostró Inkling 51,093 tokens/s y prefill 426,982 ms (medianas), superando el umbral de investigación frente al baseline inicial 67,150 / 336,294. La extracción del target del motor había perdido `/GL` de Release. Se restauró `/GL` y enlace `/LTCG` en original y Server; builds y suites nativas volvieron a pasar. No se atribuye toda variación a un único flag sin control experimental adicional.

La repetición pareada usa el mismo binario congelado inicial y el build final con LTO, misma máquina, GGUF, configuración y harness (36 solicitudes por condición):

| Modelo | Decode tokens/s antes → después | Prefill ms antes → después | Primer token motor ms, delta |
|---|---:|---:|---:|
| Inkling IQ1_S | 67,367 → 65,231 (−3,17 %) | 322,831 → 346,759 (+7,41 %) | +7,47 % |
| Qwen Q5_K_M | 39,479 → 56,797 (+43,87 %) | 78,222 → 76,972 (−1,60 %) | −5,11 % |

Evidencia: `phase11-paired-baseline.json`, `phase11-paired-lto.json`, `phase11-paired-summary.json`. El resumen conserva mediana, mínimo, máximo, n y ausentes por modelo/caso; regenerar con `scripts/summarize-benchmarks.py`. No hay regresión >20 % en decode/prefill/primer token del motor por caso en esta repetición. Tokenización de Inkling subió 0,200 ms (+20,69 %); es una diferencia pequeña de CPU, con rangos superpuestos y sin degradación equivalente de prefill/decode. Se conserva como observación, sin prometer su eliminación.

Limitaciones: el adaptador legacy añade reloj vivo y algunos prompts renderizados varían entre ejecuciones. Las longitudes/respuestas cambian: la mediana agregada de Qwen no demuestra mejora universal del kernel. Inkling terminó stop 12/18 en la repetición congelada y 14/18 en la final; el baseline inicial también fue 14/18. La primera petición está incluida (costes de calentamiento), sin presentarla como muestra caliente. El build de Desktop coincidió con parte inicial del grupo congelado; no hubo otro trabajo GPU. Son observaciones de ingeniería con tres repeticiones, no inferencia estadística. Capturas GPU antes/después registran clocks/temperatura variables. No comparar la ruta neutral como si tuviera los mismos prompts.

## RNG, KV y memoria dirigidos

Se ejecutó el harness existente `alfred-cli/scripts/audit-local-performance.mjs`, condiciones continuación y cambio de seed, 3 repeticiones por condición/modelo, contexto 4096/f16/128 tokens. Antes usa el artefacto histórico SHA-256 `1e86af886522002b931ed4db404af6a7f654cc6e8caa724002d06eb098c71b57`; después el build anterior a la corrección LTO SHA-256 `03bdb3c0be6e6225920c607767141f0c82e74ef9bad5fe2a6d9aa7d905e362b1`. Este grupo comprueba comportamiento y no se mezcla con el A/B de velocidad final.

Antes, pedir seed 1235 en caliente conservaba 1234 o 1236 y pedía recarga. Después aplica 1235 sin recarga en ambos modelos. Seed 0 y repetibilidad se validan además en el contrato del motor y la API neutral. Todos los casos dirigidos de estos dos modelos híbridos reportaron KV reutilizado 0: no hay mejora empírica de KV que afirmar. El aislamiento se valida aunque no exista reutilización.

Muestreo nvidia-smi y contadores de proceso cada 2 s más duración de consulta: picos observados de VRAM de dispositivo 10931 → 10930 MiB Inkling y 8508 → 8507 MiB Qwen; working set ~8,68 GB y ~6,46 GB respectivamente, prácticamente iguales. Son máximos muestreados, no picos exactos ni atribución exclusiva de toda VRAM al request. Qwen final solo tiene tres capturas por terminar rápidamente. Datos y resumen: `rng-kv-before/results.json`, `rng-kv-after/results.json`, `phase11-rng-kv-summary.json` en Server.

## API neutral y calidad

`alfred-server/tests/final_inference_benchmark.py`: 36/36 respuestas de protocolo válidas, 33/36 criterios de contenido satisfechos con reserva 128. Los tres fallos son HTML de Inkling: finish `length`, contenido visible vacío porque el razonamiento agotó la reserva; se preservan en `phase11-neutral-benchmark.json`. Qwen cumple los 18 criterios. Los seis casos dirigidos (seed 0 repetible, truncamiento real de un token, stop solicitado; dos modelos) pasan. No se presenta truncamiento como éxito de calidad ni se infieren conteos desde caracteres.

Nexus y programación usan CLI real y herramientas autorizadas. El harness actual conserva workspaces y transcripciones en `out/agent-regression` de Server. El primer grupo con reserva 1536 se conserva aunque falle. La ejecución Nexus con política corregida a 8K terminó 2/6; tras reanudaciones a 12K y una reparación asistida se verifican los seis artefactos, con solo cuatro últimos estados `finished`. Un `unverified` y un error por contexto no se convierten en éxito del runtime. `phase11-agent-summary.json` conserva cada condición, asistencia y hash. Programación y bugfix pasan 6/6 cada uno; recovery real confirma una única escritura por modelo. Son grupos separados, sin extrapolar tasas de calidad general. Los pesos IQ1_S y Qwen son exactamente los de fase 1; IQ1_M histórico no está disponible y no forma parte de esta comparación.
