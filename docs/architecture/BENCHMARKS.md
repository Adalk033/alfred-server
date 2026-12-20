# Baseline y protocolo de comparación

La [consolidación 1.0.15](../CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) añade inferencias reales de contexto ocupado y costes de checkpoints. La [continuación 1.0.14](../CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) conserva candidatos conjuntos medidos, min/max/medianas y calidad con held-out. No comparar tareas, presupuestos o fixtures distintos ni atribuir a una variable todo el cambio de una configuración. Solo la estabilidad prolongada de 8/24 horas permanece DEFERRED_BY_USER; las pruebas de contexto largo sí continúan.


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

## Protocolo de estabilización avanzada (2026-12-04)

La nueva ejecución conserva los antecedentes anteriores y sus 46 hashes de evidencia. Resultados locales nuevos: `../../out/stabilization/`, excluidos de Git. La línea base se toma de `d1b6da5`, binario CUDA SHA-256 `d7edac379472dfd95e64354711b4aa70d795d4b81657e19859b0f2b8a39c5c7d`; se conserva una copia del ejecutable, sin copiar los GGUF. `baseline-verified.json` registra contexto 4096, GPU 99, FP16, batch 512/ubatch 256, warmup y tres repeticiones. Medianas observadas Inkling 71.720 y Qwen 80.427 tokens/s. Son una nueva tanda bajo carga/temperatura actuales, no una regresión demostrada frente a otras sesiones.

Criterios antes de interpretar resultados: cero mezcla de credenciales, overflow controlado y recuperación, contadores nativos consistentes; recuperación exacta de tres identificadores sintéticos al principio/centro/final, JSON sin campos extra y terminación stop en todas las repeticiones. El criterio solo cubre esa fixture; texto plausible, HTTP 200, asignación o carga no bastan. No escalar ventanas tras fallo. Los presupuestos de generación y recuperación se registran por separado: un truncamiento por length sigue siendo fallo de calidad bajo su presupuesto, aunque un ensayo posterior con más tokens termine bien. En 4K una reserva 512 impide alcanzar 92.5% del prompt: registrar ocupación efectiva, y usar 256 cuando se quiera probar esa ocupación si la tarea puede terminar. No estimar tokens por tamaño de texto.

La progresión empieza en 4K/8K con 25/50/75/92.5%; ventanas siguientes pueden seleccionar menos ocupaciones para evitar redundancia, manteniendo el techo real de tokens observado. Comparar FP16/Q8/Q4 a igual ventana, fixture, controles y presupuesto antes de ensayar capacidad adicional. Tres repeticiones medidas y warmup por candidato; conservar errores, outliers y calentamientos. Una diferencia menor que la dispersión o sin repetición confirmatoria no selecciona un perfil más rápido. El umbral previo de investigación de regresión 20% sigue vigente para comparaciones equivalentes.

`advanced_inference_validation.py` registra hardware antes/después con temperatura y clocks cuando NVIDIA los proporciona, hashes antes/después, plan estimado/asignado, configuración efectiva, control nativo, tokenización, prefill/decode, TTFT/contenido visible y latencia HTTP. Los snapshots GPU son globales; no picos reales ni memoria exclusiva de una solicitud. No se vacía la caché del OS. Compilaciones u otras tareas concurrentes se deben indicar y sus tasas no sirven para seleccionar configuraciones finalistas. La comparación base/final cambia más que instrumentación; no aísla su coste.

Se preserva el primer intento `contexts-f16-4k8k.json`: Inkling respondió correctamente a 1002 tokens en tres repeticiones, pero la recuperación corta agotó 256 tokens y truncó JSON; Qwen alcanzó 3059 tokens correctos antes de un error de sustitución atómica del archivo de evidencia en Windows. Ese error pertenece al harness, no prueba un límite del modelo. La herramienta ahora distingue fallos de escritura y reintenta locks de lector acotadamente; recuperación usa 512 explícitos. Las repeticiones corregidas se guardan en archivos nuevos, sin borrar el intento original.

