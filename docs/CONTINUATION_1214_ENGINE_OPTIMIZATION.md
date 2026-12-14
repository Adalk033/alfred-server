# 14 de diciembre de 2026 · Server 1.0.11 · PARTIAL

Continuación de [Interop](CONTINUATION_1214_INTEROP.md). Se conserva el plan de 18 fases y sus criterios. No se interpreta el porcentaje orientativo como aceptación. MTP, DFlash2 y optimización especulativa siguen `DEFERRED_BY_USER`.

## Resumen ejecutivo y alcance

Se corrigió el defecto interno que rechazaba el razonamiento que el propio servidor devuelve. Se amplió la validación de plantillas, el ciclo de herramientas, el ensamblado SSE y el diagnóstico sin contenido. Se avanzó en Inkling con barridas de microlotes/contexto y un experimento que aísla la reserva de cómputo asociada al offload de operaciones sobre pesos host. No se declara terminada la optimización convencional ni la integración real de OpenCode.

Solo se modificó Server. Desktop 1.0.9 (`69083dd`), CLI (`90ff163`) y Unsloth (`40163fb94c`) permanecen intactos. No se hicieron push, instalaciones, descargas de pesos ni cambios en credenciales, certificados, firewall o red habituales. Las pruebas usan loopback y perfiles/bases/credenciales temporales. Unsloth se consultó en modo lectura; no se copió implementación AGPL al producto.

## Línea base y entorno

Server partió limpio de `930b38c`, posterior a la corrección del planificador `829086a`, versión 1.0.10. Runtime integrado: `1579b02545274244eb159d204218d8dfab37baf0`. Windows x64, i5-14400F, 34.125.283.328 bytes de RAM física, RTX 5070 de 12.227 MiB, controlador 621.01, CUDA 13.5.37, arquitectura 120a, MSVC 19.52.37032, CMake 4.2.3 y .NET 11.0.101. La disponibilidad de VRAM varía y se registra por prueba; no se equipara con el total físico. Las consultas CIM inicialmente no estaban disponibles en sandbox; se verificaron fuera de él.

El runtime local de referencia de Unsloth declara 1.1.1-dev, build 13146, commit `963971fd8`, MSVC 19.44.35230. No es el runtime integrado y sus resultados no permiten atribuir diferencias a una sola modificación. Las cifras históricas de 131072 obtenidas antes de `829086a` conservan su identidad y no se combinan con las actuales.

## Correcciones y contrato del razonamiento previo

`tests/reasoning_history_contract.py --baseline` reprodujo HTTP 400, `invalid_request`, `messages.reasoning_content`, con un ejecutable anterior conservado en `out/baseline110-history`. No se reconstruyó el request privado de OpenCode: la relación con el fallo de macOS continúa fuertemente respaldada, pero no demuestra que fuera su única causa.

El parser conserva `reasoning_content` en `ChatMessage` exclusivamente para assistant, con strings de hasta 1 MiB UTF-8; null y vacío se normalizan a vacío. Otros tipos, roles y propiedades desconocidas siguen rechazándose. Se conserva `content:null` solo en el contrato assistant con herramientas. También se validan estrictamente las propiedades anidadas de llamadas históricas. No se ejecutan herramientas.

La conversión a `common_chat_msg` entrega el campo al runtime fijado. Las plantillas y adaptadores nativos administran los delimitadores y la política por turno; no hay concatenación a content ni tokens especiales añadidos por Alfred. El fallback de texto omite el campo deliberadamente. El render alimenta tanto el conteo previo y las cuotas como la generación y la comparación de tokens de prefijo. No cambia el aislamiento de credenciales ni se persiste conversación.

| Familia | Política nativa contrastada |
|---|---|
| Qwen4 | Preserva por defecto el razonamiento previo; la plantilla administra preserve_thinking. |
| Qwen3.5 | Omite razonamiento anterior al último user; conserva el del turno actual de herramientas. |
| Inkling | Canal thinking nativo separado, conservado cuando hay razonamiento. |
| GPT-OSS | El adaptador del runtime convierte reasoning_content a thinking/Harmony y trata las llamadas a herramientas; el historial antiguo puede omitir analysis. |
| Gemma 4 | Conserva thinking del assistant con herramientas después del último user; omite el caso antiguo simple. |
| Llama / Mistral | No se amplía la capacidad anunciada. Sus limitaciones previas siguen vigentes. |

