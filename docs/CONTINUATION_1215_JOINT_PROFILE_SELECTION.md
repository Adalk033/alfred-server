# Continuación del plan maestro: selección conjunta · 15 de diciembre de 2026

Estado **PARTIAL**. Server **1.0.14**, Desktop **1.0.9**. Prevalece este informe para la nueva entrega; los resultados históricos conservan su binario y alcance originales. Un solo agente; commits locales, sin push, instalación, despliegue ni cambios en pesos, credenciales, firewall o certificados habituales.

## Fuente y alcance

Las mediciones principales se ejecutaron el 14 de diciembre; el QA se reanudó el 15. El tiempo entre sesiones no forma parte de estabilidad.

Fuente compilada `80e479c991cfaf7a77af3c670a19e76a233d6de36cb955f57273f804fb8c94e2`. Implementación `bb654af`; bancos administrativos `80e479c`; banco de rollback actualizado después, `eabfad9`. Las modificaciones posteriores de documentación y pruebas no se atribuyen al ejecutable. Binarios en `out/joint114-release-{cpu,cuda}`. Se conservan los ejecutables de 1.0.13 en `out/automatic113-release-{cpu,cuda}`.

Runtime nativo fijado en `1579b02545274244eb159d204218d8dfab37baf0`. No hubo backport ni sustitución de llama.cpp. Unsloth permanece en `c7e65d0455672688cc742658b0a43e4e65d26115`, solo lectura; ese checkout no acredita la procedencia del binario histórico de referencia `963971fd8`. Hardware del banco: i5-14400F, 16 procesadores lógicos, RAM 34125283328 bytes; RTX 5070 de 12227 MiB y driver 621.01. CUDA 13.5/MSVC 19.52/CMake 4.2.3, dependencias cacheadas/offline.

Se priorizó convertir mediciones en selección conjunta funcional y comprobable. No se declara cerrado el plan maestro ni se desplazan sus criterios restantes. **MTP, DFlash2, modelos auxiliares especulativos y estabilidad de 8/24 horas: `DEFERRED_BY_USER`**. Se conservan los bancos de larga duración para consolidación final; no constituyen estabilidad validada y no bloquean instaladores de prueba.

## Qué selecciona y cómo

[Contrato de selección, API, precedencia y búsqueda](architecture/JOINT_PROFILE_SELECTION.md). `automatic_parameters` permite seleccionar explícitamente batch, microbatch, KV K y KV V. Los valores existentes siguen como fallback; un PATCH explícito posterior desactiva la selección de ese campo. Manual conserva los valores configurados. No hay reinterpretación de preferencias legacy ni búsquedas durante conversaciones normales. El administrador selecciona tarea y presupuesto; no se añadió un clasificador automático por mensaje.

La búsqueda administrativa propone hasta cuatro candidatos representativos, preflight nativo y medición secuencial, con presupuesto de tiempo, cancelación y restauración de preferencias. Debe usarse en un servidor de prueba libre; no introduce un candado de mantenimiento contra otros administradores y un cierre abrupto puede impedir restaurar preferencias. Guarda las preferencias iniciales en la evidencia antes de cambiarlas. No hay producto cartesiano ni sonda larga automática en una completion.

El registro esquema 5 almacena los inputs configurados, asignación nativa, ocupación, cinco muestras con prefijo frío y held-out independiente. Se exige respuesta exacta, terminación normal, asignación y tiempos válidos. La comparación exige identidad modelo/binario/hardware/runtime/recursos fijos, tarea, fixture, presupuesto y contexto explícito compatibles. Pareto usa contexto, latencia, TTFT, prefill, decode y bytes host/device separados. No domina entre tareas, presupuestos, fixtures o entornos. Retención acotada a 64 con preservación de grupos de tarea/método y contextos amplios; no es un archivo ilimitado.

Auto usa latencia y prefiere menor asignación device dentro de un intervalo del 5%; documentos/historial priorizan TTFT, Performance decode, Long Context contexto. No se añadió Low Memory. Performance conserva la colocación completa en GPU: Qwen4 en 12 GB se prueba con Auto/offload parcial. El contexto explícito no se reduce; Auto puede conservar una ventana factible mayor que la calibración corta. El selector no garantiza un óptimo universal.

`configuration` y `calibration_evidence` explican fallback, campos automáticos, registro/fixture y valores seleccionados. La identidad del Plan Cache incorpora valores y huella de calibración. Siguen ocho entradas, namespace `placement-candidates-v2`, 900 segundos, reconsideración al crecer 256 MiB GPU/1 GiB RAM, reservas y revalidación no_alloc antes de asignar. No se cambió el esquema SQLite y no se serializan conversaciones, razonamiento ni KV de usuario. Una asignación fallida invalida la colocación como antes.

