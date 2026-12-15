# Recursos automáticos · 14 de diciembre de 2026 · Server 1.0.13

## Resumen ejecutivo

Se continúa desde 1.0.12 (`5eeed14`, binario de producción `f3dee7a`) con Server 1.0.13 y Desktop 1.0.9 sin cambios. Plan Cache ya cubre Auto-contexto, sobrevive a reinicios mediante metadatos reconstruibles y no usa buckets de memoria libre como identidad. Calibration Registry incorpora cuatro tipos de fixture, cinco muestras medidas y una validación separada, con selección pertinente por tarea y rechazo de calidad sin promoción. La selección sigue siendo de contexto medido compatible: no se anuncia afinado conjunto de KV/batch/hilos ni un óptimo global.

Alcance global `PARTIAL`. Se mantienen las 18 fases y sus criterios; no se usa el porcentaje externo como aceptación. Un agente, commits locales, sin push ni instalación. Sin cambios en GGUF, API Keys reales, red, certificados o firewall. Estado y puertos de prueba aislados. Runtime fijado `1579b02545274244eb159d204218d8dfab37baf0`; backend CUDA 120a, RTX 5070/12 GB, driver 621.01, CPU i5-14400F/16 hilos y RAM total 34125283328 bytes. Unsloth está en `c7e65d0455`, distinto del HEAD histórico; se mantiene de solo lectura y no se atribuye a ese checkout el binario histórico 963971fd8.

`MTP`, `DFlash2`, decodificación especulativa avanzada/modelos auxiliares/cabezales/profundidad y estabilidad de **8/24 horas** siguen `DEFERRED_BY_USER`. No se ejecutaron pruebas de varias horas. Los bancos e instrucciones se conservan para consolidación final; su aplazamiento no bloquea este trabajo ni los instaladores y no demuestra estabilidad prolongada.

## Plan Cache

Implementación y contrato en [Resource Planner](architecture/RESOURCE_PLANNER.md). La estimación GET, historial de capacidad, candidato de colocación, calibración y asignación real siguen siendo entidades distintas. Ocho candidatos en memoria; un documento `placement-candidates-v2` por modelo, con esquema/checksum y actualización SQLite atómica. No cambia el esquema de la base administrativa. Los candidatos no contienen direcciones, punteros, buffers, handles, tokens, conversaciones ni checkpoints.

Se reconstruyen contexto, capas, split y patrones por nombres de buffer del backend actual. Los sentinelas nativos de offload completo `-1/-2` se conservan. La identidad incluye hashes agregados de todos los shards del registro, revisión, plantilla/arquitectura/cuantización, ejecutable/runtime, hardware/controlador/totales, perfil, recursos y evidencia de calibración. Las rutas/tamaños/fechas complementan la validación del registro. Una consulta de contexto efímero no puede convertirse en una selección Auto.

Antes de cada hit se vuelve a medir el grafo `no_alloc` y a comprobar RAM/VRAM y reserva. La asignación real verifica contexto/buffers; no se presenta el candidato como capacidad garantizada ni calidad validada. Los recursos son condiciones dinámicas: sin buckets de identidad, una caída puede rechazar un candidato y activar el fitter. Auto reconsidera el ajuste tras 900 s sin refrescar la edad al acertar, ante un aumento de al menos 256 MiB de GPU o 1 GiB de RAM, o al cambiar preferencias/evidencia. Se mantiene el margen configurado; no hay bucles ilimitados ni cambio implícito a CPU total. Un fallo de asignación elimina el candidato. Metadatos corruptos o incompatibles y fallos de almacenamiento producen fallback seguro.

Se exponen fuente/edad/rechazo/razón, `lookup_ms` y `validation_ms`, contadores y tiempos del fitter/medición, planificación total, llamada de carga de pesos y creación/asignación del contexto. Los dos nuevos intervalos `model_weights_load_ms` y `context_allocation_ms` no convierten mmap en residencia física ni suman un pico de GPU. HTTP mide además disponibilidad desde el cliente.