CTest contrasta las cinco políticas con fixtures del runtime, incluida presencia única del marcador sintético durante continuación de herramienta. El banco HTTP confirma resultados con los GGUF reales; una plantilla de fixture no sustituye esa inferencia.

## Interoperabilidad y compactación

Con JSON directo pasaron las cinco familias: suma 25+18 y continuación a 53, generación de synthetic_clock, retorno sintético 14:00 y dos vueltas posteriores. Se conservó el mensaje assistant completo, incluido razonamiento y tool_calls. Se comprobaron null/vacío/string en tokenización. Qwen4 contó 37/37/41 tokens; Qwen3.5 23/23/23; Inkling 23/23/30. Es evidencia de que el presupuesto sigue la plantilla y no la longitud del campo recibido.

El binario final repitió las cinco familias por SSE y un ciclo adicional de Qwen4 con `enable_thinking=true` y `reasoning_effort=xhigh`. Ambas trazas muestran requested=effective, source=request y template_render_verified. La continuación a 53, la herramienta y la tercera vuelta terminaron con stop. Esto valida la serialización directa de los controles, sin afirmar que OpenCode los envíe igual.

Que GPT-OSS pase este fixture con su default neutral no cierra el error histórico con none ni la divergencia de JSON libre en frío/alta ocupación. No se cambió globalmente su política de razonamiento. Tampoco se da por resuelta la anomalía histórica de Gemma a partir de una respuesta con thinking separado en otro turno.

El simulador ampliado solo solicita `synthetic_clock`, fragmenta `{}` en SSE y devuelve razonamiento separado. El SDK oficial 3.63.0 reconstruyó los argumentos y reenvió el historial; los logs solo contienen tipos/presencia y conteos de campos desconocidos. No valida OpenCode real. El generador de variantes sigue siendo una transformación determinista del catálogo a un fragmento; no modifica credenciales ni otros proveedores. No se implementó un merge automático ni un fork del cliente.

OpenCode 2.5.1/macOS no está disponible en este host. No se capturó su segundo request real ni el evento histórico de compactación a 6,7K. Su causa queda `PENDING`: comparar contexto servido, salida reservada, herramientas/instrucciones, caché del cliente y política de compactación. No se alteró la ventana anunciada, el límite administrativo ni Strict para ocultarlo. `--variants-only` con discover=true conserva la vía dinámica ya validada por el usuario. Las limitaciones documentadas de Studio se mantienen; el contrato local de selectores se repitió sin una nueva prueba visual remota.

## Diagnósticos y cambios de arquitectura

### Matriz del recorrido nuevo

`VALIDATED` se limita al fixture y presupuesto descritos, no a todas las capacidades de una familia. Descubrimiento/autenticación/contexto/SSE/sampling/JSON/cuotas/cancelación de clientes conservan las evidencias históricas enlazadas cuando no se repitieron; no se convierten en validación del nuevo ciclo.

| Modelo disponible | API directa JSON | API directa SSE | Razonamiento + herramienta + dos continuaciones | Límite |
|---|---|---|---|---|
| Inkling UD-IQ1_S | VALIDATED | VALIDATED | VALIDATED | 8192, fixture sintético; niveles completos y ocupación alta pendientes. |
| Qwen3.5 Q5_K_M | VALIDATED | VALIDATED | VALIDATED | Omitir razonamiento antiguo puede impedir reutilización; fallback observado. |
| Qwen4 UD-IQ2_XXS | VALIDATED | VALIDATED | VALIDATED | No acredita OpenCode ni todos los esfuerzos. |
| GPT-OSS Q4_K_M | VALIDATED | VALIDATED | VALIDATED | Harmony nativo; alta ocupación/formato libre aún pendiente. |
| Gemma 4 Q4_0 | VALIDATED | VALIDATED | VALIDATED | Thinking por turno no equivale a preservación universal del historial. |
| Llama 3.2 Q4_K_M | SUPPORTED_WITH_LIMITATIONS | SUPPORTED_WITH_LIMITATIONS | SUPPORTED_WITH_LIMITATIONS | Estado histórico conservado; no se amplían herramientas/JSON anidado. |
| Mistral v0.3 Q4_K_M | SUPPORTED_WITH_LIMITATIONS | SUPPORTED_WITH_LIMITATIONS | PENDING | Conservar limitación aritmética y repetir solo con aislamiento de plantilla/sampling. |

