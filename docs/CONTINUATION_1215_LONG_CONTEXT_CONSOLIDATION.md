# Consolidación de inferencia, contexto ocupado y seguridad · 15 diciembre 2026

## Resumen ejecutivo

Estado **PARTIAL**, Server **1.0.15**, Desktop **1.0.10**. Prevalece este informe
para esta continuación; el [informe 1.0.14](CONTINUATION_1215_JOINT_PROFILE_SELECTION.md)
mantiene sus resultados y criterios históricos. No se cierra ninguna de las 18
fases por porcentaje subjetivo. Un solo agente, commits locales, sin push,
instalación, cambios en GGUF, claves, certificados, firewall o entorno habitual.

Se corrige la búsqueda administrativa que modificaba preferencias para evaluar
candidatos. La evaluación es privada, con exclusión frente a inferencia y
operaciones incompatibles, cancelación y recuperación. Se añade selección de
hilos opt-in, identidad del entorno nativo y telemetría de coste de checkpoints.
No se actualiza el runtime ni se activa FA, KV agresivo, offload experimental o
checkpoints adaptativos como política global.

Se realizaron inferencias reales con tokenizer nativo y credenciales frías:
Inkling 98,304 al 50/75% y Qwen4 98,304 al 75%, con F16/Q8 y distintos microbatches.
Cada punto exploratorio incluye calentamiento, una medición y validación
independiente con hechos distintos, posiciones desplazadas y corrección posterior.
No se importa al Registry: todavía faltan cinco mediciones y cobertura más amplia
antes de promover una recomendación. Asignación, calidad y estabilidad prolongada
son criterios separados.

## Seguridad administrativa

Ver [contrato completo](architecture/CALIBRATION_ISOLATION.md) y OpenAPI. API 3
acepta `resources`, `expected_revision` y plazo 1–180 segundos. El candidato
utiliza una configuración local y no publica preferencias, procedencia, revisiones,
capacidades temporales ni historia de colocación en el registro de producción.
Una reserva compartida/exclusiva cubre admisión, cola y ejecución: calibrar no
interrumpe una petición ya admitida; nuevas operaciones incompatibles reciben
409 `calibration_busy`. Estado y catálogo no exponen el plan experimental.

Cancelación, desconexión y plazo liberan la reserva y descargan el motor
experimental. El arranque recupera jobs interrumpidos como
`failed/interrupted_restart`; no restaura un snapshot de preferencias sobre una
edición posterior. La publicación usa la transacción existente y conserva los
registros verificados anteriores. La finalización conserva estado persistido
`calibrating` para que 1.0.14 también reconozca un trabajo inacabado.
PATCH admite `if_revision` transitorio; un conflicto devuelve
`configuration_conflict` sin escritura. Permisos, ACL y cuotas existentes se
conservan, sin nueva facultad pública ni banco de credenciales restaurado.

## Contextos largos

Las tablas y la evidencia conservan los datos numéricos y las identidades exactas. La reserva es **512 tokens**, seed 1234,
temperatura cero y `cached_tokens=0` en todas las peticiones frías. Los contadores
incluyen plantilla nativa; no se estiman por caracteres ni se acorta el prompt
silenciosamente. El harness conserva intentos fallidos y detiene la progresión
ante fallo de calidad/protocolo o plazo.
Aquí fría significa sin reutilización de tokens; no implica disco, caché del SO
o GPU fríos. El modelo permanece cargado dentro de cada configuración.

Los tamaños host/device son buffers nativos realmente asignados, no RAM residente,
VRAM física máxima ni una medición de tráfico PCIe. Los tiempos de carga y ajuste
no se incluyen en la tasa de prefill. Un único medido no demuestra significancia
estadística ni calidad universal de la ventana.
TTFT es `first_token_ms` del motor; no equivale a latencia HTTP ni primer contenido
visible. La tabla muestra rangos de las peticiones ejecutadas, no cinco réplicas
medidas. Picos físicos por fase y comparación causal de copias siguen pendientes.
La memoria de contexto incluye KV y estado recurrente cuando corresponde; no
se presenta todo `context_bytes` como KV puro. Las comparaciones usan batch 512,
hilos configurados 0/0 (nativos 8/8), FA Auto con activo desconocido y el entorno
que identifica cada artefacto. Los recursos efectivos se conservan por proceso.