### Persistencia y rollback

No hay migración de esquema SQLite ni copia de credenciales. 1.0.12 ignora el namespace nuevo y las calibraciones de esquema 4 para selección, y vuelve al ajuste completo cuando corresponde. La prueba de rollback usa exclusivamente bases temporales y los ejecutables 1.0.12 preservados. Nunca restaurar una base antigua de autenticación para revertir un candidato de recursos. Borrar un modelo elimina su candidato; la retención es un documento por modelo registrado y ocho entradas en memoria.

## Optimización de Inkling y brecha de prefill

No se modifica el runtime ni se promociona globalmente `GGML_OP_OFFLOAD_MIN_BATCH=96`. Las series 1.0.12 de 96/64 (mediana corta decode 60.22 t/s, prefill 225.83 t/s; 25 % ocupado 2/2) permanecen experimentales y se conservan en [el informe previo](CONTINUATION_1214_RESOURCE_OPTIMIZATION.md). La referencia 963971fd8 usó otro runtime/compilador/colocación, y la disponibilidad de su fuente exacta sigue sin acreditarse. No se declara una nueva comparación A/B ni paridad.

La transferencia de expertos y entradas grandes del scheduler está identificada; la simultaneidad/lifetimes/reutilización exacta de copias y el cierre causal de la diferencia de prefill continúan abiertos. La persistencia y el registro por tareas podían desarrollarse independientemente y recibieron prioridad; no se sustituyó la revisión integrada ni se copió código AGPL. Las calibraciones nuevas a ventanas menores, con salidas cortas y política nativa de offload, no se mezclan con el benchmark 98K/208 tokens.

## Calibration Registry

[Contrato y metodología](architecture/MODEL_CONFIGURATIONS.md). Esquema de medición 4, con `short_chat`, `document_retrieval`, `code` y `structured_output`. El fixture de código recupera un literal de C++, no mide compilación ni programación general; el documento tiene 32 líneas sintéticas, no una ocupación alta. JSON usa esquema estricto plano. Long chat, herramientas, razonamiento e inferencia a alta ocupación no se anuncian como calibraciones implementadas.

Una ejecución mide cinco solicitudes con prefijo frío tras un calentamiento y valida otra entrada separada. Semilla 42/temperatura 0 explícitas; los demás samplers se resuelven por la precedencia existente. El éxito exige valor/formato exacto, terminación normal, cero reutilización, asignación verificada y tiempos medibles. La validación de salida estructurada compara objetos parseados. Se guardan fixture/ocupación/budget, calidad, métricas, colocación, contexto y entorno, nunca cuerpos, respuesta ni razonamiento. Los checks booleanos de calidad y la etapa explican fallos sin guardar contenido.

Se retienen 64 registros por modelo. La dominancia se compara dentro de una misma tarea; la expulsión evita perder su único representante cuando existen alternativas. Los registros legacy de esquema 3 mantienen su alcance anterior de short chat. Cancelar, fallar la validación o cambiar recursos no transforma una muestra en recomendación ni elimina la última calibración verificada.

## Automatic Profile Selection

`calibration_workload` es una preferencia administrativa; no clasifica cada mensaje ni recarga para perseguir latencias. La vista del registro selecciona mediciones compatibles de la tarea: recuperación documental por TTFT, Performance por decode en otras tareas y Auto por latencia con desempate de decode. Long Context prioriza contexto en la vista del registro, pero el loader conserva su política nativa/memoria; no confunde un fixture corto con validación completa de ventana.

Precedencia: límites/capacidades, valores explícitos, perfil, calibración compatible, colocación revalidada y fitter. Performance utiliza el contexto medido compatible; Auto lo considera cuando no es menor que su candidato fresco, conservando una ventana mayor viable en lugar de reducirla por velocidad de un fixture corto. `calibration_evidence` informa huella del registro, tarea, fixture y alcance; `calibration_candidate.selected` indica si se seleccionó ese contexto. KV, batch, microbatch, hilos, Flash Attention y offload explícitos siguen sin modificarse silenciosamente. Su selección conjunta sigue pendiente de evidencia y no está cerrada con esta entrega.