| Cliente | Recorrido contrastado en esta intervención | Estado del nuevo ciclo por cada modelo anterior |
|---|---|---|
| Alfred Desktop | No modificado; pruebas visuales anteriores no se repiten ni se presentan como nuevas. | PENDING en los siete; conservar compatibilidad previa con limitaciones. |
| Alfred CLI | Sin refactorización ni nuevos cambios de cliente. | PENDING en los siete para historial razonado real. |
| OpenCode 2.5.1 | Variantes visibles según el usuario; generador y simulador ampliados. No se ejecutó ese binario/macOS. | PENDING en los siete; la captura sintética no acredita el harness real. |
| Unsloth Studio | Selectores locales de la revisión 40163fb94c y límites de conexión; UI remota sin repetir. | PENDING en los siete para el ciclo completo; no se anuncia sincronización universal de capacidades. |
| OpenAI SDK 3.63.0 | Simulador loopback y JSON estricto real de GPT-OSS en el binario final. | VALIDATED esos recorridos; PENDING el ciclo real razonamiento/herramientas por familia con SDK. |
| curl | JSON real de GPT-OSS y evidencia histórica conservada; no se equipara urllib con curl. | VALIDATED el JSON actual; PENDING el historial razonado por familia. |

OpenRouter y combinaciones estrictas de streaming/herramientas/gramática continúan fuera del contrato. Un esfuerzo nativo inexistente es `UNSUPPORTED`, no un nivel que deba aceptarse silenciosamente. Los errores de estas combinaciones siguen siendo específicos.

Los rechazos de inferencia usan el logger rotativo existente. Lista cerrada: request_id, timestamp UTC, endpoint, método, código HTTP/interno, parámetro, etapa, duración y, cuando ya se resolvieron, modelo canónico e ID público de credencial. Nunca se incluyen cuerpos, excepciones, prompts, resultados de herramientas, razonamiento, secretos ni cabeceras. Las propiedades desconocidas se sustituyen por `<unknown>`; tamaños y caracteres están acotados/escapados. La prueba incluye sentinelas privados sintéticos que no deben aparecer en logs.

`body_validation`, `preparation` y `generation` preceden la respuesta; `sse_generation` identifica un fallo posterior al inicio SSE. Se preservan los errores OpenAI y su estado HTTP. La auditoría previa del middleware de autenticación permanece. No se añadió una pantalla ni una API pública de logs.

`tensor_placement_overrides` expone los patrones/buffers del fitter: 49 capas GPU pueden coexistir con numerosos expertos CPU. No se introduce otro runtime. `system/status.source_revision` identifica el commit al configurar CMake; se contrasta con hash del ejecutable y manifiesto. Los checkpoints conservan su máximo y no se cambió el esquema de datos.

Durante la comparación se confirmó otro defecto: `server_hardware()` llamaba `detect()`, que conserva también la memoria de VRAM en caché. Las consultas después de carga/descarga repetían el snapshot anterior aunque los buffers y nvidia-smi mostraran el cambio. `bbd6ea1` usa `refresh()` al consultar recursos. Las pruebas reales comprueban que el valor libre aumenta después de descargar. Los snapshots VRAM del API en las series de rendimiento de `9c3e146` son obsoletos y no se usan como medición física; sus buffers nativos, RAM de proceso y tiempos siguen siendo evidencias separadas. La entrega final sustituye aquellos binarios intermedios. Refrescar reutiliza la consulta del driver existente; añade su coste al endpoint administrativo, fuera del intervalo de generación.

## Inkling: causa, mediciones y mitigación

La barrida API cubrió 65536, 73728, 81920, 90112, 97536 y 98304 con microlotes 32/128/256, F16, batch 512, SWA compacto y Flash Attention Auto. Se amplió con Flash Attention forzado y 131072. Se retuvieron resultados no monótonos. Con recursos variables, no existe un umbral universal dependiente únicamente del contexto.

En la barrida Auto, a 97536 el cómputo GPU estimado con 256 fue 485 MiB; a 98304, 3481 MiB. A 98304 con 128 fueron 1999 MiB y con 32, 288 MiB. Son estimaciones de grafo; no picos físicos. La barrida fija reproduce un snapshot de 10.498.342.912 bytes libres: a 97536 ya aparece el salto con 256 y a 97792 con 128. Esto demuestra que la colocación y el presupuesto también intervienen.