## Fixtures y presupuestos

Además de los cuatro fixtures v2, hay historial de doce intercambios con corrección en un turno anterior (v4, reposicionada en held-out), archivo sintético de 128 registros con tres hechos distribuidos y reubicados, flujo de dos funciones Python con resultado numérico calculado y aritmética de inventario. No se anuncian calibración de herramientas ni ocupación alta por tener solo un nombre de categoría. El historial nuevo exige consultar turnos previos; el último mensaje no revela la respuesta.

Los presupuestos 96/192/256/512 se versionan y seleccionan por separado. Los fixtures originales a 96 conservan v2; no se reescriben los rechazos históricos como éxitos. Los casos numéricos usan su respuesta exacta calculada; el diagnóstico `expected_identifier_present` corresponde a fixtures de identificadores y no es un gate numérico. La presencia de un identificador por sí sola nunca valida una respuesta.

## Resultados reales de calibración

Las cuatro búsquedas (Llama CPU, Llama CUDA, Inkling CUDA y Qwen4 CUDA) verificaron cuatro candidatos cada una, sin inferencia concurrente entre bancos. Pasaron selección de ambos batch frente a un fallback 1024/256, aplicación real, persistencia tras restart, precedencia explícita/Manual e invalidación por cambio de hilos. Qwen4 usó Auto y offload parcial. Las preferencias y claves pertenecen a estados temporales, nunca a la instalación habitual.

Cada fila siguiente pasó warmup, cinco mediciones frías y held-out. Contexto asignado: **8192**; tarea **short_chat**, presupuesto **96**, seed **42**, temperatura **0**. El cuerpo de la tarea es el mismo por candidato y la ocupación se informa, sin fingir una prueba de ventana llena. La selección es por tarea, no una recomendación universal.

### Recursos de los candidatos

Los bytes son buffers nativos observados, en MiB, no picos físicos ni prueba de residencia de páginas mmap. Host y device se mantienen separados; no deben sumarse como capacidad intercambiable. FA muestra el estado observado, no solo el input `-1`.

| Modelo/backend · candidato | KV K/V | Batch/uBatch | Hilos/batch | FA activa | Pesos device/host MiB | Contexto device/host MiB | Cómputo device/host MiB | Ocupación % mín–máx |
|---|---|---:|---:|---|---:|---:|---:|---:|
| Llama CPU · C1 | f16/f16 | 512/64 | 8/8 | desconocida | 0.00/1918.35 | 0.00/896.00 | 0.00/36.81 | 0.57–0.57 |
| Llama CPU · C2 | f16/f16 | 256/64 | 8/8 | desconocida | 0.00/1918.35 | 0.00/896.00 | 0.00/36.81 | 0.57–0.57 |
| Llama CPU · C3 | f16/f16 | 512/128 | 8/8 | desconocida | 0.00/1918.35 | 0.00/896.00 | 0.00/73.63 | 0.57–0.57 |
| Llama CPU · C4 | q8_0/q8_0 | 512/64 | 8/8 | desconocida | 0.00/1918.35 | 0.00/478.19 | 0.00/36.81 | 0.57–0.57 |
| Llama CUDA · C1 | f16/f16 | 512/64 | 8/8 | desconocida | 1918.35/308.23 | 896.00/0.00 | 35.31/4.00 | 0.57–0.57 |
| Llama CUDA · C2 | f16/f16 | 256/64 | 8/8 | desconocida | 1918.35/308.23 | 896.00/0.00 | 35.31/4.00 | 0.57–0.57 |
| Llama CUDA · C3 | f16/f16 | 512/128 | 8/8 | desconocida | 1918.35/308.23 | 896.00/0.00 | 70.63/8.00 | 0.57–0.57 |
| Llama CUDA · C4 | q8_0/q8_0 | 512/64 | 8/8 | desconocida | 1918.35/308.23 | 478.19/0.00 | 36.75/4.00 | 0.57–0.57 |
| Inkling CUDA · C1 | f16/f16 | 512/64 | 8/8 | desconocida | 7158.57/234.65 | 459.66/0.00 | 99.05/4.60 | 0.31–0.31 |
| Inkling CUDA · C2 | f16/f16 | 256/64 | 8/8 | desconocida | 7158.57/234.65 | 459.66/0.00 | 99.05/4.60 | 0.31–0.31 |
| Inkling CUDA · C3 | f16/f16 | 512/128 | 8/8 | desconocida | 7158.57/234.65 | 459.66/0.00 | 198.09/9.19 | 0.31–0.31 |
| Inkling CUDA · C4 | q8_0/q8_0 | 512/64 | 8/8 | desconocida | 7158.57/234.65 | 249.66/0.00 | 99.05/4.60 | 0.31–0.31 |
| Qwen4 CUDA · C1 | f16/f16 | 512/64 | 8/8 | desconocida | 7557.61/14280.58 | 263.09/0.00 | 109.86/2.88 | 0.45–0.45 |
| Qwen4 CUDA · C2 | f16/f16 | 256/64 | 8/8 | desconocida | 7557.61/14280.58 | 263.09/0.00 | 109.86/2.88 | 0.45–0.45 |
| Qwen4 CUDA · C3 | f16/f16 | 512/128 | 8/8 | desconocida | 7709.74/14128.45 | 263.09/0.00 | 135.69/5.65 | 0.45–0.45 |
| Qwen4 CUDA · C4 | q8_0/q8_0 | 512/64 | 8/8 | desconocida | 7939.74/13898.45 | 174.50/0.00 | 109.86/2.88 | 0.45–0.45 |