## Contexto largo

La evidencia acumulada de Qwen4 98K/128K al 50 % y de Inkling 98K al 25 % sigue siendo válida para aquellos binarios, tareas y colocaciones, no una validación nueva de 1.0.13 a ventana completa. En esta intervención Auto se contrasta en ventanas acotadas hasta 16K, incluyendo Qwen4 dividido, para aislar planificación/persistencia. Son asignaciones y validación del fixture específico, no certificación de contexto largo.

Pendientes: Inkling 50/75/90/95 %, Qwen4 75/90/95 % y otras tareas, Qwen3.5 largo y GPT-OSS con formato/presupuesto/caché controlados. No se repite una matriz histórica completa cuyo código de generación no cambió. Llama/Mistral/Gemma conservan sus limitaciones conocidas; sus anomalías no se declaran corregidas.

## Prefix caching

Se conserva la coincidencia sobre tokens de la plantilla efectiva, ámbitos por credencial/modelo, fallback y límite de checkpoints de 256 MiB. Ningún candidato de disco contiene estados KV ni conversaciones. No se habilitan checkpoints adaptativos ni se afirma equivalencia numérica/restauración nueva: esa política sigue pendiente. Las regresiones verifican aislamiento y continuaciones del motor existente.

## QA y resultados desfavorables

Los resultados de la compilación de entrega se incorporan en la evidencia final. Se preservan los ensayos de integración previos como tales, sin atribuirlos al hash final. Fallos relevantes encontrados: el decoder inicial rechazaba los sentinelas nativos negativos de offload completo (corregido); el banco dejó conexiones SQLite abiertas al intentar limpiar temporales de Windows (corregido); exigir hit en toda recarga ignoraba la reconsideración legítima por memoria (el banco ahora conserva esos misses y exige al menos una asignación con hit real).

Un fixture inicial de validación short-chat produjo respuesta genérica del modelo en vez del token exacto y fue rechazado sin guardar un registro nuevo. Se conservó como fallo; la versión de fixture entregada delimita la extracción con tags e instrucciones explícitas. Un prompt distinto aprobado no acredita el anterior. Otros rechazos de tareas de código/JSON se conservan por familia y no se promocionan por obtener HTTP satisfactorio. Qwen4 no cabe en Performance con offload completo en este equipo: sus calibraciones se ejecutan en Auto con colocación parcial; no se altera la política para forzar su carga.

OpenCode/macOS Qwen4 xhigh con razonamiento/herramientas/compactación sigue acreditado por el reporte del usuario, no por ejecución remota nuestra. No se pidió repetirlo. Métricas de OpenCode, compactación, escritura y Studio remoto adicional siguen pendientes no bloqueantes. No se cambiaron permisos ni límites para ocultar incompatibilidades.

## Commits

- `db970a4`: Auto/persistencia reconstruible, tareas y selección inicial; versión 1.0.13.
- `2c0d467`: sentinelas nativos, validación separada y bancos de restart/corrupción/rollback.
- `8122a09`: tiempos de carga, checks de calidad y contratos; fuente de producción compilada.
- `556152e`: prueba de corrupción dirigida al modelo seleccionado durante alternancia; no modifica producción.

Las salidas de entrega son `out/automatic113-release-{cpu,cuda}`. Las salidas `automatic113` y `automatic113-final` son intermedias y no deben instalarse. El HEAD de un banco/documento no sustituye la revisión compilada ni el hash del ejecutable.

## Instaladores

Se generará y verificará el instalador con los scripts existentes, sin instalarlo. El README corrige la referencia obsoleta de empaquetado 1.0.11. La evidencia de entrega separa versión, backend, 120a, fuente/binarios, dependencias/licencias y manifiesto/hashes.

## Continuación