El código integrado de ggml permite que CUDA ejecute operaciones sobre pesos host según `GGML_OP_OFFLOAD_MIN_BATCH` (32 por defecto), y el scheduler reserva/copía sus entradas. A presupuesto fijo y con iguales contexto, microlote y KV, elevar ese umbral a 1024 en procesos aislados redujo el cómputo estimado con microlote 256 a 394 MiB tanto en 97536 como en 98304, conservando más pesos en GPU. Esto identifica causalmente la política de offload de operaciones como un factor de la discontinuidad. No prueba que todo buffer provenga del sesgo relativo ni que Flash Attention sea su causa única.

Unsloth Studio contiene políticas específicas para fragmentos MoE cortos, incluido un umbral de offload 48 en ciertos recorridos. Eso no equivale al experimento 1024 ni autoriza trasladar sus resultados a esta GPU. La comparación usa sus fuentes como referencia y el scheduler del runtime integrado como base técnica. No se modificó llama.cpp.

La mitigación sigue experimental: medir contexto, distribución, microlote y política de operaciones juntos. No se aplica un environment global al usuario ni se promociona una calibración a partir de `no_alloc`. Falta localizar el tensor/split exacto responsable del máximo y validar calidad de alta ocupación antes de integrar selección automática.

### Comparación real inicial a 98304

F16, batch 512, microbatch 256, reserva 1 GiB, semilla 1234, temperatura 0 y esfuerzo neutral none. Mismo fixture sintético de 1528 tokens y presupuesto 512. Una muestra de calentamiento y cinco medidas por configuración, ejecutadas en serie. Cada variante vuelve a planificar y cargar: se compara el conjunto política/colocación, no un kernel aislado. Ambas pasaron 6/6 respuestas contando calentamiento. No se eliminaron extremos.

| Configuración | Pesos GPU MiB | Contexto GPU MiB | Cómputo GPU MiB asignado | Pesos host MiB | Tokens generados | Prefill mediana tok/s | Decode mediana [mín–máx] tok/s | TTFT mediana s | HTTP mediana s |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Umbral nativo 32 | 1801 | 3276 | 3503 | 5592 | 217 | 359,86 | 20,29 [19,29–21,41] | 4,25 | 15,03 |
| Umbral experimental 1024 | 4970 | 3276 | 394 | 2423 | 275 | 180,26 | 46,28 [41,92–47,60] | 8,48 | 14,50 |

La ocupación es aproximadamente 1,55 %. Los bytes son buffers consultados del runtime, no RAM residente ni pico físico de VRAM. Los snapshots OS/dispositivo y la dispersión completa están en la evidencia. El segundo conjunto conserva más pesos y mejora decode, pero duplica aproximadamente TTFT: no es un ganador universal. Para documentos largos importa el prefill. La calidad y estabilidad fuera del fixture corto todavía requieren ocupación creciente y sesiones largas. No se aplicó un cambio global al servidor habitual.

El número generado también cambia (incluye razonamiento/control): la igualdad del JSON visible no implica secuencias idénticas. Por ello la latencia total no representa el tiempo del mismo trabajo de decode ni permite atribuir un porcentaje de mejora a un único kernel. Se retienen ambas longitudes y falta comparar calidad en más tareas antes de cualquier promoción.

Las dos series cortas reprocesaron los 1528 tokens en cada muestra (`cached_prompt_tokens=0`); calentamiento no significa prefijo reutilizado. La memoria privada tras las solicitudes fue 10643,0/10744,9 MiB y el pico de working set de toda la vida del proceso 8346,2/8284,8 MiB, respectivamente. Después de descargar, la memoria privada bajó a 1299,1/1367,6 MiB. No son picos por solicitud ni demuestran ausencia de fugas prolongadas. La muestra externa posterior a carga está en el campo gpu de cada caso; se descartan las lecturas VRAM cacheadas del API de ese binario.

| Política de operaciones | RAM privada después de solicitudes MiB | Working set pico del proceso MiB | VRAM libre global después de cargar MiB, nvidia-smi |
|---|---:|---:|---:|
| Umbral 32 | 10643,0 | 8346,2 | 1153 |
| Umbral 1024 | 10744,9 | 8284,8 | 1061 |