| Modelo / configuración / fuente | Contexto | Entrada nativa | Ocupación | Reserva | Calidad | Finish | Prefill t/s | Decode t/s | TTFT s | Pesos GPU MiB | Pesos host MiB | KV/estado GPU/host MiB | Cómputo GPU/host MiB |
|---|---:|---:|---:|---:|---|---|---:|---:|---:|---:|---:|---:|---:|
| GPT-OSS f16/f16/u256 /libre @25a3ccc | 32768 | 24568–24574 | 74.98–74.99 | 512 | 3/3 PASS | stop | 927.79–983.97 | 40.40–43.17 | 24.97–26.49 | 6649.1 | 4424.8 | 1536.0/0.0 | 239.6/43.3 |
| GPT-OSS f16/f16/u256 /schema @25a3ccc | 32768 | 24568–24574 | 74.98–74.99 | 512 | 3/3 PASS | stop | 901.43–958.31 | 35.48–44.17 | 25.64–27.26 | 6649.1 | 4424.8 | 1536.0/0.0 | 239.6/43.3 |
| Inkling q8_0/q8_0/u64 /off96 @25a3ccc | 98304 | 88459–88460 | 89.99–89.99 | 512 | 3/3 PASS | stop | 263.71–267.62 | 48.82–51.40 | 330.55–335.44 | 6063.9 | 1329.3 | 1745.7/0.0 | 438.5/37.6 |
| Inkling q8_0/q8_0/u64 /off96 @25a3ccc | 98304 | 93377–93381 | 94.99–94.99 | 512 | 2 PASS; 1 sin evaluar; TIME_LIMIT | stop/unknown | 263.30–263.46 | 51.03–51.28 | 354.43–354.64 | 6063.9 | 1329.3 | 1745.7/0.0 | 438.5/37.6 |
| Inkling q8_0/q8_0/u64 /off96 /held-out dirigido @25a3ccc | 98304 | 93381 | 94.99 | 512 | 1/1 PASS | stop | 288.37 | 52.35 | 323.82 | 6272.6 | 1120.6 | 1745.7/0.0 | 438.5/37.6 |
| Qwen3.5 f16/f16/u256 @25a3ccc | 32768 | 24558–24569 | 74.95–74.98 | 512 | 3/3 PASS | stop | 3594.24–3646.96 | 61.90–74.81 | 6.74–6.91 | 5595.8 | 666.9 | 1074.2/0.0 | 274.5/32.0 |
| Qwen4 q8_0/q8_0/u256 @25a3ccc | 131072 | 98285–98294 | 74.99–74.99 | 512 | 3/3 PASS | stop | 707.25–745.57 | 31.17–36.78 | 131.84–138.97 | 6361.7 | 15476.4 | 1768.3/0.0 | 423.8/27.9 |
| Inkling f16/f16/u64 /off96 @34339c2 | 98304 | 49141–49149 | 49.99–50.00 | 512 | 3/3 PASS | stop | 218.75–223.69 | 50.77–52.71 | 219.69–224.64 | 5527.3 | 1865.9 | 3275.7/0.0 | 98.5/37.6 |
| Inkling q8_0/q8_0/u64 /off96 @34339c2 | 98304 | 49141–49149 | 49.99–50.00 | 512 | 3/3 PASS | stop | 370.42–376.49 | 59.77–62.30 | 130.55–132.66 | 6530.8 | 862.4 | 1745.7/0.0 | 438.5/37.6 |
| Inkling q8_0/q8_0/u64 /off96 @34339c2 | 98304 | 73711–73716 | 74.98–74.99 | 512 | 3/3 PASS | stop | 354.32–355.65 | 57.28–57.85 | 207.26–208.04 | 6530.8 | 862.4 | 1745.7/0.0 | 438.5/37.6 |
| Qwen4 f16/f16/u64 @34339c2 | 98304 | 73702–73719 | 74.97–74.99 | 512 | 3/3 PASS | stop | 308.01–314.62 | 39.11–47.44 | 234.26–239.29 | 6225.6 | 15612.6 | 2463.1/0.0 | 114.1/6.9 |
| Qwen4 f16/f16/u256 @34339c2 | 98304 | 73702–73719 | 74.97–74.99 | 512 | 3/3 PASS | stop | 752.58–767.11 | 44.78–47.74 | 96.08–97.96 | 6155.7 | 15682.4 | 2463.1/0.0 | 269.1/23.5 |
| Qwen4 q8_0/q8_0/u256 @34339c2 | 98304 | 73702–73719 | 74.97–74.99 | 512 | 3/3 PASS | stop | 880.94–912.37 | 36.81–42.01 | 80.78–83.67 | 7172.7 | 14665.5 | 1343.3/0.0 | 326.7/23.5 |