### Tiempos de los mismos candidatos

Prefill/decode en tokens/s; TTFT del motor y latencia de Server en ms. Medianas con mínimo–máximo entre las cinco muestras; no son intervalos de confianza. El estado de pesos/caché OS y el host compartido pueden variar. No se atribuye todo cambio a una sola variable ni se comparan latencias entre modelos con distintas longitudes de salida.

| Modelo/backend · candidato | Prefill mediana (mín–máx) | Decode mediana (mín–máx) | TTFT mediana (mín–máx) | Latencia mediana (mín–máx) | Calidad |
|---|---:|---:|---:|---:|---|
| Llama CPU · C1 | 83.11 (62.16–92.03) | 14.29 (12.69–16.14) | 566.18 (511.42–757.20) | 856.87 (766.53–1083.63) | 5 + held-out PASS |
| Llama CPU · C2 | 93.32 (83.95–94.47) | 16.54 (15.66–16.95) | 504.38 (498.23–560.64) | 751.20 (741.60–826.56) | 5 + held-out PASS |
| Llama CPU · C3 | 94.15 (82.88–94.76) | 16.10 (15.03–16.33) | 499.92 (496.86–567.87) | 762.37 (748.72–836.78) | 5 + held-out PASS |
| Llama CPU · C4 | 96.01 (88.27–98.32) | 15.05 (13.71–16.56) | 490.30 (478.80–533.32) | 736.38 (701.22–792.94) | 5 + held-out PASS |
| Llama CUDA · C1 | 5760.37 (4731.80–6285.61) | 108.63 (106.51–121.98) | 16.09 (15.73–16.39) | 40.20 (38.87–41.03) | 5 + held-out PASS |
| Llama CUDA · C2 | 5768.29 (4982.93–5906.90) | 97.15 (95.66–110.11) | 17.51 (16.19–18.19) | 43.73 (41.42–45.35) | 5 + held-out PASS |
| Llama CUDA · C3 | 4489.70 (4137.54–6213.56) | 94.80 (88.93–98.45) | 18.59 (16.60–20.57) | 47.87 (42.97–50.05) | 5 + held-out PASS |
| Llama CUDA · C4 | 4472.06 (4266.10–4752.42) | 106.77 (104.52–108.23) | 17.89 (17.68–18.60) | 42.39 (41.97–44.15) | 5 + held-out PASS |
| Inkling CUDA · C1 | 351.78 (337.84–382.88) | 83.37 (80.91–85.67) | 83.94 (82.83–86.66) | 579.23 (566.46–668.27) | 5 + held-out PASS |
| Inkling CUDA · C2 | 365.84 (348.40–375.12) | 84.85 (79.72–85.60) | 83.66 (82.77–85.78) | 598.74 (566.15–655.86) | 5 + held-out PASS |
| Inkling CUDA · C3 | 335.14 (324.89–365.30) | 83.36 (70.92–84.91) | 85.53 (82.57–94.83) | 656.56 (573.59–671.25) | 5 + held-out PASS |
| Inkling CUDA · C4 | 336.37 (310.34–366.10) | 81.21 (74.77–83.04) | 89.19 (85.49–98.43) | 634.58 (582.72–725.82) | 5 + held-out PASS |
| Qwen4 CUDA · C1 | 222.23 (206.23–235.30) | 49.49 (42.30–50.33) | 168.57 (159.42–182.02) | 273.71 (262.03–304.31) | 5 + held-out PASS |
| Qwen4 CUDA · C2 | 248.13 (220.11–256.33) | 52.34 (47.55–53.87) | 151.15 (146.31–170.18) | 250.19 (244.22–279.38) | 5 + held-out PASS |
| Qwen4 CUDA · C3 | 243.93 (229.21–258.81) | 55.10 (49.35–56.97) | 153.41 (144.70–163.43) | 247.09 (234.72–267.97) | 5 + held-out PASS |
| Qwen4 CUDA · C4 | 277.09 (251.88–283.41) | 56.98 (52.86–57.39) | 135.25 (132.27–148.51) | 229.67 (224.40–246.08) | 5 + held-out PASS |