No disminuyó el consumo global de VRAM: el fitter aprovechó el cómputo liberado para mantener más pesos. El máximo físico por solicitud no se midió.

La configuración experimental también pasó recuperación distribuida con 24573 tokens reales de entrada (aproximadamente 25 %) y 208 generados: un calentamiento y una muestra medida, ambos exactos con stop y sin tokens reutilizados. La muestra tardó 158,61 s HTTP, TTFT 153,54 s, prefill 160,04 tok/s y decode 41,44 tok/s. Un único punto medido no valida el resto de 98K, la variabilidad a ocupación alta ni una política automática. Se conserva como progresión inicial; 50/75/90/95 % quedan pendientes.

### Referencia convencional local

Se ejecutó además `llama-server` de Unsloth, revisión 963971fd8, sin especulación, F16, 98304, batch 512, microbatch 256, margen 1024 MiB, esfuerzo none, semilla 1234 y el mismo hash de prompt (1528 tokens). Se desactivó cache_prompt: los cinco registros medidos reprocesaron el prompt completo. Una muestra de calentamiento y cinco medidas pasaron el JSON exacto. El banco registra hash del ejecutable y DLLs y usa un filtro cerrado de líneas de asignación; no persiste stdout completo ni razonamiento.

| Configuración de referencia | Contexto | Pesos GPU MiB | Pesos host MiB | KV/SWA/recurrente GPU MiB | Cómputo GPU final MiB | Entrada / salida tokens | Prefill mediana [mín–máx] tok/s | Decode mediana [mín–máx] tok/s | HTTP mediana s |
|---|---:|---:|---:|---:|---:|---|---|---|---:|
| Runtime 963971fd8 / fitter nativo | 98304 | 6362,63 | 1030,57 | 3275,66 | 233,33 | 1528 / 164 | 977,79 [951,69–999,79] | 73,63 [68,50–75,97] | 3,812 |

La reserva inicial mostró hasta 234,46 MiB de cómputo; no es un pico físico de VRAM. RAM residente, TTFT y pico físico no se midieron en ese banco. El runtime declara 25/25 capas, frente al contador 49 de la versión integrada; no se equiparan esos contadores entre revisiones. Aunque los pesos y el input son iguales, difieren runtime, compilador, distribución de pesos y longitud generada (164 frente a 217/275). Estos resultados muestran una brecha que investigar; no una aceleración atribuible exclusivamente a Studio, al loader ni a un kernel. No se sustituyó el runtime fijado.

## QA y trazabilidad

La evidencia compacta está en [engine-optimization-1214.json](architecture/evidence/engine-optimization-1214.json). Conserva hashes, configuraciones, estimaciones, asignaciones, muestras favorables/desfavorables y dispersión. Los cuerpos y razonamientos no forman parte del artefacto. Los informes originales permanecen en out. El campo commit de las series preliminares registra HEAD al invocar el banco; las pruebas finales contrastan además `system/status.source_revision` y hash del ejecutable, evitando equiparar un árbol modificado con un commit de compilación.

| Prueba ejecutada | Resultado verificado |
|---|---|
| CTest final CPU / CUDA | 14/14 por backend, incluida junction fuera del sandbox y cinco políticas de plantilla. |
| Banco avanzado, pruebas de aceptación | 12/12; detecta métricas inconsistentes y diferencia éxito HTTP de calidad. |
| Historial JSON preliminar | Cinco GGUF, suma/continuación, herramientas y dos vueltas; binario identificado por hash. |
| Historial SSE final | Cinco GGUF, argumentos JSON/IDs, razonamiento separado, finalización, tercera vuelta y VRAM tras descargar. |
| Captura SDK / selectores Studio | Contrato sintético y TypeScript local, exit 0; no son sesiones gráficas remotas. |
| Administración | 7/7, incluidos hashes e integridad de pesos originales. |
| Seguridad CPU / CUDA | 18/18 por backend. Scopes, ACL, revocación, suspensión, rotación y expiración. |
| Cuotas y uso | 7/7; conteo real, errores, límites y liquidación. |
| Streaming CPU / CUDA | Edición concurrente 200/409, suspensión, segunda solicitud admitida y rotación con conservación de cargos. |
| Calibration Registry CUDA | Permisos, medición 16384, reinicio, cancelación conservando registro, ventanas distintas e invalidación por hilos. |
| Descubrimiento/plugin 1.0.0 | Cuatro estados, siete modelos, 14 cargas sin error; límites, historial, variaciones y rechazo sobre el techo. |
| TLS final CPU / CUDA | 36/36 por backend fuera de sandbox, incluido SSE y certificados temporales con SAN/fechas/CA incorrectos. |
| Qwen4 xhigh SSE | Requested/effective verificados y ciclo completo con herramientas, sin rechazo del razonamiento histórico. |
| GPT-OSS estructurado | 7/7: object, strict, rechazos stream/stop/reference y llamadas reales desde SDK y curl. |
| Estabilidad corta CUDA | 300,203 s; 31/31 respuestas exactas, dos credenciales alternas y cero tokens reutilizados entre ellas. |

