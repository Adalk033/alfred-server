# Alfred Server — Informe de estabilización avanzada, 2026-12-04

## Seguimiento de interoperabilidad, 2026-12-10

El seguimiento parte de `a278f9021d49` en `main`. El commit local `bb93dc9` incorpora el diagnóstico de presupuesto, la reserva automática acotada, el catálogo público y la correlación de solicitudes. La [auditoría comparativa](INTEROPERABILITY.md) documenta el incidente, la revisión de Studio, el contrato HTTP y las limitaciones del cliente.

| Área | Estado | Evidencia |
|---|---|---|
| Reproducción original | PASS | El binario anterior devolvió HTTP 400 con `error.param=max_tokens` para 32768 en los dos GGUF. Generó con 2048 y con el campo omitido. Los registros históricos coinciden en el parámetro. |
| Catálogo e identidad | PASS | El registro instalado asocia `local/desktop-1207c77b694cd753a3e8f39a` con Inkling y `local/desktop-e6a57659fa1ea296a12ce543` con Qwen. Con los GGUF y registros aislados se comprobaron los IDs `local/inkling-2-mini-ud-iq1-s` y `local/qwen3.5-9b-q5-k-m`, sus aliases de prueba, el contexto efectivo de 4096, la ACL y la identidad única de uso. |
| SDK oficial OpenAI | PASS | 13/13 con el SDK 3.2.0. Ambos modelos pasaron JSON, SSE, uso agregado y llamada de herramienta con resultado en un turno posterior. También pasaron el conflicto de aliases, el exceso de contexto y la recuperación tras desconexión. |
| curl | PASS | 12/12 por HTTP local con ambos GGUF. El harness verificó los hashes de los pesos antes y después. |
| Seguridad y cuotas | PASS | 13/13 en el contrato HTTP de seguridad y 7/7 en uso y cuotas. |
| PowerShell y Alfred CLI | PASS | Descubrimiento con PowerShell y generación con el CLI existente para los dos IDs públicos. |
| Transporte Studio y telemetría | PASS | El transporte de Studio reprodujo el rechazo de 32768 y completó SSE con 2048 y con el campo omitido en ambos modelos. Inkling transmitió esfuerzo `low`. Qwen transmitió Thinking activado y desactivado, con razonamiento separado en el caso activado. Los streams exitosos incluyeron uso y tiempos coherentes con la cuenta generada. Cada modelo usó un proceso independiente de prueba para su pool HTTP. |
| Compilación y regresiones automáticas | PASS | CPU y CUDA Release, 12/12 CTest en cada configuración. Las 11 pruebas Python del banco de validación avanzada también pasaron. Para el fixture de junction de seguridad se ejecutó CTest con los permisos de Windows requeridos. |
| Motor con GGUF en CPU y CUDA | PASS | `test_engine_contract` pasó con ambos modelos en cada backend, incluidas las comprobaciones de prefill, decode, caché y cancelación. |
| Capacidades, preferencias y recursos | PASS | 46/46 con los GGUF reales. Inkling pasó los siete niveles nominales y el esfuerzo numérico 0.35. Qwen pasó ambos estados de Thinking. Se verificaron overrides, persistencia, recarga y recuperación de rechazos. Hubo 20 generaciones con contenido visible y seis terminaciones `length` sin contenido visible bajo el presupuesto de la prueba. El PASS corresponde al protocolo. |
| Interfaz gráfica de Studio | DEFERRED | Se probó el transporte real del checkout local. La presentación y configuración visual siguen pendientes. |
| Pendientes del informe de estabilización | DEFERRED | Se conserva el inventario y su evidencia original. |