### Resultados de estabilización avanzada

Confirmación base/final (`comparison-confirmation.json`), contexto4096/FP16/B512/U256 y mismo prompt/sampling: warmup y cinco mediciones por modelo. CUDA base SHA256 `d7edac379472dfd95e64354711b4aa70d795d4b81657e19859b0f2b8a39c5c7d`, actual `7ee1b902fbe8c76bc588f9d13f23eda7fe4b0c718e1d3a6dd3f371fc419ec64f`.

| Modelo | Decode base → actual, tokens/s | Rango base / actual | Prefill base → actual, ms |
|---|---:|---|---:|
| Inkling IQ1_S | 71,433 → 71,588 (+0,22%) | 71,054–71,944 / 70,896–71,829 | 90,304 → 89,853 |
| Qwen Q5_K_M | 81,745 → 81,376 (−0,45%) | 80,110–82,251 / 80,000–82,082 | 9,438 → 8,988 |

No se demuestra aceleración general. La observación exploratoria anterior de Inkling−5,90% y tokenización+0,084ms no se reproduce en esta confirmación; conservar ambos grupos. Esta comparación cambia varias funciones y no aísla coste de instrumentación.

Contextos con recuperación exacta: Inkling FP16/11008 procesa10160tokens; Q8/16384 procesa15136; Q4/32768/U128 procesa30299 (warmup y tres mediciones, prefill mediano137954ms, decode33,486tokens/s). Q4/32768/U256 se rechaza por memoria/reserva antes de generar. Qwen FP16/128000 procesa118393tokens con tres fixtures correctas, prefill44403ms, decode47,038tokens/s. Son límites observados de esas fixtures, no máximos universales ni calidad certificada a capacidad nativa. El grupo largo Qwen pertenece al binario anterior `b859459d`; sus snapshots de cancelación tienen el defecto corregido por separado en `cancelled-context-after.json` sobre el actual. No se transfiere automáticamente el hash entre grupos.

Auto/Performance sin overrides asignan11008/128000 y producen decode corto71,180/80,686 y70,501/81,030tokens/s, respectivamente. Long Context Q8/B256/U128 asigna148480/262144 con entrada de offload9/25 y decode3,813/18,698. Warmup y tres mediciones: todos terminan length al presupuesto128; Inkling no tiene contenido visible. Estos PASS de protocolo sirven para comparar coste, no para declarar calidad del perfil ni ocupación de la ventana asignada.

Flash solicitadoOff/On a4K/FP16: decode68,840/71,708 Inkling y80,868/82,527 Qwen; ambas modalidades pasan tres fixtures de recuperación por modelo con presupuesto512. Auto también fue medido. El kernel activo sigueunknown: ninguna cifra de rendimiento reemplaza el getter público ausente. No se cambiaAuto globalmente por estas muestras. Q8/Q4 ahorran buffers de contexto, no una proporción universal de toda la memoria de arquitecturas híbridas.

Confirmación del candidato Performance: contexto8192/FP16/B512/GPUauto con microbatch256 frente512, prompt6123tokens Inkling/6132 Qwen, warmup y cinco mediciones por combinación. Las20 respuestas medidas pasan calidad exacta ystop. Prefill mediano8896,910→7998,677ms Inkling y1515,276→1361,885ms Qwen (aproximadamente−10%). Decode55,333→54,547 y70,742→66,548tokens/s; HTTP12833→12019 y2168→2084ms. U512 es candidato para ese trabajo dominado por prefill; consume más buffer y no mejora decode. U128 es más lento a8K pero permite el ensayo Inkling32K/Q4. No se modifica el default global ni el perfil real. Evidencias `performance-ubatch-{256,512}-confirmation.json`, con configuración pública, plan y getters; el sentinela interno−2 del plan Performance no se recomienda como setting público.