### Decisiones aplicadas

| Modelo/backend | Parámetros medidos seleccionados | Candidatos elegibles / frente | Precedencia y persistencia |
|---|---|---:|---|
| Llama CPU | 512/64, KV q8_0/q8_0 | 4/3 | explícito / Manual / restart / invalidez PASS |
| Llama CUDA | 512/64, KV f16/f16 | 4/3 | explícito / Manual / restart / invalidez PASS |
| Inkling CUDA | 512/64, KV f16/f16 | 4/3 | explícito / Manual / restart / invalidez PASS |
| Qwen4 CUDA | 512/64, KV q8_0/q8_0 | 4/3 | explícito / Manual / restart / invalidez PASS |

El fallback del contrato se fijó deliberadamente en 1024/256 y se reactivó el opt-in después. La carga usó los valores del registro y expuso `selection_source=measured_calibration`; al fijar ambos números explícitamente dejó de seleccionarlos. El frente solo cambia campos opt-in. F16/Q8 tienen evidencia corta por tarea; Q4 automático exige al menos 50% de ocupación en todas las muestras y no fue promocionado aquí.

### Rechazos históricos: presupuesto frente a seguimiento de formato

| Modelo/tarea | Presupuesto | Resultado | Terminación / alcance |
|---|---:|---|---|
| Llama · code v2/v3 | 96 | quality_failed | token_limit, 96 tokens; coincidencia exacta=false |
| Llama · code v2/v3 | 192 | quality_failed | eog, 155 tokens; coincidencia exacta=false |
| Llama · code v2/v3 | 256 | quality_failed | eog, 155 tokens; coincidencia exacta=false |
| Llama · code v2/v3 | 512 | quality_failed | eog, 155 tokens; coincidencia exacta=false |
| Inkling · structured_output v2/v3 | 96 | quality_failed | token_limit, 96 tokens; coincidencia exacta=false |
| Inkling · structured_output v2/v3 | 192 | quality_failed | token_limit, 192 tokens; coincidencia exacta=true |
| Inkling · structured_output v2/v3 | 256 | verified | cinco muestras + held-out, exact_match; método/presupuesto separados |
| Inkling · structured_output v2/v3 | 512 | verified | cinco muestras + held-out, exact_match; método/presupuesto separados |

Llama sigue rechazado con 192/256/512 pese a terminar normalmente; no se arregla su criterio de formato ampliando el límite. Inkling valida salida estructurada con 256 y 512, tras agotar 96/192. El mayor presupuesto no cambia el fixture original a 96 ni se selecciona sin configurar `calibration_budget`. Se preservan los cuatro resultados de cada modelo.

### Tareas nuevas

| Modelo | Historial v4 | Documento distribuido | Análisis de código | Razonamiento |
|---|---|---|---|---|
| Llama | PASS · 256 | PASS · 256 | REJECT · 256 | REJECT · 256 |
| Inkling | PASS · 256 | PASS · 256 | PASS · 256 | REJECT · 256 |
| Qwen4 | PASS · 256 | PASS · 256 | REJECT · 256 | REJECT · 256 |

Inkling **reasoning a 512 pasó** las cinco mediciones y held-out, en una ejecución adicional con método/presupuesto propio; el rechazo a 256 (`token_limit`) permanece. Qwen4/code_analysis pasó calentamiento y tres mediciones antes de fallar en la cuarta medición: el registro incompleto no fue aceptado. El diagnóstico separado no sustituye una calibración de cinco muestras.

En los bancos dirigidos de las tablas se conservaron **27 calibraciones completas aceptadas** y **11 intentos rechazados** en estos estados de prueba, incluyendo las búsquedas y la repetición de referencia CPU; no significa 27 configuraciones únicas retenidas simultáneamente. Son 135 muestras medidas aceptadas y 27 validaciones independientes, además de warmups. Todos los tokens reutilizados de esas muestras fueron cero.

El diagnóstico sin contenido distingue formato de acierto: Llama incluye los valores correctos pero añade texto en code_analysis/reasoning. Qwen4 responde correctamente el warmup de code_analysis, pero la variante de la cuarta medición devuelve un número incorrecto; la reproducción aislada conservó solo esa clasificación. En reasoning contiene el valor correcto con texto adicional. Se mantienen los rechazos originales: un warmup correcto o una reproducción aislada no reemplazan las cinco muestras y held-out requeridos. No se atribuye el resultado a un defecto general del motor ni se debilita el criterio para aumentar el número de calibraciones aceptadas.