En los 31 probes sintéticos de descubrimiento hay un HTTP 200/stop de Mistral cuyo contenido visible no fue exactamente 43. El banco de descubrimiento solo certifica sus criterios de contrato; no se cuenta ese resultado como calidad aprobada ni se infiere su causa sin una prueba focalizada. Las llamadas múltiples históricas y su correlación se verificaron en unidades; la generación real de varias llamadas paralelas y todas las combinaciones de aborto con herramientas/razonamiento permanecen pendientes.

Los fallos de infraestructura se conservan separados: MSBuild paralelo no progresó en sandbox; se completó serial fuera de él. Un enlace contra el ejecutable en uso falló y se sustituyó por salidas nuevas. La primera invocación del banco baseline carecía de native_options; se corrigió y reprodujo el rechazo. Una serie nativa inicial usó SWA completo y no es comparable: se repitió con SWA compacto y se conserva solo la serie correcta en el resumen. El generador OpenSSL de Git falló en sandbox con 0xC0000142 antes de ejecutar TLS; el reintento usa el mismo fixture fuera de sandbox. No se cuentan esos intentos como pruebas aprobadas ni se atribuyen a inferencia.

No se ejecutaron pruebas visuales nuevas de Desktop, OpenCode/macOS ni Studio/macOS, ni estabilidad de ocho o veinticuatro horas. Tampoco se resolvieron por inferencia los casos históricos de Mistral, Gemma y Llama. Las pruebas de cancelación y recuperación existentes siguen independientes de certificar todas las combinaciones herramientas/razonamiento/SSE.

## Continuidad de las 18 fases

Todas estaban y permanecen `PARTIAL`. Los criterios originales de [MASTER_PROGRESS](../MASTER_PROGRESS.md) y las limitaciones históricas siguen vigentes; esta tabla registra el delta, los criterios nuevos satisfechos y la continuación. No hay fases declaradas completas por compilar.