**95% Inkling:** la serie original terminó `TIME_LIMIT` a los 1800.031 s, después
de calentamiento y medición correctos; su held-out quedó sin evaluar. Se conserva
ese intento. Una prueba dirigida completó únicamente el mismo held-out: mismo
SHA del prompt, 93,381 entradas, mismo binario y parámetros solicitados, pero
otra distribución real GPU/RAM. Pasó calidad; no se mezclan sus tiempos con la
serie anterior ni se presenta como una serie completa dentro del mismo proceso.
En el intento interrumpido, la entrada es la tokenización presentada; no prueba
que todo el prefill finalizara. Finish/tasas ausentes permanecen unknown.

Hay **36 respuestas completadas correctas y un intento sin evaluar por plazo**.
Cada punto ordinario tiene solo una repetición medida, además de calentamiento y
held-out. No son cinco repeticiones ni promociones al Registry. Se mantiene
pendiente repetir 95% en una serie completa, más réplicas, F16 de alta ocupación
y otros tipos de tarea; Qwen4 90/95% en ambas ventanas sigue pendiente.

Evidencia: [consolidation115-long-context.json](architecture/evidence/consolidation115-long-context.json).


Qwen3.5 pasó 3/3 a 32K/75% con `enable_thinking=false`. GPT-OSS pasó 3/3 en salida
libre y 3/3 con schema de tres strings a 32K/75%, con `reasoning_effort=low`
realmente enviado. El schema no contiene los valores esperados. En GPT-OSS low
no equivale a desactivar razonamiento. Esto no borra los fallos históricos de
otras tareas, ventanas, presupuestos o esfuerzos; faltan más réplicas y ventanas
mayores. Los flags de formato y presencia de valores son diagnósticos separados,
no un reemplazo de igualdad exacta y terminación normal.

## Inkling y Unsloth

La comparación constante inicial usa la fuente `34339c27781f9ee24b3bbe802b20afc68055788f50276acbd8b33a4b92a06790`,
CUDA SHA `12035468eb8ea3d5e9dd8d831e39cf8705fffa3341a0dfe850b8a1744ea698c7`.
No atribuirla al ejecutable final posterior. Se preservan las salidas
`out/consolidation115-release-{cpu,cuda}`. La revisión final añade hilos/identidad
y costes de checkpoints; cada banco declara su binario efectivo.

En Inkling, F16 al 50% dio unos 219–224 tokens/s de prefill; Q8 al 50% unos
370–376 y al 75% unos 354–356, con calidad correcta en los casos ejecutados.
El cambio redujo KV y permitió más pesos GPU, menos pesos host y otro buffer de
cómputo. Es una mejora de configuración observada; no demuestra que KV por sí
solo cause toda la ganancia. El umbral experimental 96 sigue limitado al proceso
del experimento, sin promoción automática por modelo.

En Qwen4, F16/ub64 al 75% dio unos 308–315 tokens/s; F16/ub256 unos 753–767;
Q8/ub256 unos 881–912. Conservar la variante lenta y los efectos en decode y
memoria. El planificador puede cambiar colocación al cambiar microbatch/KV:
estas comparaciones no son una atribución de una única variable.
Q8/ub256 tuvo decode de 36.81–42.01 tokens/s frente a 44.78–47.74 de F16/ub256;
la mejora de prefill no lo convierte en ganador universal de conversación corta.

Consulta técnica **solo lectura** de Unsloth observado en `c7e65d0455` y del
runtime MIT fijado en `1579b02545274244eb159d204218d8dfab37baf0`.
No se copió código de Studio AGPL ni se equipararon runtimes. La fuente exacta
del binario histórico de referencia `963971fd8` sigue sin verificarse.
El backend CUDA lee `GGML_OP_OFFLOAD_MIN_BATCH` al inicializar dispositivos
(default 32); no se encontró setter público por contexto. Por ello no se cambia
la variable global entre peticiones ni se reinicializa por mensaje. No hay traza
de profiler que confirme causalidad de copias de expertos; los snapshots de
utilización son observaciones puntuales, no prueba de lifetimes o PCIe.

## Automatic Profile Selection y Plan Cache

`automatic_parameters` admite seis campos: batch, microbatch, K/V y ambos hilos.
Solo los campos opt-in pueden apartarse del fallback. Valores explícitos
desactivan su opt-in; null hereda; Manual omite selección medida. El hilo cero
mantiene el default nativo. La búsqueda representativa de hilos compara native,
4/4, 8/8 y 12/8, limitada por procesadores lógicos y por cuatro candidatos.
No hay producto cartesiano ni afinidad automática nueva.

La selección conserva calidad, tarea/fixture/presupuesto, contexto, frente Pareto,
persistencia y precedencia. Identidad esquema/política 4 incluye hashes de las
dos variables nativas relevantes al arranque. Valores incompatibles quedan stale,
sin borrar datos ni promocionar evidencia de otro proceso. No se registran textos
arbitrarios del entorno. FA activo continúa **unknown** al faltar getter fiable;
no hay selección automática basada solo en que el configurado sea Auto.