## Plan Cache y ciclo de recursos

Auto con techo inicial 16384, F16, batch512/ubatch64. Frío significa sin candidato en ese proceso/base; los archivos del SO no necesariamente están fríos. Las cinco recargas incluyen todos los misses/refits.

| Modelo/backend | Plan frío ms | Recargas: mediana (mín–máx) ms | Hits/5 | Restart ms |
|---|---:|---:|---:|---:|
| Llama CPU | 800.52 | 213.71 (195.54–227.56) | 5 | 203.01 |
| Llama CUDA | 1028.93 | 256.89 (244.16–266.25) | 5 | 249.12 |
| Inkling CUDA | 1770.21 | 394.89 (391.71–426.82) | 5 | 416.23 |
| Qwen4 CUDA | 13405.41 | 354.63 (348.21–19319.54) | 4 | 394.13 |

Llama CPU/CUDA comprobó corrupción, checksum, caducidad, batch/microbatch/KV/perfil/contexto/límite, reinicio y rollback a 1.0.13; CUDA añadió alternancia con Inkling. Los hits reales reconstruyeron el grafo y midieron una vez, sin llamar al fitter. No se alteraron umbrales para forzar hits. La evidencia incluye cada recarga y snapshots después de descargar; los bytes de proceso y VRAM global no se interpretan como una prueba de ausencia de fugas a largo plazo.

## QA final y compatibilidad de datos

- CTest: **15/15 CPU y 15/15 CUDA**.
- Bancos principales: **10/10**. QA adicional: **16/16 finales**, con el intento diagnóstico que falló por un atributo Python faltante conservado en `qa_attempts`; se corrigió el banco y se volvió a ejecutar. No fue un cambio en el ejecutable.
- Seguridad **18/18** por backend; TLS nativo **36/36** por backend. Administración **7/7**, uso **7/7**, streaming/cuotas/suspensión/rotación y calibración legacy aprobados.
- Historial/herramientas con SSE real: Qwen4 e Inkling **PASS**. Descubrimiento: siete modelos, cuatro estados, **14 cargas** y **27 snapshots** del catálogo; todos aprobados.
- Contratos nativos de Resource Planner y motor/prefijos: **4/4**, CPU y CUDA. Incluyen los checks existentes de reutilización, separación de ámbitos, cancelación/errores y presión acotada; no son OOM físico ni estabilidad prolongada.
- Identidad de ejecución consultada en ambos backends: versión **1.0.14**, fuente `80e479c991cfaf7a77af3c670a19e76a233d6de36cb955f57273f804fb8c94e2` y SHA de cada ejecutable coincidentes.

La estabilidad CUDA dio **31/31 en 300.406 s**, dos credenciales alternadas y cero tokens reutilizados entre ellas. Memoria privada observada: 3022.54–3066.01 MiB; al final 3027.51 MiB. RSS 2437.69–2442.70 MiB. El último tramo de diez muestras creció 1.81 MiB privados: no se oculta la tendencia ni se declara ausencia de fugas desde cinco minutos. Las series completas y snapshots de descarga están en la evidencia; el soak de 8/24 h sigue aplazado.

La prueba de actualización usó **una sola base temporal y la misma clave**: generó una calibración esquema 4 con 1.0.13, abrió el estado con 1.0.14 y comprobó su preservación íntegra y las preferencias legacy. El registro antiguo quedó stale por identidad, sin promoción ficticia. Tras una calibración nueva esquema 5 coexistieron ambos registros. Al volver a 1.0.13 se seleccionó exactamente su registro antiguo y hubo generación real correcta. No se restauró ninguna base de credenciales ni se migraron tablas. El rollback Auto CPU/CUDA también aprobó en los bancos principales.

Una regresión adicional de Llama volvió a medir candidatos y, después del restart, comprobó tanto la igualdad de recursos seleccionados como su aplicación a una **asignación real**. Se conserva aparte como `restart_selection_recheck`; esas calibraciones de regresión y las del QA legacy/upgrade no se confunden con el recuento del bloque principal de tablas.

Los fallos de calidad posteriores a inferencia no borran registros verificados y **no reembolsan** el trabajo de tokens ya ejecutado: se mantiene la contabilidad/cuota. Los intentos rechazados quedan en los reportes de los bancos; `last_run` del API representa el último intento, no un archivo ilimitado de fallos.

La evidencia curada está en [joint-profile-selection-1215.json](architecture/evidence/joint-profile-selection-1215.json). Contiene contadores, memoria, identidades, métricas, calidad y errores, sin prompts, respuestas completas, razonamiento ni credenciales. Los bancos y comandos quedan reproducibles en el repositorio.


## Contextos largos, Inkling y prefill