Para repetir la comparación con los pesos existentes, ejecutar `tests/external_provider_contract.py` con un directorio de modelos, binario y destino JSON. El parámetro `--baseline` espera la respuesta anterior. `--unsloth-backend` ejecuta el transporte de una copia local de Studio con su entorno Python. Las credenciales de QA se generan en un directorio aislado. La [reproducción anterior](architecture/evidence/interop-before.json) y la [prueba posterior](architecture/evidence/interop-after.json) incluyen los hashes de binario. Los datos detallados están en `out/interop-sdk-final.json`, `out/interop-curl-final.json`, `out/interop-security.json`, `out/interop-usage.json` y `out/interop-capabilities.json`. El commit `4a6903f` contiene la auditoría y el banco de pruebas.

**Estado global: PARTIAL.** Cambios locales y regresiones completados en Windows CPU/CUDA. Hay evidencia reproducible de contextos, cachés y candidatos de rendimiento; continúan pendientes la selección automática de perfiles calibrados, comprobaciones externas y observaciones que la API pública del motor no ofrece. No se declara el plan completo PASS.

## Resumen ejecutivo y estado inicial — puntos 1–2

Se conservaron C++20, llama.cpp, los dos GGUF originales y la evidencia anterior. Se corrigieron revisiones obsoletas en solicitudes en cola, trazabilidad de carga, eliminación de preferencias mediante null, conteo de prefill interrumpido y snapshots de contexto después de limpiar estados. No se sustituyó el motor, se aplicaron perfiles al usuario real ni se publicaron remotos.

Inicio: rama `codex/inference-hardening`, HEAD `d1b6da5`, cuatro commits de fortalecimiento anteriores y benchmarks/reportes deliberadamente fuera de Git. Los 46 hashes de evidencia anterior coinciden. Unsloth se consultó en solo lectura, commit `a8dc930f6e4f4c8494d8a25dc62dec229b0f676d`; los módulos Studio relevantes tienen licencia AGPL-3.0-only y no se incorporó su implementación.

Entorno observado: Windows x64, i5-14400F, 10 núcleos/16 hilos, 34.112.798.720 bytes RAM; RTX 5070, driver 621.01, CC12.0, VRAM dedicada nominal 12GB; CUDA13.5.37, arquitectura de compilación120a, MSVC19.52.37029.0 y CMake4.2.3. llama.cpp limpio `171527522610996f5f0acf12334e185156ca8f44` (`b12774-171527522`). Las fuentes de memoria NVIDIA/CUDA se distinguen; RAM compartida no se cuenta como VRAM dedicada.

| Artefacto original | Bytes | SHA-256 |
|---|---:|---|
| Inkling-2-Mini-UD-IQ1_S.gguf | 7.764.293.056 | `17a7ff34acb0e1fe878309962458e0633172c7f93ffe3b1c4f5f6b317dc317db` |
| Qwen3.5-9B-Q5_K_M.gguf | 6.577.841.376 | `dc2a39aef291f91a9116ad214058da0d86eb648743a124bd8c333787c4b9c91c` |

No se comparó IQ1_S con IQ1_M histórico. Pesos usados en sitio, sin copias ni descargas nuevas. Auditoría final: ambos hashes intactos, 46/46 evidencias anteriores intactas y dependencias limpias. `integrity-final.json` y `artifact-manifest.json` identifican los artefactos conservados.

## Cambios y commits — puntos 3–4

| Commit local | Cambio |
|---|---|
| `44c9a10` | Contadores de batches de prefill confirmados/desconocidos, trabajo descartado y decisiones de reutilización de prefijos. |
| `e9647b2` | Releer revisión después de la cola, impedir sobrescritura de settings nuevos tras cargar, trazas de recursos y telemetría JSON/SSE/administración; null elimina preferencias de sampling. |
| `a2b95d5` | Harness de contexto tokenizado, fixtures deterministas, recuperación y clientes concurrentes. |
| `11366b2` | Hash del harness y snapshots de memoria en reposo con alcance explícito. |
| `48dd1aa` | Conservar el primer fallo de protocolo sin repetir timeouts inviables. |
| `c364189` | No recomendar valores internos ni candidatos rechazados; conservar el resultado nativo exacto y explicar la configuración pública válida. |
| `fd3ece0` | Sincronizar cero retenido/capacidad disponible después de invalidar memoria, incluidos errores tempranos y cancelación. |
| `53de8c6` | Curl real y regresión HTTP de contabilidad de contexto cancelado. |
| `e0be624` | Registrar el código de salida en fallos del contrato de apagado; no relaja la aserción ni declara corregido el fallo intermitente. |