Plan Cache mantiene namespace `placement-candidates-v2`, ocho entradas, 900 s,
reconsideración por 256 MiB GPU/1 GiB RAM, reserva y revalidación no_alloc. Los
valores seleccionados y huella entran en identidad. Sin relajación de límites,
recarga por mensaje ni cambio de esquema SQLite. Low Memory y distribución
conjunta permanecen pendientes; no se adopta una política universal desde estas
mediciones.

## Calibration Registry, herramientas y razonamiento

Esquema de medición **6**, seis entradas configuradas, cinco mediciones frías y
held-out obligatorio. Registros viejos se conservan incompatibles; rollback
puede volver a su propia evidencia. Se mantienen ocho tareas efectivas, sus
presupuestos y rechazos anteriores. El estudio largo externo no se convierte en
calibración de cinco muestras ni prueba semántica general.

La tarea administrativa de herramientas con verificación independiente de
argumentos/continuación sigue pendiente. Los contratos de historial/herramientas
usan fixtures públicos y nunca ejecutan llamadas propuestas por el modelo.
Los diagnósticos de salida distinguen JSON válido, valores esperados presentes,
igualdad exacta y terminación; encontrar un identificador dentro de prosa no pasa
la prueba estricta. No se modifica globalmente reasoning ni se convierte un
fallo de formato en éxito semántico sin evidencia independiente.

## Checkpoints

Default **0**, límite **256 MiB**, estado solo RAM y separación por credencial,
modelo y configuración conservados. Se instrumenta captura/restauración con
bytes, estado y tiempos incluyendo sincronía nativa. Null/not_attempted no es
coste cero. No se activa política adaptativa sin equivalencia, coste amortizado
y beneficio medidos.

El banco de coste cubre repetición, edición de hechos, otra credencial,
configuración nueva, ampliación/compactación de historial, instrucciones y
herramientas declaradas sin ejecución. Un estado que no cabe conserva el rechazo
y replay seguro. Los resultados y límites se conservan en la tabla siguiente.

| Modelo / presupuesto | Transiciones de calidad | Capturas (ms) | Restauraciones (ms) | Snapshot máximo MiB | Restauración observada |
|---|---|---:|---:|---:|---|
| Inkling / 256 MiB / herramientas dirigido | 4/4; 0 omitidas | 84.90–84.90 | 21.38–21.75 | 227.69 | Sí |
| Inkling / 0 MiB | 11/11; 1 omitidas | no intentado | no intentado | 0.00 | No |
| Inkling / 256 MiB | 11/11; 1 omitidas | 65.91–91.08 | 24.04–38.31 | 227.69 | Sí |
| Qwen3.5 / 256 MiB | 12/12; 0 omitidas | 33.73–54.74 | 15.14–17.95 | 130.31 | Sí |
| Qwen4 / 256 MiB | 12/12; 0 omitidas | 30.23–47.57 | 15.24–22.27 | 125.71 | Sí |


Las filas omitidas originales de Inkling procedían de un error del banco
(`tools` en vez de `tool_calls`); no prueban que el modelo carezca de herramientas.
Se conserva el artefacto y la repetición dirigida de cuatro transiciones usa
la misma credencial al introducir la definición. Pasó y restauró estado.
No se ejecutó ninguna herramienta.

Inkling repetición: HTTP **3110.93 ms** con restauración frente a **5094.03 ms**
con presupuesto cero; otra credencial repetida **3826.79/5561.83 ms** y compactación
**2982.31/7199.77 ms**. Son observaciones de un par de ejecuciones, sin alternancia
aleatoria ni cinco réplicas. Incluyen generación/transporte y no son un ahorro
universal atribuible solo a DMA. El coste de captura/restauración es medido con
sincronía; no sumar tiempos para inventar una amortización general.

Se verificó equivalencia **funcional de identificadores y protocolo**, no igualdad
bit a bit de logits ni una política adaptativa óptima. Las ventanas de coste
son 8192; no extrapolar sus snapshots/tiempos a 98K. Cancelación/timeout con
snapshots activos y presión adicional conservan sus criterios pendientes.
Evidencia: [consolidation115-checkpoints.json](architecture/evidence/consolidation115-checkpoints.json).


## Desktop

Desktop **1.0.10** corrige el gate `calibration_api == 1` que ocultaba API 2/3.
Lee registros anteriores; medir requiere API 3, permisos existentes y scheduler
conocido libre. Reconoce `calibrating`, oculta planes experimentales y deshabilita
operaciones incompatibles. Consultar/cancelar son independientes y el Server
valida permisos. La capacidad se comprueba de nuevo al iniciar.