Consolidar primero los resultados de Auto/reinicio bajo variaciones reales sin aumentar artificialmente hit rate. Ampliar tareas/ocupación y validación independiente en Registry antes de afinar conjuntamente KV/batch/hilos/Flash Attention. Completar investigación causal de transferencias/prefill sin bloquear esa automatización; después subir ocupación de Inkling/Qwen4 y retomar Qwen3.5/GPT-OSS. Diseñar checkpoints adaptativos bajo 256 MiB solo después de medir creación/restauración y equivalencia. Conservar 8/24 horas y especulación aplazadas hasta consolidación final.

## Estado de las 18 fases

Se revisó el alcance original y el seguimiento acumulado (incluido el plan anterior de once fases, que no sustituye esta tabla de dieciocho). El estado anterior era `PARTIAL` en todas. Se cierran los criterios concretos acreditados abajo, pero no se equipara una implementación con el cierre de todos los criterios de una fase. No se inventan porcentajes. Ninguna de las filas se mantiene abierta únicamente por las 8/24 horas aplazadas; los pendientes descritos son convencionales.

| Fase | Criterio original / evidencia acumulada y nueva satisfecha | Pendiente, dependencia y siguiente acción | Estado actual |
|---|---|---|---|
| 1 Auditoría/línea base | Revisiones, binarios, hardware, inventario GGUF/hashes, licencia y pin identificados; baseline 1.0.12 preservada y delta 1.0.13 trazable | Completar inventario final del segundo host del seguimiento original; la fuente exacta del binario de referencia no se presume disponible | PARTIAL |
| 2 Model Manager/split | Importación/integridad/recuperación histórica de Qwen4; carga/reinicio con shards y candidato nuevo; limpieza por modelo | Cerrar la matriz original de importación/recuperación y actualización, sin mutar pesos del usuario para inventar pruebas | PARTIAL |
| 3 Compatibilidad | Siete familias ejecutables en evidencia histórica y nuevas rutas Auto/calibración para tres arquitecturas | Ampliar tareas por familia; conservar rechazos de código/JSON y límites Llama/Mistral/Gemma | PARTIAL |
| 4 Estabilidad/ciclo | Recargas, alternancia de modelo, reinicio, rollback, corrupción y liberación observada | Presión/alternancia de más familias y recuperación tras OOM físico; 8/24 h DEFERRED_BY_USER, no bloqueantes | PARTIAL |
| 5 Registry | Cuatro tareas, métricas/ocupación/fixture, validación separada, retención 64, persistencia y rechazo sin promoción | Añadir tareas largas/herramientas/razonamiento, cobertura del frente por ocupación y más validaciones independientes | PARTIAL |
| 6 Selección automática | Selección por objetivo/tarea y contexto compatible, evidencia explicable, preferencias preservadas | Afinado conjunto de KV/batch/hilos/FA sustentado en calidad; depende de ampliar 5 y 16 | PARTIAL |
| 7 Contexto/planificación | Auto-contexto reutilizable, reconstrucción tras restart, reconsideración y gate independiente cerrados para el alcance probado | Mayor cobertura de presión, variantes de hardware y contexto ocupado antes de declarar política óptima | PARTIAL |
| 8 Prefijos/checkpoints | Contratos históricos y ámbitos conservados; persistencia estructural sin KV privado | Política adaptativa, edición/compactación y equivalencia/coste de restauración; 256 MiB se conserva | PARTIAL |
| 9 Razonamiento | OpenCode Qwen4 xhigh real reportado, historial y herramientas/SSE acumulados | Otras variantes/familias y presupuestos grandes; no repetir la ruta real ya acreditada | PARTIAL |
| 10 Memoria/rendimiento | Candidatos ahorran fit real sin reducir reserva; carga de pesos y contexto temporizados por separado | Lifetimes/simultaneidad de copias de expertos y brecha de prefill; requiere fuente de referencia verificable para atribuciones | PARTIAL |
| 11 Diagnóstico | API aditiva de caché/edad/lookup/revalidación/carga y evidencia de calibración, OpenAPI actualizado | Completar matriz diagnóstica por entorno y coste del refresco; valores desconocidos no se fabrican | PARTIAL |
| 12 Catálogo Desktop | Desktop 1.0.9 preserva fuentes/contextos y no duplica el motor; contrato nuevo aditivo | Representación visual y catálogo remoto completo según seguimiento; no fueron necesarios cambios de UI | PARTIAL |
| 13 Diagnósticos Desktop | Sin controles experimentales ni duplicación de políticas | Evaluar visualización de tarea/evidencia por permisos cuando se incorpore UI | PARTIAL |
| 14 Keys/seguridad | Permisos existentes para calibrar/cargar, scopes/ACL/cuotas/rotación/TLS conservados y regresiones locales | Matriz original completa de roles/entornos y recuperación, separada de pruebas de rendimiento | PARTIAL |
| 15 Acceso privado | HTTPS/macOS previo y OpenCode real con compactación; entorno habitual intacto | Generación/SSE adicional de Studio remoto, no bloqueante para motor | PARTIAL |
| 16 Benchmarks | Cargas frías/repetidas/restart reales, cinco recargas por banco, calidad independiente y misses retenidos | Más pares fríos independientes, tareas ocupadas y comparación causal de referencia | PARTIAL |
| 17 Estabilidad/interop | Pruebas cortas, credenciales alternadas y continuaciones conservadas | Alternancia/errores y clientes restantes; 8/24 h y especulación DEFERRED_BY_USER | PARTIAL |
| 18 Documentación/cierre | README, arquitectura, relevo, evidencia, versión e instalador actualizados | Cierre convencional de pendientes enumerados; no se exige ejecutar ahora lo aplazado | PARTIAL |