Hashes de ejecutables actuales: CUDA `7ee1b902fbe8c76bc588f9d13f23eda7fe4b0c718e1d3a6dd3f371fc419ec64f`; CPU `93cf0ab69da506ccf8f6241d741983a9e8d1731e5b73756ecf278fdab368b3a0`. El binario CUDA anterior medido, `b859459db0ca5ac71d0699d8b4cf420ec6d46c1fbbef9b61ba5c16db43a9b61f`, está congelado en `out/stabilization/measured-cuda-alfred-server.exe`. Cada grupo debe atribuirse a su hash real; no transferir automáticamente la etiqueta «final» entre binarios.

## Antes/después y rendimiento — puntos 5 y 10

Comparación exploratoria equivalente: mismo GGUF/hash, prompt técnico, contexto4096, GPU99, FP16, batch512/ubatch256, seed1234, sampler y salida128; calentamiento más tres mediciones. Base `d1b6da5` frente a `b859459d`:

| Modelo | Decode base → mediana posterior | Cambio |
|---|---:|---:|
| Inkling IQ1_S | 71,720 → 67,489 tokens/s | −5,90% |
| Qwen Q5_K_M | 80,427 → 79,892 tokens/s | −0,67% |

No se demuestra aceleración general ni causalidad de esas diferencias. La tokenización Inkling pasó de0,4038 a0,4879ms en esa muestra; se conserva el dato y requiere confirmación. Confirmación posterior con calentamiento y cinco mediciones por modelo, binario actual7ee1: Inkling71,433→71,588 tokens/s (+0,22%), Qwen81,745→81,376 (−0,45%); rangos superpuestos. Prefill90,304→89,853ms y9,438→8,988ms. Tokenización Inkling0,4686→0,4001ms; la diferencia exploratoria anterior no se reproduce. `comparison-confirmation.json`. No hay aceleración general demostrada ni regresión superior al umbral20% en esta comparación. Esta comparación cambia más que instrumentación y no aísla su coste. No hubo medición confiable de disco frío ni vaciado invasivo de caché del sistema.

La corrección de contexto cancelado sí tiene reproducción antes/después: en Qwen128000, ambos binarios confirman512 tokens procesados y recuperación; el anterior publica283 retenidos/127717 disponibles después de limpiar, mientras el nuevo publica0/128000. Antes falla únicamente esa aserción; después pasan4/4. Inkling Q8/16384 pasa4/4 con512 procesados y0 retenidos.

## Contextos, calidad y configuraciones candidatas — puntos 6–9

Las fixtures se fijaron antes de ejecutar: recuperación exacta de tres identificadores al principio/centro/final, JSON sin campos adicionales y terminación stop. Se usa el tokenizer real, incluyendo template y reserva; calentamientos y errores se conservan. Código y resumen en la matriz avanzada son extracción de constantes y resumen extractivo de identificadores, no certificación general de programación o resumen semántico.

| Modelo/configuración | Nativo | Mayor ventana asignada en ensayos completos nuevos | Mayor prompt con fixture correcta | Evidencia |
|---|---:|---:|---:|---|
| Inkling FP16, GPU99, B512/U256 | 1.048.576 | 11.008 | 10.160 | `inkling-f16-11008.json`, seis mediciones PASS; binario b859. |
| Inkling Q8_0, GPU99, B512/U256 | 1.048.576 | 16.384 | 15.136 | `cache-q8_0-16k.json`, seis mediciones PASS; binario7ee1. |
| Inkling Q4_0, GPU99, B512/U128 | 1.048.576 | 32.768 | 30.299 | `inkling-q4-32k-ub128.json`, tres mediciones PASS; binario7ee1. |
| Qwen FP16, GPU99, B512/U256 | 262.144 | 128.000 | 118.393 | `qwen-f16-98k128k.json`, tres mediciones en128000; binario b859. |
| Qwen Q8_0/Q4_0, GPU99, B512/U256 | 262.144 | 16.384 | 15.140 | Ambos `cache-*-16k.json`, seis mediciones por modelo/cache; binario7ee1. |