Esta entrega usa ventanas de calibración de 8192 y registra la ocupación real por muestra. No equivale a validar 8K lleno ni a validar 96K/128K. Las mediciones anteriores de contexto largo mantienen su alcance: Inkling 98304/F16/batch512/ubatch64/offload96 tuvo 6/6 en fixture corto y 2/2 al 25%; Qwen4 98304 y 131072 tuvo 2/2 por ventana al 50%. Ver [recursos 1.0.12](CONTINUATION_1214_RESOURCE_OPTIMIZATION.md). No son mediciones nuevas de 1.0.14.

Inkling 96/64/offload96 sigue **experimental**, sin cambio global. El umbral se lee por proceso; no se alterna por solicitud. El resultado histórico de prefill/decode 225.83/60.22 tokens/s y cómputo device 98 MiB no demuestra equivalencia con el binario de referencia de fuente no verificada. La brecha de prefill, las copias/lifetimes de expertos y la ocupación 50/75/90/95% siguen pendientes. Se mantienen los resultados de fallos y el costo de la calidad antes de recomendar cambios.

Qwen4 96K/128K al 75/90/95%, Qwen3.5 en contexto largo y GPT-OSS en tareas reales no se ejecutaron en este bloque de selección. No se confunden ventanas asignadas con ocupación medida. La siguiente ampliación debe usar conteo nativo y reservar generación, detenerse ante calidad/terminación/presión inválidas y conservar todos los casos.

## Prefijos y checkpoints

No se modificó la política. Presupuesto opcional hasta 256 MiB; default 0. Los contratos del motor y SSE conservan aislamiento por credencial, prefijo efectivo y cancelación/errores. La equivalencia, costo de guardar/restaurar, ahorro neto y política adaptativa para edición/compactación/contexto ocupado requieren una matriz dedicada; no se declaran resueltos por hits del Plan Cache, que almacena metadatos estructurales y no checkpoints privados.

## Desktop e interoperabilidad

Desktop permanece en 1.0.9, commit `69083ddbd653aae1b29c583f2fade478fcc0c18d04fe51c2867bf91eb5c97582`, sin cambios. CLI `90ff1633f379fcec6837a770efb2da8d96992e06132e32adea094cdc682aa9d4`, sin cambios. La API es aditiva; no se duplicó el planificador en clientes. Quedan pendientes controles visuales para tarea/presupuesto/auto por campo y explicación del frente/fallback por permisos, sobre el contrato ya documentado.

La sesión real de OpenCode/macOS/Qwen4 xhigh sigue validada por el reporte previo del usuario; no se volvió a pedir ni ejecutar. Las regresiones sintéticas locales de herramientas/historial/SSE no se presentan como una nueva validación remota de ese proyecto. Falta la generación/SSE remota adicional de Studio cuando corresponda, sin bloquear la optimización del motor.

## Estado de las 18 fases