Los criterios Auto-contexto/persistencia/revalidación y representación inicial por tareas quedan implementados y verificados dentro de estas fases. No se marcan las fases completas mientras sigan pendientes los criterios convencionales indicados, y no se anuncian las pruebas aplazadas como superadas.

## Resultados de carga real de la entrega

Contexto automático con techo administrativo inicial 16384, F16, batch 512/microbatch 64, perfil Auto y reserva predeterminada 1 GiB. Cada banco tiene una carga sin candidato, una carga de calentamiento con inferencia, cinco recargas y otra inferencia tras reiniciar. Frío significa sin candidato/historial en ese proceso/base, no disco ni caché OS necesariamente fríos. Las estadísticas de recarga incluyen todos los misses. No son cinco pares independientes de procesos fríos.

| Familia/backend | Plan frío ms | Cinco recargas: mediana ms (mín–máx) | Hits/5 | Plan tras restart ms |
|---|---:|---:|---:|---:|
| Llama CUDA | 1356.88 | 312.58 (283.40–335.08) | 5 | 303.85 |
| Llama CPU | 912.13 | 234.72 (223.39–261.88) | 5 | 231.33 |
| Inkling CUDA | 2205.32 | 558.63 (483.15–598.26) | 5 | 511.28 |
| Qwen4 CUDA | 19838.83 | 424.46 (367.19–25104.04) | 3 | 437.28 |

Todos los restart usaron fuente `persistent`, cero llamadas al fitter y una medida independiente antes de asignar. Las ocho verificaciones de recuperación JSON de estos bancos (antes/después de restart, cuatro bancos) pasaron. Llama GPU cerró 19 casos con alternancia Llama/Inkling; CPU 18 casos; Inkling y Qwen4 ocho casos cada uno. Perfil/batch/microbatch/KV/contexto/límite/corrupción/checksum/candidato caducado y rollback se contrastaron en el banco extendido de Llama CPU/CUDA. No se alteraron modelos GGUF para fabricar una actualización; su invalidación está cubierta por revisión/hash y pruebas históricas de registro.