Qwen superó progresivamente4K/8K/16K/32K/49152/65536/98304/128000 con ocupaciones seleccionadas. En128000, prefill mediano44.403ms y decode mediano47,038 tokens/s para la fixture de118393 tokens. Es distinto del benchmark de prompt corto y no se compara como regresión equivalente. Los controles de overflow/cancelación/recuperación de esa tanda pasan, pero los snapshots de retención en sus cancelaciones pertenecen al binario b859 y tienen el límite corregido posteriormente.

`GPU99` identifica el parámetro de offload solicitado y enviado al runtime; no significa una medición de99 capas residentes. Los getters verifican contexto, batch, microbatch, threads y slots; ubicación/mmap/mlock permanecen identificados como entradas del runtime cuando no existe un getter de residencia verificable.

Inkling32768/Q4/U256 fue rechazado por memoria/reserva: `estimated_plan.status=does_not_fit`, asignación nula y cero muestras de generación. No se redujo contexto ni se aplicó fallback CPU. La alternativa Q4/U128 terminó: calentamiento y tres mediciones correctas, ventana32768 y prompt30299tokens; prefill mediano137953,7ms, decode33,486tokens/s, HTTP aproximadamente143s. `inkling-q4-32k-ub128.json`. El timeout180s usado excede el default120s y debe acompañar ese candidato; la cola consume el mismo presupuesto. No se aplica automáticamente. Las asignaciones Long Context históricas152576/262144 siguen siendo antecedentes de carga; no se convierten en nueva calidad a esas capacidades.

Recomendaciones limitadas a candidatos: mantener FP16 como base conservadora; Q8/16K con offload completo es una alternativa comprobada para recuperación en Inkling. Q4 también pasa estas fixtures, pero no se hace default únicamente por ahorrar memoria. Qwen FP16 permite recuperar datos hasta118393 tokens con el coste de prefill indicado; usar ventanas menores cuando basten para la tarea. No se aplicó ninguna de estas configuraciones al perfil real del usuario.

| Objetivo del perfil | Inkling / candidato de referencia | Qwen / candidato de referencia |
|---|---|---|
| Auto | FP16 y GPU completo; ventana manual8K–11008 comprobada como referencia, sin confundirla con una nueva política automática optimizada. | FP16; elegir contexto según necesidad. Ventanas manuales hasta128000 comprobadas solo bajo las fixtures descritas. |
| Performance | Candidato explícito8K/FP16/B512/U512, GPUauto y perfilperformance: cinco fixtures correctas; mejora localizada de prefill frente aU256. | Mismo candidato8K/FP16/B512/U512 y cinco fixtures correctas. No demuestra decode universalmente mayor. |
| Long Context | Q8/16384 con GPU completo es una alternativa validada; Q4/32768/U128 pasa recuperación extensa con coste alto y timeout180s. La política automática a capacidad mayor requiere medir sus costes. | FP16/128000 tiene evidencia de recuperación extensa; Q8/Q4 a16K están comprobados, no su calidad general a262144. |

Los seis candidatos Auto/Performance/Long Context se conservan con configuración pública, configuración observada, objetivo, límites y hashes en `recommended-candidates.json`. Están vinculados a los hashes de modelos, RTX5070/driver621.01, backendCUDA y revisión exacta de llama.cpp de esta ejecución. No son recomendaciones universales ni perfiles calibrados almacenados y activados automáticamente. Revalidar si cambian modelo, runtime, hardware o configuración.


Confirmación Performance a igual ventana8192, FP16, B512, GPUauto/full y prompt6123tokens Inkling/6132 Qwen: warmup más cinco mediciones, calidad5/5 por modelo y candidato. Tiempo mediano de prefill:

| Modelo | U256 ms | U512 ms | Cambio |
|---|---:|---:|---:|
| inkling | 8896.9 | 7998.7 | -10.10% |
| qwen | 1515.3 | 1361.9 | -10.12% |

En el mismo grupo, decode Inkling55,333→54,547tokens/s y Qwen70,742→66,548; HTTP mediano12833→12019ms y2168→2084ms. Es un intercambio favorable a estas solicitudes dominadas por prefill, no una mejora de decode. U512 aumenta el buffer de cómputo y no se convierte en default global: cerca del límite de memoria puede ser peor. U128 es más lento a8K pero hizo viable Inkling32K/Q4. Evidencias `performance-ubatch-{256,512}-confirmation.json`; no confundir esta mejora localizada de prefill con una aceleración general.

Auto y Performance sin overrides siguen asignando11008/128000; medianas de decode corto71,180/80,686 y70,501/81,030 respectivamente (tres mediciones). Long Context Q8/B256/U128 asignó148480/262144 con entradas de offload9/25 y decode3,813/18,698tokens/s. Son asignaciones y coste de un prompt corto, no calidad al máximo: todos agotaron128tokens; Inkling no produjo contenido visible. No recomendar ese presupuesto para respuestas visibles. Las asignaciones dependen de memoria libre y no sustituyen los techos de calidad de la tabla.

Flash solicitadoOff/On: decode corto68,840/71,708tokens/s Inkling y80,868/82,527 Qwen, tres mediciones. Ambas modalidades pasan tres fixtures por modelo a4K/FP16. Auto también se midió; el kernel activo continúaunknown por ausencia de getter público. Las muestras no justifican cambiarAuto globalmente; Q8/Q4 requieren una combinación admitida por el grafo.

## Memoria — punto 11

Desglose real de buffers del runtime a **igual ventana8192**, GPU99/B512/U256. Valores enMiB convertidos desde bytes de `allocated_memory`; incluyen contexto/estados recurrentes según el grafo, sin equivaler a VRAM exclusiva de una solicitud:

| Modelo | Caché | Pesos GPU | Contexto GPU | Buffers de cómputo GPU |
|---|---|---:|---:|---:|
| Inkling | FP16 | 7158,57 | 1539,66 | 512,44 |
| Inkling | Q8_0 | 7158,57 | 823,41 | 512,44 |
| Inkling | Q4_0 | 7158,57 | 439,41 | 512,44 |
| Qwen | FP16 | 5595,78 | 306,25 | 262,51 |
| Qwen | Q8_0 | 5595,78 | 188,38 | 262,51 |
| Qwen | Q4_0 | 5595,78 | 124,38 | 262,51 |

Se conservan por separado estimaciones `no_alloc`, buffers asignados, RAM/working-set/privados del proceso y memoria global de dispositivo. Los picos OS son de toda la vida del proceso; las observaciones NVIDIA son snapshots globales. No hay pico exacto GPU por solicitud ni atribución arbitraria de memoria compartida. La tanda thinkingQ4 se solapó con compilaciones: usarla para calidad y contadores, no atribuirle una mejora de throughput.

## KV, razonamiento, telemetría, API y seguridad — puntos 12–16