El botón mide explícitamente `short_chat` con 96 tokens y candidato privado vacío.
No cambia preferencias ni activa flags automáticos. La vista separa el presupuesto
del job del seleccionado para recomendaciones, descuenta calentamiento de las
cinco medidas y muestra held-out, ocupación, recursos y fallback. Ambos hilos,
FA desconocida y costes observados se muestran sin fabricar ceros. Se reemplaza
“máximo validado” por contexto de calibración: asignación no implica calidad de
toda la ventana.

WinUI Release: **0 errores/0 advertencias**. Contrato local **7/7**, más aserciones
de diagnóstico/cola, y cliente de producción contra Server CPU temporal **3/3**:
lector sin mutación, job ocupado sin plan experimental, cancelación y medición
con revisión/preferencias intactas. Perfil, claves y modelo de prueba aislados.
Revisión compilada leída de la DLL **14e89303182150cf7595a440324dacb4bf9e48fb5174f42580a259a202a11bd0**,
coincidente con contrato y manifiesto. La observación Git previa al inicio del
build quedó conservada aparte y no sustituye la revisión embebida.

Instalador generado sin ejecutarlo: **599 archivos** comprobados por tamaño/SHA,
componentes nativos x64, .NET/WinUI/PDFium y licencias incluidos, sin Server,
GGUF ni perfil del usuario. No se hizo QA visual de esta versión; las capturas
históricas no se reutilizan como validación nueva. Quedan pendientes controles
opt-in de seis campos, tarea/presupuesto, búsqueda de candidatos y cobertura
visual/roles/segundo host más amplia. No se duplica el planificador en Desktop.

Evidencia de Desktop: [desktop-1.0.10-delivery.json](../../alfred-desktop/docs/installer-evidence/desktop-1.0.10-delivery.json).

## QA y limitaciones

**21 grupos finales aprobados**, más un intento inicial inválido conservado (22 entradas en el registro de QA). CTest **15/15 CPU y 15/15 CUDA**. Los cuatro contratos nativos con Llama (planificador y motor por backend) pasaron; la identidad en ejecución coincide con fuente y SHA del ejecutable.

| Banco | CPU | CUDA |
|---|---|---|
| Aislamiento administrativo | 8/8 | 8/8 |
| Selección de hilos, preferencias, reinicio e invalidez | PASS | PASS |
| Upgrade/rollback de calibraciones 5→6→5 | PASS | PASS |
| Job activo interrumpido, recuperación por 1.0.14 y generación | PASS | PASS |
| Auto-contexto, caché, recursos, corrupción, caducidad y rollback | 18 casos PASS | 18 casos PASS |
| Seguridad | 18/18 | 18/18 |
| TLS nativo | 36/36 | 36/36 |
| Streaming/credenciales | PASS | PASS |

Administración y uso pasaron. Historial, herramientas sintéticas y SSE de Inkling/Qwen4 pasaron, sin ejecutar herramientas. Estabilidad corta: **31/31 en 300.156 s**, cero caché entre credenciales, working set +5.1 MiB y memoria privada −39.4 MiB entre primera y última muestra. Esta tendencia queda registrada para seguimiento; no prueba ausencia de fugas ni estabilidad prolongada.

La primera invocación con Windows PowerShell fue rechazada por su política de scripts; se usó el pwsh existente sin cambiar políticas. Se corrigió la agregación de una fila del ejecutor sin repetir el banco ya aprobado. La primera transición FA-off/V-Q8 fue rechazada por configuración inválida; la prueba corregida vuelve a F16 antes de variar FA. Estos incidentes y los artefactos originales se conservan.

Evidencia: [consolidation115-qa.json](architecture/evidence/consolidation115-qa.json). Las pruebas de checkpoint y contexto largo tienen su propio alcance y fallos en las secciones correspondientes. No se revalida como nuevo todo el historial de siete familias, clientes o segundo host.

Se conservan los incidentes del ejecutor y la primera combinación inválida
FA-off/V-Q8 del banco de invalidación. Se añadió una transición F16 independiente;
el rechazo nativo original no se elimina ni se llama éxito de carga.
Las pruebas de 8/24 h, MTP, DFlash2 y criterios especulativos siguen
**DEFERRED_BY_USER**, con bancos e instrucciones preservados. No bloquean
instaladores de prueba ni equivalen a estabilidad prolongada validada.

## Estado de las 18 fases

Se conserva íntegro el seguimiento y los pendientes del informe anterior; la
tabla conserva el estado actualizado. Ninguna fase se declara completa por
el número de pruebas ejecutadas.