| Fase | Trabajo/evidencia nueva y criterio satisfecho | Pendiente, limitación y siguiente acción/dependencia |
|---|---|---|
| 1 Auditoría | Revisiones limpias de partida, hardware y hashes de ejecutables identificados. | Completar segundo host y cierre de inventario final. Depende de cliente remoto. |
| 2 Model Manager y split GGUF | Se leen pesos existentes, sin alterar shards ni registro habitual. | Sin cierre nuevo de casos de importación/recuperación; conservar criterios previos y repetir solo regresiones afectadas. |
| 3 Compatibilidad | Cinco familias reales con razonamiento/herramientas de varias vueltas y fixtures nativos. | Llama/Mistral y matriz de clientes completa; no equiparar aceptación de tools con universalidad. |
| 4 Ciclo de vida | Servidores aislados y descarga observada por banco de contexto. | Presión progresiva, alternancia prolongada, liberación y recuperación sostenida. |
| 5 Calibration Registry | No se guardaron mediciones experimentales como calibraciones de producción. | Modelar tareas/ocupación/calidad y frente no dominado; migración/invalidez si cambia contrato. Depende de B. |
| 6 Automatic Profile Selection | Colocación parcial ahora explicable; candidatos medidos sin promoción automática. | Selección conjunta y explicaciones basadas en calidad/latencia. Depende de resultados largos y 5. |
| 7 Contexto | Historial razonado cuenta según render efectivo, sin bypass de reserva. | Qwen4 96/128K por encima del 25 %, Qwen3.5 larga y GPT-OSS con distribución fija. |
| 8 Prefix caching | Reutilización observada durante continuaciones; no se cambia ámbito ni máximo de checkpoints. | Edición/compactación/cambio de modelo y restauración con nuevas historias bajo error/cancelación. |
| 9 Razonamiento | Parser, representación y nativos contrastados; roles/tipos/tamaños/duplicación probados. | Variantes completas con clientes reales y presupuestos amplios por familia. |
| 10 Memoria/rendimiento | Barridas Inkling, presupuesto fijo y aislamiento causal de offload de operaciones. | Tensor/split preciso, alta ocupación y política automática respaldada por calidad. |
| 11 Diagnóstico | Rechazo seguro por etapa, revisión de fuente y colocación de tensores. | Vista administrativa de errores solo si necesaria; no se anuncia API de logs. |
| 12 Catálogo Desktop | Se conserva 1.0.9; no necesita campos nuevos obligatorios. | Prueba visual y catálogo completo remotos, sin convertir estimados en garantía. |
| 13 Diagnostics Desktop | Sin duplicación del motor ni UI de logs añadida. | Evaluar representación de diagnóstico con permisos cuando exista contrato de consumo. |
| 14 Seguridad | Validación estricta y contabilidad siguen sobre tokens efectivos. | Conservar regresiones de scopes/ACL/rotación/cuotas/TLS y completar matriz por rol. |
| 15 Acceso privado | Configuración real intacta; se mantienen evidencias previas de macOS. | Generación/SSE desde Studio en Mac; depende de sesión remota real. |
| 16 Benchmarks | Barridas dirigidas y replay de snapshot; recursos tras cargar/generar/descargar. | Repeticiones comparables de contextos ocupados y trazas del grafo, con todos los fallos. |
| 17 Estabilidad/interoperabilidad | Múltiples vueltas API y simulador SDK; OpenCode real diferenciado. | 8/24 horas y alternancia; comandos reproducibles abajo, sin resultados simulados. |
| 18 Cierre | README, OpenAPI, arquitectura, relevo y versión actualizados. | Cerrar B antes de C/D, QA/instalador y cliente remoto según anexos; alcance global PARTIAL. |

## Commits locales

Todos pertenecen a alfred-server; no hubo push ni commits en los otros repositorios.

| Commit | Responsabilidad |
|---|---|
| bb1c86a | Historial estructurado de razonamiento, validación y diagnóstico inicial. |
| 8073f33 | Saneamiento cerrado, etapas/credencial pública y pruebas nativas/SSE. |
| 93e51df | Colocación parcial observable y barridas de memoria. |
| 9c3e146 | Versión 1.0.11, revisión de fuente y replay del planificador. Fuente de la comparación de rendimiento. |
| bbd6ea1 | Refresco de VRAM y regresión de carga/descarga. Fuente exacta de los ejecutables finales. |
| b171bcf | Licencia OpenSSL en el paquete y SHA-256 del empaquetador. |
| eb18191 | Controles explícitos/xhigh, trazas de configuración y captura de referencia sin stdout completo en disco. |

El commit documental posterior conserva este informe y las evidencias. La identidad de compilación no se cambia para hacerla coincidir artificialmente con commits posteriores de documentación o del banco.

## Instalador y actualización

Instalador de prueba Windows x64 CUDA 120a, **1.0.11**, generado con el empaquetador existente y no instalado:

`H:\Projects\Alfreds\alfred-server\out\installers\20261214-125746-005461\Alfred-Server-v1.0.11-win-x64-cuda-sm120a-setup.exe`

| Artefacto | SHA-256 |
|---|---|
| `out/engine111-final-cuda/alfred-server.exe` | `d2298a21dbba8beea0e04059f20037d568e2bfe0701bd58cd482835eff1068f4` |
| `out/engine111-final-cpu/alfred-server.exe` | `7f9f9610181ce6f89dd79d0a95e2dd71e79e5e94101bbb9efba8fc23fb2f89d1` |
| Instalador CUDA | `894c37b079017c4a18b8c9518e602bd2f98e52696a24c7e78ef28f5423ce4bf3` |

Commit compilado completo: `bbd6ea16ac577397fa8b25c0393bd4be200b57a8c15f72f7770b1d37a4280580`. El manifiesto del paquete y system/status coinciden. Se verificaron los 43 hashes del payload, su ejecutable es idéntico al probado y no contiene GGUF, bases de datos, PEM ni claves. Se comprobaron versión/arranque del payload con PATH limitado a sus dependencias y Windows. Incluye cudart64_13.dll, cublas64_13.dll y cublasLt64_13.dll del toolkit local, runtime VC++ y licencia OpenSSL para TLS estático. Versiones PE, hashes de DLL y huella del empaquetador constan en [release111-delivery.json](architecture/evidence/release111-delivery.json).