| Fase | Criterio original / evidencia acumulada y nueva satisfecha | Pendiente, dependencia y siguiente acción | Estado actual |
|---|---|---|---|
| 1 Auditoría/línea base | Revisiones, binarios, hardware, inventario GGUF/hashes, licencia y pin identificados; baselines 1.0.12/1.0.13 preservadas; deltas 1.0.14 y fuente compilada trazables | Completar inventario final del segundo host del seguimiento original; la fuente exacta del binario de referencia no se presume disponible | PARTIAL |
| 2 Model Manager/split | Importación/integridad/recuperación histórica de Qwen4; carga/reinicio con shards y candidato nuevo; limpieza por modelo | Cerrar la matriz original de importación/recuperación y actualización, sin mutar pesos del usuario para inventar pruebas | PARTIAL |
| 3 Compatibilidad | Siete familias ejecutables en evidencia histórica y nuevas rutas Auto/calibración para tres arquitecturas | Ampliar tareas por familia; conservar rechazos de código/JSON y límites Llama/Mistral/Gemma | PARTIAL |
| 4 Estabilidad/ciclo | Recargas, alternancia de modelo, reinicio, rollback, corrupción y liberación observada | Presión/alternancia de más familias y recuperación tras OOM físico; 8/24 h DEFERRED_BY_USER, no bloqueantes | PARTIAL |
| 5 Registry | Ocho tareas con fixtures efectivos, presupuesto/versionado, cinco muestras frías + held-out, frente comparable y retención 64 | Herramientas, ocupación progresiva real, programación semántica más amplia y nuevas validaciones independientes | PARTIAL |
| 6 Selección automática | Selección conjunta opt-in de batch/microbatch/KV, fallback, persistencia/invalidez y precedencia manual; origen medido explícito | Hilos, FA, distribución conjunta y Low Memory; más calidad/ocupación por familia antes de políticas globales | PARTIAL |
| 7 Contexto/planificación | Auto-contexto reutilizable, reconstrucción tras restart, reconsideración y gate independiente cerrados para el alcance probado | Mayor cobertura de presión, variantes de hardware y contexto ocupado antes de declarar política óptima | PARTIAL |
| 8 Prefijos/checkpoints | Contratos históricos y ámbitos conservados; persistencia estructural sin KV privado | Política adaptativa, edición/compactación y equivalencia/coste de restauración; 256 MiB se conserva | PARTIAL |
| 9 Razonamiento | OpenCode Qwen4 xhigh real reportado, historial y herramientas/SSE acumulados | Otras variantes/familias y presupuestos grandes; no repetir la ruta real ya acreditada | PARTIAL |
| 10 Memoria/rendimiento | Candidatos ahorran fit real sin reducir reserva; carga de pesos y contexto temporizados por separado | Lifetimes/simultaneidad de copias de expertos y brecha de prefill; requiere fuente de referencia verificable para atribuciones | PARTIAL |
| 11 Diagnóstico | API aditiva de caché, selección medida, fallback, presupuesto, tareas y frente; OpenAPI actualizado | Completar matriz diagnóstica por entorno y coste del refresco; valores desconocidos no se fabrican | PARTIAL |
| 12 Catálogo Desktop | Desktop 1.0.9 preserva fuentes/contextos y no duplica el motor; contrato nuevo aditivo | Representación visual y catálogo remoto completo según seguimiento; no fueron necesarios cambios de UI | PARTIAL |
| 13 Diagnósticos Desktop | Sin controles experimentales ni duplicación de políticas | Evaluar visualización de tarea/evidencia por permisos cuando se incorpore UI | PARTIAL |
| 14 Keys/seguridad | Permisos existentes para calibrar/cargar, scopes/ACL/cuotas/rotación/TLS conservados y regresiones locales | Matriz original completa de roles/entornos y recuperación, separada de pruebas de rendimiento | PARTIAL |
| 15 Acceso privado | HTTPS/macOS previo y OpenCode real con compactación; entorno habitual intacto | Generación/SSE adicional de Studio remoto, no bloqueante para motor | PARTIAL |
| 16 Benchmarks | Candidatos reales comparados, cinco mediciones + held-out; Auto frío/recargas/restart, misses y rechazos retenidos | Más pares fríos independientes, tareas ocupadas y comparación causal de referencia | PARTIAL |
| 17 Estabilidad/interop | Pruebas cortas, credenciales alternadas y continuaciones conservadas | Alternancia/errores y clientes restantes; 8/24 h y especulación DEFERRED_BY_USER | PARTIAL |
| 18 Documentación/cierre | README, arquitectura, relevo, evidencia, versión e instalador actualizados | Cierre convencional de pendientes enumerados; no se exige ejecutar ahora lo aplazado | PARTIAL |

Se mantienen las dependencias y pendientes del seguimiento original. Los criterios implementados se incorporan a fases parciales; no hay porcentaje subjetivo ni cierre por agotamiento de esta intervención.

## Continuación concreta

1. Usar 1.0.14 y el registro esquema 5 como base. Revisar candidatos y calidad de cada tarea; no mezclar registros de binarios, presupuestos o fixtures distintos.
2. Añadir tareas de herramientas con verificación de argumentos/continuación (sin ejecutar herramientas en Server), casos semánticos de código más amplios y mayor validación independiente. Conservar los rechazos de Llama; un presupuesto mayor no arregla su seguimiento de formato en estos fixtures.
3. Construir ocupación progresiva mediante tokenizer nativo en calibración administrativa. Ampliar Inkling 98K/F16/512/64/offload96 a 50/75/90% con calidad; un proceso por variante de entorno. Medir prefill y decode por separado y snapshots host/device, sin atribuir automáticamente memoria virtual a residencia física.
4. Continuar Qwen4 96K/128K a 75/90/95% conservando reserva de salida; después Qwen3.5 y GPT-OSS. Mantener todo fallo/OOM/rechazo en evidencia. Solo entonces ampliar recomendaciones de KV; no recomendar Q4 automático desde fixtures cortos.
5. Ampliar candidatos de hilos, FA y distribución de pesos con comparabilidad y calidad; decidir Low Memory y clasificación de tareas sin recarga por mensaje. No cambiar defaults globales de Inkling desde una estimación.
6. Medir checkpoint adaptativo bajo 256 MiB: costo, equivalencia de restauración, reutilización y aislamiento tras edición/compactación. Conservar CPU/CUDA, cancelación y separación de credenciales.
7. Incorporar UI de Desktop para el contrato estable y completar los pendientes originales de clientes/roles/segundo host. MTP/DFlash2 y 8/24 h se reanudan únicamente en consolidación final según la decisión del usuario.