| Fase | Evidencia y alcance | Pendiente acumulado | Estado |
|---|---|---|---|
| 1 Auditoría/línea base | Revisiones, binarios, hardware, inventario GGUF/hashes, licencia y pin identificados; baselines 1.0.12/1.0.13 preservadas; deltas 1.0.14 y fuente compilada trazables 1.0.15 distingue fuente de comparación y fuente final. | Completar inventario final del segundo host del seguimiento original; la fuente exacta del binario de referencia no se presume disponible | PARTIAL |
| 2 Model Manager/split | Importación/integridad/recuperación histórica de Qwen4; carga/reinicio con shards y candidato nuevo; limpieza por modelo | Cerrar la matriz original de importación/recuperación y actualización, sin mutar pesos del usuario para inventar pruebas | PARTIAL |
| 3 Compatibilidad | Siete familias ejecutables en evidencia histórica y nuevas rutas Auto/calibración para tres arquitecturas | Ampliar tareas por familia; conservar rechazos de código/JSON y límites Llama/Mistral/Gemma | PARTIAL |
| 4 Estabilidad/ciclo | Recargas, alternancia de modelo, reinicio, rollback, corrupción y liberación observada Reserva administrativa, desconexión y recuperación abrupta CPU/CUDA comprobadas. | Presión/alternancia de más familias y recuperación tras OOM físico; 8/24 h DEFERRED_BY_USER, no bloqueantes | PARTIAL |
| 5 Registry | Ocho tareas con fixtures efectivos, presupuesto/versionado, cinco muestras frías + held-out, frente comparable y retención 64 Esquema 6 con seis entradas; estudios largos externos no promocionados. | Herramientas, ocupación progresiva real, programación semántica más amplia y nuevas validaciones independientes | PARTIAL |
| 6 Selección automática | Selección conjunta opt-in de batch/microbatch/KV, fallback, persistencia/invalidez y precedencia manual; origen medido explícito Selección de hilos opt-in verificada en CPU/CUDA; FA sigue unknown. | Más evidencia de hilos, FA, distribución conjunta y Low Memory; más calidad/ocupación por familia antes de políticas globales | PARTIAL |
| 7 Contexto/planificación | Auto-contexto reutilizable, reconstrucción tras restart, reconsideración y gate independiente cerrados para el alcance probado | Mayor cobertura de presión, variantes de hardware y contexto ocupado antes de declarar política óptima | PARTIAL |
| 8 Prefijos/checkpoints | Contratos históricos y ámbitos conservados; persistencia estructural sin KV privado Telemetría nullable y banco de coste/equivalencia funcional; política adaptativa sigue pendiente. | Política adaptativa, edición/compactación y equivalencia/coste de restauración; 256 MiB se conserva | PARTIAL |
| 9 Razonamiento | OpenCode Qwen4 xhigh real reportado, historial y herramientas/SSE acumulados | Otras variantes/familias y presupuestos grandes; no repetir la ruta real ya acreditada | PARTIAL |
| 10 Memoria/rendimiento | Candidatos ahorran fit real sin reducir reserva; carga de pesos y contexto temporizados por separado Comparaciones reales F16/Q8 y u64/u256, con colocación y cómputo observados. | Lifetimes/simultaneidad de copias de expertos y brecha de prefill; requiere fuente de referencia verificable para atribuciones | PARTIAL |
| 11 Diagnóstico | API aditiva de caché, selección medida, fallback, presupuesto, tareas y frente; OpenAPI actualizado API 3, estado calibrating, conflictos CAS y diagnóstico de costes. | Completar matriz diagnóstica por entorno y coste del refresco; valores desconocidos no se fabrican | PARTIAL |
| 12 Catálogo Desktop | Se conserva catálogo/fuentes de 1.0.9; 1.0.10 corrige compatibilidad de calibración y diagnóstico sin duplicar motor | Controles automáticos avanzados, validación visual y catálogo remoto completo según seguimiento | PARTIAL |
| 13 Diagnósticos Desktop | Sin duplicación de políticas; Desktop 1.0.10 reconoce calibración aislada y expone ocupación/costes/FA desconocida | Ampliar controles de tarea/evidencia y cobertura visual por permisos | PARTIAL |
| 14 Keys/seguridad | Permisos existentes para calibrar/cargar, scopes/ACL/cuotas/rotación/TLS conservados y regresiones locales Preferencias privadas por candidato, gate de concurrencia y revisión. | Matriz original completa de roles/entornos y recuperación, separada de pruebas de rendimiento | PARTIAL |
| 15 Acceso privado | HTTPS/macOS previo y OpenCode real con compactación; entorno habitual intacto | Generación/SSE adicional de Studio remoto, no bloqueante para motor | PARTIAL |
| 16 Benchmarks | Candidatos reales comparados, cinco mediciones + held-out; Auto frío/recargas/restart, misses y rechazos retenidos Ocupación nativa superior a 25% Inkling y 50% Qwen4, fixtures independientes. | Más pares fríos independientes, tareas ocupadas y comparación causal de referencia | PARTIAL |
| 17 Estabilidad/interop | Pruebas cortas, credenciales alternadas y continuaciones conservadas Regresiones CPU/CUDA; estabilidad prolongada sigue aplazada. | Alternancia/errores y clientes restantes; 8/24 h y especulación DEFERRED_BY_USER | PARTIAL |
| 18 Documentación/cierre | README, arquitectura, relevo, evidencia, versión e instalador actualizados README, OpenAPI, informe, evidencia, relevo y entrega 1.0.15. | Cierre convencional de pendientes enumerados; no se exige ejecutar ahora lo aplazado | PARTIAL |