- **KV:** el rollback recurrente sin checkpoints explica el rechazo de ciertos prefijos. Se publican candidatos, intentos, motivo y tokens efectivamente reutilizados. Una continuación cruda que conserva todo el estado reutiliza72 tokens Inkling y64 Qwen en CPU/CUDA. No es aceleración general entre conversaciones; no se activaron snapshots experimentales ni estados privados compartidos entre credenciales.
- **Razonamiento:** controles nativos Inkling `none/minimal/low/medium/high/xhigh/max` y esfuerzo numérico verificados, con `none` distinto de un apagado real. Qwen false/true conserva sampling por modo y overrides. La fixture thinkingFP16 generó871 tokens totales con presupuesto1024 y salida correcta; no se etiqueta ese total como tokens reasoning. Los truncamientos por length permanecen visibles: Qwen thinking a512 falló la fixture en warmup y tres mediciones, mientras1024 terminó correctamente. No clasificarlo como un límite de ventana. llama-common tiene una política de cierre por presupuesto, pero Alfred no la integra ni la anuncia como cuota nativa del modelo.
- **Telemetría:** relojes monotónicos; conteos del motor; batches confirmados separados de abortos parciales desconocidos; bytes/SSE no se cuentan como tokens. JSON, chunk finalSSE y uso administrativo incluyen configuración y tiempos de cola/carga/planificación/conteo/preparación/generación. Entradas, plan y getters reales se distinguen; FA activo y tokens separados reasoning/visibles siguen desconocidos cuando no son observables. La regresión HTTP confirma la corrección del snapshot después de cancelar.
- **API:** SDK oficial3.63.0 pasa13/13, curl real12/12, CLI existente2/2 con claves restringidas y workspace vacío de solo lectura. JSON/SSE, Bearer, catálogo/ACL, tools cuando están soportadas, errores y extensiones se conservan; los clientes pueden ignorar las extensiones Alfred. No se añadieron dependencias de Unsloth, Desktop ni CLI al servidor.
- **Seguridad/regresiones:** CPU y CUDA12/12 tras los últimos fixes; motor real con ambos GGUF en ambos backends; capacidades/persistencia46/46; scheduler real42/42 con1/2/4 clientes y contabilidad por credencial. SeguridadHTTP13/13, cuotas7/7 y ModelManager7/7 se reprodujeron con el binario actual (`*-current-final.json`); CLI existente2/2 también se reprodujo. Consola:12/13 en el cierre inicial por salida no limpia del primer proceso; reinicio sí pasó. Se añadió diagnóstico del código de salida sin relajar la aserción; tres repeticiones completas posteriores pasan13/13 cada una (`server_console-diagnostic-repeat*.json`). El primer fallo conserva su error vacío; no se recuperó su código ni se reproduce todavía, y no se declara corregido. No se encontraron eventos recientes de crash del ejecutable en Application. Calidad básicaFP16 conserva36/36 y36stop del binario anterior; la misma generación real de código/JSON/HTML/resumen/saludos con Q8 y Q4 pasa36/36 y36stop por formato sobre7ee1, con cache_configuration_verified y complete_quality_pass. El adaptador y sus hashes quedan preservados, sin versionar la modificación heredada del benchmark. No se repitió descargaHF de pesos porque no cambió ese componente y no era necesario descargar otro modelo.

## Estados de las trece fases — puntos 17–18

| Fase | Estado en este corte | Límite concreto |
|---|---|---|
| 1. Estado/línea base | PASS local | Integridad, revisiones, pesos, binarios y suites base identificados; sin disco frío certificado. |
| 2. Contextos largos | PASS acotado | Progresión prevista hasta Inkling32K y Qwen128000 completada con fixtures; máximos reales30299/118393. No es calidad universal ni certificación a capacidad nativa. |
| 3. Perfiles | PARTIAL | Candidatos vinculados y medidos, U512 confirmado; falta registro/selección automática de perfiles calibrados e invalidación persistente de esa calibración. Auto/Performance aún pueden coincidir. |
| 4. KV | PARTIAL | Causa y casos compatibles demostrados; checkpoints recurrentes no implementados. |
| 5. Cachés | PASS acotado | FP16/Q8/Q4 comparadas a igual contexto; Q8/Q4_16K12/12 cada una y generación real36/36 por formato. Long32K/Q4 comprobado; no certificación de calidad general. |
| 6. Resolver | PASS en alcance soportado | Precedencia, zero/false/null, revisión en cola, trazas y recomendaciones públicas compatibles verificados; no se anuncian controles no implementados. |
| 7. Flash Attention | PARTIAL | Getter público ausente y unknown correcto; Auto/On/Off comparados sin atribuir kernel activo ni beneficio universal. |
| 8. Razonamiento | PARTIAL | Controles y límites comprobados en tareas acotadas; presupuesto nativo separado no implementado y no hay calidad universal por nivel. |
| 9. Telemetría | PARTIAL | Snapshot de cancelación corregido y reproducido; falta coste aislado de instrumentación y picos/tokens no observables. |
| 10. Scheduler/estabilidad | PARTIAL |42/42 clientes concurrentes más pruebas FIFO/cuotas/revisión; no soak prolongado ni múltiples slots, estos últimos DEFERRED. |
| 11. Benchmark | PASS acotado | Warmups, tres repeticiones exploratorias, cinco para finalistas y base/final, hashes y fallos preservados. Sin significancia estadística ni control térmico estricto. |
| 12. Interoperabilidad | PARTIAL | SDK/curl/CLI locales pasan; GUI de tercero y segundo hostHTTPS BLOCKED por entorno no preparado. Procedimiento entregado sin tocar red. |
| 13. Documentación/cierre | PARTIAL | Reporte, docs y manifiesto cerrados; fallo intermitente de salida limpia pendiente de causa aunque tres repeticiones pasan. Sin push ni incorporación de archivos previamente excluidos. |