`out/engine111-cuda` y `out/engine111-cpu` son compilaciones intermedias sustituidas como entrega por las carpetas final. Sus mediciones permanecen identificadas; no usarlas para desplegar la corrección de lectura VRAM. Tampoco empaquetar los Release históricos. No se generó instalador de Desktop porque no hubo cambios requeridos en el cliente 1.0.9.

Para actualizar, detener Server de forma controlada y conservar una copia protegida de su directorio de datos con el proceso parado. Verificar el hash del instalador y ejecutarlo manualmente; después iniciar con el perfil habitual y comprobar 1.0.11. No cambiar certificados, red ni claves. Mantener los modelos en su sitio y cargar una vez el modelo objetivo antes de refrescar el catálogo del cliente.

No cambia el esquema 4 de persistencia. Para rollback a 1.0.10, detener el nuevo proceso y usar el instalador previo verificado `out/installers/20261214-104938-ecfc77/Alfred-Server-v1.0.10-win-x64-cuda-sm120a-setup.exe` o el ejecutable anterior con sus dependencias. No restaurar indiscriminadamente credenciales antiguas ni sobrescribir el directorio models. Para una versión anterior al esquema 4 seguir además [API_KEYS](architecture/API_KEYS.md). La instalación habitual no se alteró durante estas pruebas.

## Reproducción y continuación concreta

Usar archivos de salida nuevos y pesos existentes. No ejecutar dos benchmarks GPU a la vez. Las variables experimentales solo se aplican al proceso aislado; no a la instalación habitual.

```powershell
$s = 'out/engine111-final-cuda/alfred-server.exe'
$m = 'C:/Users/adal_/AppData/Local/AlfredServer/models'
$i = Join-Path $m 'Inkling-2-Mini-UD-IQ1_S.gguf'
python tests/reasoning_history_contract.py $s (Get-ChildItem $m -Recurse -Filter 'Qwen4*00001*.gguf').FullName out/re-history.json --sse
python tests/context_estimates.py $s $m out/re-fixed.json --pattern 'Inkling*' --contexts 97536 97792 98048 98304 --ubatches 32 128 256 --planner out/engine111-final-cuda/test_resource_planner.exe --free-bytes 10498342912
python tests/context_series.py $s $i out/re-inkling.json --contexts 98304 --fill .25 --samples 5 --ubatch 32
$l = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 28800 --interval 30 --output out/re-8h.json
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 86400 --interval 30 --output out/re-24h.json
```

Continuar primero con trazas de los splits/tensores de Inkling, repetir bajo presupuesto fijo y validar 25/50/75/90/95 % antes de elegir una política automática. Luego retomar Qwen4 a 96/128K, Qwen3.5 y GPT-OSS según el orden obligatorio. Plan Cache, Calibration Registry, selección conjunta y checkpoints avanzados no están cerrados; no se declara una mejora del 50 % de planificación sin medición de cargas reales.

## Pruebas nuevas desde macOS

No hace falta repetir TLS ya acreditado. Tras actualizar el binario de forma controlada, cargar Qwen4 una vez y recargar el catálogo antes de reanudar una conversación: la nueva identidad binaria invalida de forma conservadora los históricos incompatibles. Probar la variante ya visible con una consulta sintética, una herramienta inocua y dos continuaciones. Verificar que no aparece Unsupported parameter y conservar solo request IDs/códigos/controles efectivos. Si vuelve a compactar a baja ocupación, contrastar `context_length`, `max_output_tokens`, `alfred.context.recommended_output`, `input_with_recommended_output`, `effective` y `source` contra los límites que usa OpenCode tras recargar/reiniciar. No remitir cuerpos privados.

Para aislar serialización, ejecutar `python3 tests/client_capture.py --tool-cycle` en la Mac con conexión loopback ficticia y proyecto vacío; solo solicitará una herramienta llamada synthetic_clock. Esto no sustituye la prueba contra Alfred. En Studio siguen pendientes generación y SSE con la conexión confiable existente y un presupuesto explícito dentro del tope administrativo.