## Commits e instaladores

`34339c2`: aislamiento administrativo y versión 1.0.15; binario de referencia para
las primeras comparaciones largas. `25a3ccc`: seis campos, identidad de entorno,
telemetría de checkpoints y bancos; fuente compilada final. Commits posteriores
de pruebas/documentación no implican recompilación. Cambian `alfred-server` y `alfred-desktop`;
CLI y Unsloth se conservan sin modificaciones. Sin push ni instalación.

| Repo / commit | Responsabilidad |
|---|---|
| Server `34339c2` | Aislamiento de candidatos y versión 1.0.15; fuente de referencia larga |
| Server `25a3ccc` | Hilos, identidad nativa y costes; fuente compilada final |
| Server `9a1567e` | Contratos dirigidos, rollback activo y reanudación de held-out; sin recompilar motor |
| Server `10158f3` | Informe, README, arquitectura, relevo, OpenAPI y evidencia; HEAD de empaquetado |
| Desktop `296fced` | API de calibración, estado ocupado, alcance y versión 1.0.10 |
| Desktop `5787d2b` | Comprobación de capacidades y contrato nativo aislado |
| Desktop `22d73c9` | Separación de presupuesto del job/selección y contador correcto |
| Desktop `41bd9bf` | Identidad del modelo de prueba |
| Desktop `14e8930` | Etiqueta de asignación sin implicar calidad; fuente compilada de Desktop |

Los commits de documentación/entrega posteriores conservan evidencia y no recompilan los ejecutables.

| Artefacto | Ruta / identidad |
|---|---|
| Fuente compilada Server | `25a3ccc388534a6ad2a539006fb1a7b24ed2dbabd32ea082294ae1b89d3f6842` |
| HEAD de empaquetado Server | `10158f3712ee114b5cefa03147b4b69ae923a791137f29c16d6fadf0179f14b5` (documentación/pruebas posteriores; sin recompilar) |
| CPU 1.0.15 | `out/consolidation115-final-cpu/alfred-server.exe` |
| SHA CPU | `e39fa1303bf9ccd4024f0018f74e89abd00715145d261d7712c7432d851ec181` |
| CUDA 1.0.15 | `out/consolidation115-final-cuda/alfred-server.exe` |
| SHA CUDA | `41998e2e3b1ef3313d9c8b0eebb651ba522b9b0ec9332c234c45823cdfe7e6ae` |
| Instalador Server CUDA 120a | [Alfred-Server-v1.0.15-win-x64-cuda-sm120a-setup.exe](../out/installers/20261215-151451-04c56a/Alfred-Server-v1.0.15-win-x64-cuda-sm120a-setup.exe) |
| SHA instalador Server | `682a809fd45c1daa5ca9181d9e5b1c5a61d23194c90a3f0d9901326d9377aab5` |
| Fuente compilada Desktop 1.0.10 | `14e89303182150cf7595a440324dacb4bf9e48fb5174f42580a259a202a11bd0` |
| SHA DLL Desktop | `89649057a8cedaccd9691dd670e3f28355acd7d7c541f14b3834e0e182e9a277` |
| SHA apphost Desktop | `426d478385b9dd363c176eb737a1451bcce529e89dfec52494c7199d300132d1` |
| Instalador Desktop | [Alfred-Desktop-v1.0.10-win-x64-setup.exe](../../alfred-desktop/out/installers/20261215-150312-9c50aa/Alfred-Desktop-v1.0.10-win-x64-setup.exe) |
| SHA instalador Desktop | `2be633514743c238d97112426dc7d294df839e59adc7251973640d0b6c28bb61` |