Qwen4 conservó **dos rechazos de memoria actual** con ajuste completo: 20543.87 y 25104.04 ms. Sus cinco recargas fueron 20543.87/25104.04/424.46/367.19/383.72 ms; media 9364.65 ms, muy distinta de la mediana. No excluir esos casos ni prometer 98 % en toda carga. La identidad dejó de invalidar por buckets, pero la puerta real de recursos sigue pudiendo rechazar un candidato. No se redujo la reserva para mejorar hit rate.

El host es compartido y la memoria disponible varía; el empaquetado coincidió con parte del banco de Qwen4. No hubo otro benchmark de inferencia concurrente, pero esa condición impide tratar los tiempos como una comparación causal de recursos constantes. Los contadores y la revalidación prueban qué trabajo se evitó; la mejora porcentual sigue siendo orientativa. `client_load_ms` mide endpoint de carga, no el arranque/importación total de Server.

### Recursos tras descargar

Después del primer fixture hubo un incremento de memoria privada: Llama de unos 745 a 862 MiB e Inkling de 798 a 1382 MiB. Coincide con la primera generación; no se atribuye causalmente a una fuga ni se oculta. Las cinco recargas posteriores quedaron aproximadamente en 862–864 MiB y 1384–1388 MiB respectivamente. Qwen4 osciló entre 1369 y 1440 MiB, incluyendo refits; después del restart 1364 MiB. La VRAM global libre tras descargar varió en este host compartido (Qwen4 9036–9320 MiB); no se atribuye íntegramente al proceso. No son picos físicos ni evidencia de estabilidad prolongada.

## Resultados por tarea y selección

| Modelo/perfil del banco | Fixtures aceptados (5 medidos + held-out + warmup cada uno) | Rechazados sin promoción | Contexto al seleccionar Auto/Performance |
|---|---|---|---|
| Llama / Performance | short_chat, document_retrieval, structured_output | code | 8192 medido |
| Inkling / Performance | short_chat, document_retrieval, code | structured_output | 8192 medido |
| Qwen4 / Auto | Las cuatro tareas | Ninguno en esta serie | 16384 actual mayor que el registro de 8192 |

Diez calibraciones aceptadas: 50 muestras medidas, diez validaciones separadas y diez calentamientos. Los dos rechazos comenzaron en warmup, conservaron los registros previos y no fueron seleccionados; los bancos verificaron ese comportamiento y la invalidez tras cambiar hilos. Las cuatro tareas y la selección sobrevivieron al restart dentro de su alcance aceptado por familia. Qwen4 Auto conservó el contexto actual mayor, con evidencia de calibración expuesta como candidato; no se presenta esa asignación de 16384 como una ventana completa validada por el fixture de 8192.

Los rechazos tienen inferencia exitosa pero terminación no normal bajo presupuesto 96: Llama contenía el identificador esperado pero no salida exacta; Inkling no produjo un objeto JSON válido completo. No basta para atribuirlos a integración, parser o calidad general del modelo. Se conservan checks booleanos y etapas, no respuestas. Las investigaciones de presupuesto/formato/controles son una continuación explícita antes de recomendar esas tareas.

## QA final y entrega verificada

- CTest **14/14 CPU** y **14/14 CUDA** con los binarios de entrega.
- Los ocho bancos de Auto/calibración terminaron con código 0. GPU Llama **19 casos**, CPU **18**, Inkling **8**, Qwen4 **8**; validación/selección/restart/invalidez de tareas en los tres modelos, con rechazos retenidos y contrato legacy de calibración aprobado.
- Matriz dirigida **13/13 bancos**: historial/herramientas SSE Qwen4 e Inkling; seguridad **18/18 por backend**; administración; uso/cuotas; streaming/rotación en CPU/CUDA; calibración/persistencia/cancelación; TLS **36/36 por backend**; descubrimiento de siete modelos y cuatro estados; estabilidad corta.
- Estabilidad CUDA **31/31 en 300.203 s**, credenciales alternadas y cero reutilización entre ellas. No valida 8/24 horas.
- Contratos nativos de Resource Planner y del motor/prefijos/errores/cancelación **CPU y CUDA**, todos con código 0.
- Inferencia real desde el **payload empaquetado**, con carga fría, recarga y generación antes/después de restart: **PASS**, sin ejecutar el instalador ni modificar la instalación habitual.