## Reproducción segura

Estados, claves y puertos temporales; las rutas de salida deben ser nuevas. Ejecutar una sola prueba de inferencia a la vez. El script administrativo cambia temporalmente preferencias y debe apuntar a un servidor aislado.

```powershell
$m = 'C:/Users/adal_/AppData/Local/AlfredServer/models'
$s = 'out/joint114-release-cuda/alfred-server.exe'
$l = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
$i = Join-Path $m 'Inkling-2-Mini-UD-IQ1_S.gguf'
$q = (Get-ChildItem $m -Recurse -Filter 'Qwen4*00001*.gguf').FullName
python tests/joint_calibration_contract.py $s $l out/re-joint-llama.json --tasks code --budgets 96 192 256 512 --search
python tests/joint_calibration_contract.py $s $i out/re-joint-inkling.json --tasks structured_output --budgets 96 192 256 512 --search
python tests/joint_calibration_contract.py $s $q out/re-joint-qwen4.json --tasks long_chat long_document_retrieval code_analysis reasoning --budgets 256 --search
python tests/automatic_resources_contract.py $s $l out/re-auto114.json --extended --rollback out/automatic113-release-cuda/alfred-server.exe
python tests/test_calibrate_resources.py
ctest --test-dir cmake-build-local-cpu -C Release --output-on-failure
ctest --test-dir cmake-build-server-cuda -C Release --output-on-failure
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 300 --interval 10 --output out/re-short114.json
# DEFERRED_BY_USER: bancos conservados; no ejecutar en esta intervención.
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 28800 --interval 30 --output out/re-8h114.json
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 86400 --interval 30 --output out/re-24h114.json
```

## Commits locales y entrega

Todos los commits pertenecen a `alfred-server`; ningún otro repositorio se modificó ni se hizo push.

| Commit | Responsabilidad |
|---|---|
| `bb654af` | Implementación nativa, fixtures, selección conjunta, precedencia, presupuesto y versión 1.0.14; prueba nativa de Pareto/comparabilidad |
| `80e479c` | Búsqueda administrativa acotada y contratos reales; **revisión compilada** |
| `eabfad9` | Banco de rollback compatible con persistencia de 1.0.13 |
| `d7fd47d` | Upgrade/rollback de calibraciones, aplicación real tras restart y diagnóstico sin contenido |

El commit de cierre documental conserva este informe, README, arquitectura, relevo y evidencia. No representa una recompilación del ejecutable. El HEAD de empaquetado es distinto de la revisión compilada y solo añade bancos de prueba.

| Artefacto | Ruta / identidad |
|---|---|
| Fuente compilada | `80e479c991cfaf7a77af3c670a19e76a233d6de36cb955f57273f804fb8c94e2` |
| HEAD de empaquetado | `d7fd47da479a25ac1f2fddb672faee484c54f98ecfe64eda7b1d7edbcd1f3deb` |
| CPU | `out/joint114-release-cpu/alfred-server.exe` |
| SHA CPU | `db731eb1f14d0e397549824bf86ceb8c2485a37f0b40340f5cb6a8549635f691` |
| CUDA | `out/joint114-release-cuda/alfred-server.exe` |
| SHA CUDA | `db4a4d00520a6c532e82e26d793baa978ec3259951fe271283cbdb189a274564` |
| Instalador | `out/installers/20261215-113811-1c6518/Alfred-Server-v1.0.14-win-x64-cuda-sm120a-setup.exe` |
| SHA instalador | `d7aa8caf5362c93e5608758beb9176510a11d5c5ac0856f861366e1ea406a4b8` |

**43 archivos** verificados por tamaño/SHA contra el manifiesto, dependencias y licencias incluidas (también OpenSSL), sin GGUF. El ejecutable del payload coincide byte por byte con el CUDA probado. La versión, revisión y hash consultados en ejecución coinciden. **Inferencia real antes y después de restart aprobada desde el payload**, con PATH limitado al paquete y Windows, sin depender del PATH del toolkit CUDA. Se comprobaron cuatro casos de carga/caché y dos respuestas JSON correctas. El instalador **no se ejecutó**: no cambió la instalación habitual.

Manifiesto curado: [release114-delivery.json](architecture/evidence/release114-delivery.json). Para rollback se conserva `out/automatic113-release-cuda/alfred-server.exe` (SHA `370d0e5497e053be7b3457bd4d3e4777a71b99f894b354f59bf1fe7ee33e0e79`) y el CPU 1.0.13 equivalente. No restaurar una base antigua de claves para revertir recursos; los bancos contrastaron las versiones en una misma base temporal. Las calibraciones incompatibles por identidad se conservan como stale y deben medirse de nuevo para el nuevo binario.