Quedan fuera: slots múltiples/continuous batching, nuevos backends, fine-tuning, entrenamiento, rediseño Desktop/CLI, OpenRouter, proxies/VPN, cambios de firewall, instaladores o despliegue público. La ausencia de segundo equipo/TLS/GUI se documenta; localhost no los sustituye.

## Evidencia reproducible y conservación — punto 19

Directorio: `H:/Projects/Alfreds/alfred-server/out/stabilization/`, ignorado por Git. Fuentes principales: `integrity-baseline.json`, `baseline-verified.json`, `comparison.json`, `contexts-f16-4k8k-corrected.json`, `qwen-f16-*.json`, `inkling-f16-11008.json`, `cache-*.json`, `capabilities-review-fixes.json`, `sdk-review-fixes.json`, `scheduler-final.json`, `final-curl.json` y `cancelled-context-{before,after,inkling-after}.json`; logs `ctest-*-review-fixes.txt` y `engine-*-review-fixes.txt`.

Conservar también: primer benchmark con variables redirigidas, fallo de fixtureWindows en sandbox, intento incrementalCPU incompatible y reconstrucción limpia, truncamiento Inkling256, bloqueo de reemplazo del JSON, Q4 interrumpido, rechazo32K/U256 y el fallo inicial del adaptador de calidad. `quality-adapter-attempt1.json` registra un error de import antes de iniciar servidor; no es fallo del modelo. El adaptador corregido, `run-profile-experiments.ps1` y `run-final-validation.ps1` terminaron; no se borró ningún fallo previo.

Los GGUF y ejecutables están identificados por hash; los reportes nuevos incorporan el hash del harness cuando el formato lo admite. Los estados aislados pueden contener hashes de claves y permanecen locales/ignorados. Los reportes/resultados y benchmarks previamente excluidos siguen fuera de los commits funcionales. `tests/final_inference_benchmark.py` conserva su modificación previa del usuario; no incluirla por accidente. `artifact-manifest.json` conserva hashes de reportes, logs saneados y harnesses, sin estados privados, dependenciasPython ni pesos. Los reportes activos previos se archivaron exactamente como `prior-FINAL_REPORT.md` y `prior-SERVER_IMPROVEMENT_STATUS.md`; sus hashes se incluyen.


Pendientes concretos: diagnosticar el fallo intermitente de salida limpia; selección automática de calibraciones versionadas; checkpoints recurrentes; desglose reasoning/visible y pico GPU exacto por request; A/B aislado de instrumentación; soak prolongado; GUI de tercero y segundo equipo con HTTPS. Multislots permaneceDEFERRED por arquitectura de scheduler y aislamiento. Las comprobaciones externas sonBLOCKED por entorno no preparado; los trabajos de implementación pendientes no se presentan como una imposibilidad del motor.