Un diagnóstico adicional aislado reprodujo los rechazos de Llama/code e Inkling/structured_output: ambos terminaron en **`token_limit`, 96 tokens generados**, prefijo reutilizado 0, con HTTP de calibración 422. Eso identifica agotamiento del presupuesto del fixture y falta de terminación normal; no demuestra un defecto global de parser/modelo. No se aumentó el límite para convertirlos artificialmente en calibraciones válidas. Los contadores de uso registran trabajo de inferencia completado aunque el verificador posterior rechace su calidad; las cuotas se mantienen.

La evidencia curada está en [automatic-resources-1214.json](architecture/evidence/automatic-resources-1214.json); las condiciones, dispersión, misses y rechazos son parte del resultado. No contiene conversaciones, respuestas completas, razonamiento ni credenciales. El manifiesto está en [release113-delivery.json](architecture/evidence/release113-delivery.json).

| Artefacto | Ruta / identidad |
|---|---|
| Fuente compilada | `8122a094c38749ac4c9ed709328c3eb304d76b34d139500ae144d479b85e5ac8` |
| CUDA | `out/automatic113-release-cuda/alfred-server.exe` · SHA256 `370d0e5497e053be7b3457bd4d3e4777a71b99f894b354f59bf1fe7ee33e0e79` |
| CPU | `out/automatic113-release-cpu/alfred-server.exe` · SHA256 `08646e9cd4ec8edd2039d978b9e6b93a220fdd6272ec6d48b3bd798b207debb3` |
| Instalador | `out/installers/20261214-203522-f3ec5e/Alfred-Server-v1.0.13-win-x64-cuda-sm120a-setup.exe` |
| Hash instalador | `637c2dea2180fda8214a37c44d7106e90fee674776ce967bf1f48505a134b44b` |
| HEAD de empaquetado | `556152eb40b337936ba56242b891d62b0cc3379f776298d50d3249586c680418` · después de la fuente compilada solo cambia una prueba |

Los **43 archivos** del payload coinciden con el manifiesto en tamaño/hash, incluido el ejecutable idéntico al probado. Dependencias VC/CUDA y licencias (incluida OpenSSL) incluidas, sin GGUF. `system/status` de ambos bancos SSE confirmó versión **1.0.13**, hash y fuente compilada. Los cambios posteriores de documentación/prueba no se presentan como nueva fuente binaria. No hubo instalación ni push.

### Reproducción

Los bancos siempre crean estado, claves y puertos de prueba temporales; no apuntarlos a los datos habituales. Usar rutas de salida nuevas. El diagnóstico de rendimiento comparte host: conservar snapshots y todos los misses.

```powershell
$m = 'C:/Users/adal_/AppData/Local/AlfredServer/models'
$s = 'out/automatic113-release-cuda/alfred-server.exe'
$l = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
$i = Join-Path $m 'Inkling-2-Mini-UD-IQ1_S.gguf'
$q = (Get-ChildItem $m -Recurse -Filter 'Qwen4*00001*.gguf').FullName
python tests/automatic_resources_contract.py $s $l out/re-auto-llama.json --extended --other-model $i --rollback out/resource112-final-cuda/alfred-server.exe
python tests/automatic_resources_contract.py $s $q out/re-auto-qwen4.json
python tests/calibration_workloads_contract.py $s $q out/re-workloads-qwen4.json --profile auto
python tests/calibration_workloads_contract.py $s $l out/re-workloads-llama.json
ctest --test-dir cmake-build-local-cpu -C Release --output-on-failure
ctest --test-dir cmake-build-server-cuda -C Release --output-on-failure
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 300 --interval 10 --output out/re-short113.json
# DEFERRED_BY_USER: conservar para consolidación final; no ejecutar ahora:
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 28800 --interval 30 --output out/re-8h113.json
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 86400 --interval 30 --output out/re-24h113.json
```