Server: **43 archivos** verificados por tamaño/SHA y sin extras, dependencias
CUDA/VC y licencias (incluido OpenSSL) presentes, sin GGUF ni perfil. El ejecutable
empaquetado es idéntico al probado. **Inferencia real desde payload y tras
reiniciar aprobadas**: cuatro casos de carga/caché y dos respuestas correctas,
con asignación GPU verificada en todos los casos. PATH limitado a paquete+Windows,
sin depender del toolkit CUDA en PATH. Versión, backend, pin, fuente y SHA
consultados en ejecución coinciden.

Desktop: **599 archivos** íntegros; DLL y apphost coinciden con el build, fuente
embebida/contrato/manifiesto `14e8930`, componentes
nativos x64, .NET/WinUI/PDFium/VC y licencias presentes, sin backend ni pesos.
No se ejecutó el instalador ni se lanzó la UI habitual. Su QA visual permanece
pendiente; el contrato HTTP utiliza los servicios de producción en perfil temporal.

Manifiestos curados: [Server](architecture/evidence/release115-delivery.json) y
[Desktop](../../alfred-desktop/docs/installer-evidence/desktop-1.0.10-delivery.json).
Ambos instaladores **no instalados**. Sin push ni despliegue.

Rollback Server: conservar `out/joint114-release-cuda/alfred-server.exe` SHA
`db4a4d00520a6c532e82e26d793baa978ec3259951fe271283cbdb189a274564` y CPU
`db731eb1f14d0e397549824bf86ceb8c2485a37f0b40340f5cb6a8549635f691`.
Upgrade/rollback y recuperación de jobs ya se probaron con la misma base temporal
y clave: **no restaurar bases antiguas de credenciales** para revertir recursos.
Los registros incompatibles se conservan stale y deben volver a medirse para
otra identidad. La entrega no declara estabilidad prolongada ni cierre de fases.


## Continuación concreta

1. Usar el binario final y su identidad, conservar 1.0.14 para rollback. No
   restaurar bases antiguas de claves al revertir recursos. Revisar evidencia de
   fallos antes de repetir bancos; no mezclar fuente 34339c2 con la final.
2. Completar serie Inkling 98K/95% dentro del mismo proceso y Qwen4 96K/128K a 90/95%, sin quitar reserva ni bajar
   contexto; después completar cinco muestras y held-outs de más tareas para
   candidatos realmente promocionables. Mantener las variantes lentas y rechazos.
3. Ampliar Qwen3.5/GPT-OSS más allá de 32K/75%, réplicas/esfuerzos y tareas
   de herramientas con argumentos semánticos, sin ejecución; cubrir Gemma/Mistral
   y sus límites previos. No repetir OpenCode xhigh real ya acreditado sin regresión.
4. Investigar FA observable, Low Memory, colocación, presión y lifetimes de
   expertos con fuente de referencia/profiler verificables; no actualizar runtime
   masivamente ni adoptar umbrales globales por un benchmark.
5. Completar amortización/equivalencia de checkpoints y política adaptativa antes
   de cambiar default o cap. Ampliar controles/QA visual de Desktop y clientes/roles/segundo host
   pendientes. Reanudar 8/24 h y especulación solo en consolidación final según
   instrucción del usuario.

## Reproducción

Una inferencia a la vez, sin compilación/empaquetado simultáneo, estado temporal
y salida nueva. No apuntar la búsqueda al perfil habitual. Los modelos existentes
se leen sin modificarlos ni descargarlos.

```powershell
$m = 'C:/Users/adal_/AppData/Local/AlfredServer/models'
$s = 'out/consolidation115-final-cuda/alfred-server.exe'
$i = Join-Path $m 'Inkling-2-Mini-UD-IQ1_S.gguf'
$q = (Get-ChildItem $m -Recurse -Filter 'Qwen4*00001*.gguf').FullName
$l = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
python tests/long_context_consolidation.py $s $q out/new-long.json --context 131072 --fill .75 --ubatch 256 --cache-k q8_0 --cache-v q8_0 --samples 1 --held-out --seconds 1200
python tests/calibration_isolation_contract.py $s $l out/new-isolation.json
python tests/checkpoint_cost_contract.py $s $i out/new-checkpoint.json --checkpoint-mib 256
python tests/joint_calibration_contract.py $s $l out/new-threads.json --tasks short_chat --budgets 96 --search
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 300 --interval 10 --output out/new-short.json
# DEFERRED_BY_USER, conservar; no ejecutar ahora:
# python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 28800 --interval 30 --output out/new-8h.json
# python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 86400 --interval 30 --output out/new-24h.json
```
