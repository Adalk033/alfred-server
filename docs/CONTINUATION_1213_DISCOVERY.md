# Alfred · Continuación del 13 de diciembre de 2026

**PARTIAL.** Server 1.0.8 (86eae95) y Desktop 1.0.9 (69083dd). Base local en main, Server b3ce41e, Desktop 9dfe371, CLI 90ff163 y Unsloth 08c36830aa. La revisión de Unsloth observada difiere de la del informe anterior. Se conservó llama.cpp 1579b02545274244eb159d204218d8dfab37baf0. No hubo despliegue, cambios en perfiles reales, descargas de modelos ni push. Los instaladores se generaron con el código de trabajo antes del commit. Los hashes de los ejecutables identifican las pruebas.

## Descubrimiento y preferencias

El registro comienza con resources vacío y conserva las preferencias en reimportaciones. En la última instantánea de solo lectura de la base principal, Inkling (revisión 14) y Qwen3.5 (revisión 5) guardaban 16384 y 999 en resources sin perfil local. En las otras cinco fichas esos campos estaban ausentes. La lectura inmutable excluye el WAL. No identifica quién escribió los dos ajustes. El servidor anterior heredaba 4096, 99 y manual por defecto. Desktop ofrecía esos mismos números y su botón de aplicación persistía ambos valores. 99 y 999 son cantidades positivas explícitas que pueden exceder el número de capas y pedir la máxima residencia. El valor -1 delega la colocación. CPU impone cero.

El archivo de servidor se combina con los valores iniciales y después se aplican las preferencias de cada modelo. Un archivo previo con campos numéricos de contexto o capas y sin perfil conserva la semántica anterior por compatibilidad. Los servidores nuevos usan auto, 0 y -1. Los modelos heredados se pueden restablecer individualmente. Una consulta al plan con contexto explícito es efímera. Una petición de chat no puede reconfigurar la carga. La revisión del registro impide publicar como vigente la carga de una configuración anterior.

En Desktop se elige **Modelos → Ajustes avanzados → Perfil de carga** y se pulsa **Aplicar recursos en Server**. La opción inicial conserva perfil y límites. Auto, Performance y Long Context limpian ambos límites al aplicar. Manual envía valores explícitos. La operación requiere models:manage. Ejemplo de cuerpo de PATCH /api/v1/models/{admin_id}/settings para volver a Auto:

~~~json
{"load_profile":"auto"}
~~~

En /v1/models se enviaban context_length y meta.n_ctx únicamente cuando effective_context estaba asignado. Ahora ambos campos contienen la asignación real o una referencia de descubrimiento, configurada o mínima automática, limitada por la política y el contexto nativo conocido. No garantiza que la carga vaya a caber. alfred.context separa origen, configuración, ventana efectiva, recomendación, estimación, validación, límite administrativo, entrada con salida predeterminada y máximo de salida. Los valores desconocidos permanecen nulos. resource_sources diferencia preferencias locales y heredadas del servidor. No reconstruye el historial de versiones antiguas.

Se verificó la integridad del paquete npm opencode-dynamic-custom-providers-v2 1.0.0 y se ejecutó su función discoverAndEnrich con Node en loopback y una respuesta vacía para models.dev. Su orden de preferencia es context_window, max_model_len y context_length. Para salida lee max_completion_tokens o max_output_tokens. No usa meta.n_ctx ni alfred. Si no dispone de metadatos o valores propios, recurre a 128000 y 4096. Los siete modelos pasaron en configuración nueva, cambio manual de Llama, reinicio y restauración de Auto. La interfaz completa de OpenCode no se lanzó.

## Memoria de Inkling

El GGUF usa un grafo híbrido con atención global y de ventana deslizante, sesgo de posición relativa, estados de convolución y expertos. La API C de llama.cpp parte de swa_full=true y el cliente común de false. El servidor de referencia asignó dos buffers KV de 3048 y 200 MiB y 3,66 MiB de estado recurrente a 97536. Alfred reserva ahora la ventana compacta únicamente al detectar inkling2 o inkling2_loop sin MTP. En un retroceso que pueda exigir posiciones expulsadas, se restaura un checkpoint compatible o se recalcula el prefijo. No se reutiliza una secuencia incompleta.

El árbol de fuentes instalado junto al ejecutable de referencia contiene un camino de atención por bandas y división de filas del sesgo denso en src/models/inkling2.cpp. El integrado construye el sesgo relativo y delega en build_attn. El árbol instalado carece de historial Git para demostrar correspondencia exacta con el binario. No se trasplantó esa implementación. El experimento invocó llama-server directamente. Las funciones de Studio _fit_context_to_vram, _spilled_moe_context, _estimate_kv_cache_bytes, _kv_cache_cell_layout, _gguf_tensor_scan y _halved_ctx_after_oom no participaron en esos procesos. En el código de Studio la selección depende de la ruta de ajuste, el escaneo de tensores y el reintento por memoria. No se atribuye la política de Studio a todas las rutas.

Mismo GGUF, tarea de 50 líneas, semilla 1234, temperatura cero, salida de 512, F16, lote 512, microlote 256 y un slot. Medianas de tres respuestas posteriores al calentamiento. La referencia tiene un margen de 512 MiB, Alfred de 1024 MiB. El prompt renderizado mide 1530 y 1528 tokens respectivamente. La referencia reutilizó prefijo y Alfred reevaluó la entrada. La latencia y el prefill no son equivalentes. Las asignaciones del grafo no son picos de proceso.

| Motor | Contexto | Pesos GPU MiB | Decode t/s | Resultado |
|---|---:|---:|---:|---|
| Referencia Auto | 97536 | 7159 | 96,48 | 3/3 |
| Referencia explícita | 16384 | 7159 | 108,79 | 3/3 |
| Referencia explícita | 97536 | 7159 | 100,12 | 3/3 |
| Alfred 1.0.7 Auto | 10752 | 7159 | 88,08 | 3/3 |
| Alfred 1.0.7 | 16384 | 6064 | 66,73 | 3/3 |
| Alfred 1.0.7 | 97536 | — | — | HTTP 503 |
| Alfred intermedio compacto Auto | 36608 | 7159 | 85,55 | 3/3 |
| Alfred intermedio compacto | 16384 | 7159 | 83,32 | 3/3 |
| Alfred intermedio compacto | 97536 | 2019 | 19,80 | 3/3 |
| Alfred 1.0.8 con Flash Attention solicitada | 97536 | 2019 | 21,96 | 3/3 |

La última carga ocupó 3252 MiB de contexto y 3480 MiB de cómputo en CUDA. La referencia mostró 106 MiB de cómputo CUDA. Forzar Flash Attention no eliminó la diferencia. El runtime no expone su activación efectiva por la API utilizada. La prueba corta confirma asignación y generación, sin certificar recuperación al 95 %.

## Planificación y calibración

resources.context_limit admite de 512 a 1048576, con 131072 por defecto. El tope de administración se aplica a configuraciones explícitas y al ajuste automático. El tamaño de salida, la penalización por repetición, las cuotas y el tamaño máximo del cuerpo HTTP siguen siendo controles separados. No se autoriza por defecto la ventana nativa completa. La validación de configuración acepta 196608 con un límite de 262144, sin afirmar que quepa.

El plan instrumenta llamadas y tiempo de common_fit_params, common_fit_measure y preparación global. Solo la consulta de estimación en vacío puede reutilizar una respuesta durante 15 segundos. Hay una entrada por servicio, con identidad de registro, época de configuración y contexto. El proceso fija backend, revisión y binario. Se comprueban los ficheros registrados, RAM y reserva y, en CUDA, la memoria libre observada de un solo dispositivo. Cada alta o baja invalida la entrada. Una carga real vuelve a ajustar. En una prueba funcional de Llama hubo una consulta de 4379 ms sin acierto y dos de 84 y 81 ms con acierto. Son tiempos ilustrativos bajo actividad de otras pruebas, no un benchmark de carga. Los datos de la estimación conservan la hora relativa indicada por estimate_cache.age_ms.

Calibration Registry usa identidad de política 2 y medición 3, con distribución por dispositivo, ocupación real, tokens reutilizados y tiempos. Solo se eligen muestras de calidad exacta con al menos cinco repeticiones para el objetivo corto. El ensayo CPU verificó persistencia de 1024 y 2048, cancelación, prioridad explícita e invalidación al cambiar hilos. Auto compara capacidad viable y mediciones cortas, Performance prioriza velocidad y Long Context busca amplitud dentro de los límites. La retención sigue en 64 registros. Faltan objetivos representativos de larga duración, memoria física, fronteras por tarea y un perfil Low Memory validado.

## Respuestas estructuradas

response_format admite text, json_object y json_schema estricto con plantilla nativa que produzca gramática. El formato libre grammar sigue rechazado. Se usan el compilador y sampler de llama.cpp y se comprueba el JSON al terminar. Un corte por longitud no acredita un resultado completo. Se rechazan herramientas, SSE y stop personalizado junto a una salida estructurada.

El subconjunto estricto admite objeto o array raíz, objetos cerrados con todos los campos obligatorios, listas homogéneas, string, integer, number, boolean, null y enumeración corta de cadenas. Solo nombres alfanuméricos ASCII, guion y guion bajo. Máximo 8192 bytes de esquema serializado, 64 nodos, profundidad 6 desde raíz 0, 24 propiedades por objeto y 16 valores por enumeración. No se aceptan referencias, combinadores, const, patrones ni restricciones numéricas. En Llama pasaron objeto libre, objeto con enumeración y lista de enteros, SDK OpenAI y curl. También se rechazaron las tres combinaciones de control ensayadas. Los demás tipos admitidos por el analizador requieren más pruebas por plantilla.

## Pruebas de integración y reproducción

Validación por backend CPU y CUDA en Windows x64, 13/13 CTest convencionales, 18/18 de seguridad y 35/35 de HTTPS nativo aislado. Se probó el contrato de SSE, suspensión y cuotas con Llama en ambos. Desktop superó las siete pruebas unitarias y el contrato de dos servidores y 102 credenciales. Ningún ensayo usó secretos productivos. No se realizaron cambios en firewall, configuración de red ni certificados del sistema.

En PowerShell desde Server con los binarios preparados, usa rutas nuevas bajo out y ejecuta una serie cada vez. La carpeta de modelos y el runtime de referencia se leen sin modificar. El paquete npm se utiliza sin instalarlo y se verifica por hash. Las pruebas requieren los archivos locales del SDK y la compilación del cliente de pruebas.

~~~powershell
$m = "$HOME/AppData/Local/AlfredServer/models"
$s = "out/final-server-cuda/alfred-server.exe"
$cpu = "out/final-local-cpu/alfred-server.exe"
$env:ALFRED_TEST_MODEL_DIR = $m
$env:PYTHONPATH = (Resolve-Path out/qa-sdk).Path
$i = (Get-ChildItem $m -Recurse -Filter 'Inkling*.gguf').FullName
$q = (Get-ChildItem $m -Recurse -Filter 'Qwen4*00001*.gguf').FullName
$g = (Get-ChildItem $m -Recurse -Filter 'gpt-oss*.gguf').FullName
$l = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
python tests/discovery_contract.py $s $m out/plugin.tgz out/catalog-repeat.json
python tests/structured_contract.py $s $l out/json-repeat.json
python tests/calibration_contract.py $cpu $l out/cal-repeat.json
python tests/inkling_reference.py "$HOME/.unsloth/llama.cpp/build/bin/Release/llama-server.exe" $m out/ref-repeat.json 97536
python tests/context_series.py $s $i out/ink-repeat.json --contexts 97536 --flash 1
python tests/context_series.py $s $q out/qwen-repeat.json --contexts 98304 131072 --fill 0.25 --kind code --budget 192 --samples 1
python tests/context_series.py $s $g out/gpt-repeat.json --contexts 65536 --fill 0.95 --compare-schema --budget 512
~~~

Se modificaron el motor, la preparación de chat, el analizador de solicitudes, perfiles, configuración, servicio de inferencia, Model Manager, calibración, pruebas, versiones y documentación. Desktop cambió ModelConfig, AlfredApiClient.Models y ModelsPage. Para enumerar los archivos exactos usa git show --stat 86eae95 en Server y git show --stat 69083dd en Desktop.

Para revertir, conserva antes un respaldo protegido de los datos con el servicio detenido. En una copia aislada usa Server b3ce41e y Desktop 9dfe371 con su configuración previa. El esquema de claves sigue en 4. La versión anterior desconoce resources.context_limit. Restituye el archivo anterior y revisa los recursos por modelo antes de arrancarla. No restaures credenciales revocadas. Los registros de calibración antiguos se conservan y se invalidan por identidad. Para revertir solo un modelo, guarda antes su contexto, perfil y capas y vuelve a aplicar esos tres valores.

## Ventanas explícitas y recuperación

Serie del ejecutable final de CUDA en la RTX 5070 con driver 621.01, una secuencia, F16, capas automáticas, lote 512 y microlote 256. Se usó el tokenizador del modelo. Los datos de cada ejecución se incluyen en [las mediciones finales](architecture/evidence/contexts-108-1213.json).

| Modelo y carga | Ventana | Entrada | Pesos GPU y host en MiB | KV y estado GPU en MiB | Plan s | Resultado |
|---|---:|---:|---|---:|---:|---|
| Qwen4, constantes de código | 98304 | 24548 | 6087 y 15752 | 2463 | 7,65 | 2/2 sin prefijo |
| Qwen4, constantes de código | 131072 | 32751 | 5196 y 16643 | 3263 | 14,23 | 2/2 sin prefijo |
| GPT-OSS, extracción libre | 65536 | 62247 | 5436 y 5638 | 3072 | 7,66 | 1/1 en frío y 3/3 con prefijo |
| GPT-OSS, extracción estricta | 65536 | 62247 | misma carga | 3072 | compartido | 1/1 en frío y 3/3 con prefijo |

Qwen4, con salida máxima 192, obtuvo 42,9 y 48,6 tokens/s a 96K y 38,7 y 41,5 a 128K. Cada par incluye el calentamiento y una medición al 25 %. Es evidencia de carga y ejecución. La máxima ocupación fiable de estas ventanas sigue sin determinarse.

GPT-OSS usó la misma carga, semilla, tokenización y texto. Dos credenciales efímeras con el mismo alcance separaron los estados de caché. El primer intento de cada modalidad reutilizó cero tokens y los tres siguientes reutilizaron 62246. Con un presupuesto de 512, la salida libre consumió 129 tokens en frío y 179 con prefijo. En modo estricto consumió 129 y 180. La latencia de generación libre pasó de 89,73 a 5,41 segundos de mediana en las repeticiones, la estricta de 88,78 a 5,57. Las ocho respuestas visibles fueron correctas. Al 95 % no se reprodujo el fallo previo y no se puede atribuir una corrección al esquema o al presupuesto. Quedan por aislar esfuerzos de razonamiento, edición parcial y recuperación después de cancelación. No se capturaron trazas internas de razonamiento.

La referencia local de Studio contempla rutas de reserva diferentes para el sesgo denso y la atención por bandas de Inkling en _inkling2_reserve_bytes y _inkling2_banded_pos_reserve_bytes. La reserva depende del microlote, número de secuencias, arquitectura, layout y tipo de KV. La diferencia entre binarios impide identificar de forma concluyente un único cambio de runtime. No se sustituyó llama.cpp ni se introdujo código del árbol instalado.

[Comparación de Inkling](architecture/evidence/inkling-compact-1213.json) · [Catálogo, clientes, hashes y regresiones](architecture/evidence/discovery-contracts-1213.json)

En las pruebas de Llama el comando models del CLI 0.5.0 consultó el servidor y el cliente de Desktop pasó sesión, catálogo, valores de inferencia, historial, SSE, consumo y cierre sin apagar Server. curl y OpenAI SDK 3.63.0 realizaron solicitudes sin extensiones de colocación. No se probó la interfaz WinUI de perfiles en una sesión interactiva ni cada cliente con los siete GGUF.

## Regresiones ejecutadas con el binario final

| Caso | Entrada real | Generaciones correctas | Observación |
|---|---:|---:|---|
| Qwen4 F16, 65536 | 62248 | 2/2 | Sin reutilización, 42,7 y 52,1 tokens/s |
| Qwen3.5 F16, 128000 | 121578 | 2/2 | Sin reutilización, TTFT interno de 95,3 y 96,2 s y decode de 7,0 y 6,6 tokens/s |
| Inkling Q8_0, 16384 | 1528 | 4/4 | 7159 MiB de pesos GPU y 386 MiB de contexto GPU |
| Inkling Q4_0, 32768 | 1528 | 4/4 | 7159 MiB de pesos GPU y 352 MiB de contexto GPU |

Se incluye la ejecución de calentamiento. Las dos regresiones de Inkling verifican las ventanas asignadas con el texto corto. Los tokens/s de Qwen3.5 siguen limitando la experiencia con esta distribución. El resultado de recuperación no certifica rendimiento interactivo.

~~~powershell
$q35 = (Get-ChildItem $m -Recurse -Filter 'Qwen3.5*.gguf').FullName
python tests/context_series.py $s $i out/again-8.json --contexts 16384 --cache q8_0
python tests/context_series.py $s $i out/again-4.json --contexts 32768 --cache q4_0
python tests/context_series.py $s $i out/again-batch.json --contexts 97536 --cache q8_0 --ubatch 32
python tests/context_series.py $s $q out/again-q4.json --contexts 65536 --fill 0.95 --budget 192 --samples 1
python tests/context_series.py $s $q35 out/again-q35.json --contexts 128000 --fill 0.95 --budget 192 --samples 1
python tests/structured_contract.py $s $l out/again-clients.json --cli ../alfred-cli/src/cli.js --desktop ../alfred-desktop/tests/ClientContract/bin/Release/net11.0-windows10.0.19041.0/ClientContract.dll
~~~

## Inkling con microlotes pequeños

Con 97536 de contexto, una entrada de 1528 tokens y lote 512, las tres configuraciones acertaron las cuatro respuestas. Cada mediana excluye el calentamiento. Las cifras de memoria corresponden a asignaciones en GPU en MiB.

| Caché y microlote | Pesos | Contexto | Cómputo | Entrada t/s | Salida t/s | Primer token interno |
|---|---:|---:|---:|---:|---:|---:|
| F16, 256 | 2019 | 3252 | 3480 | 380,8 | 22,0 | 4,02 s |
| F16, 32 | 5437 | 3252 | 230 | 141,6 | 58,6 | 10,79 s |
| Q8_0, 32 | 6531 | 1733 | 408 | 269,0 | 67,9 | 5,68 s |

Ambas pruebas F16 solicitan Flash Attention. Reducir el microlote deja espacio para más pesos y acelera la generación, con un coste alto en la lectura inicial. Q8_0 usa Flash en Auto, por lo que su diferencia no se atribuye únicamente a la cuantización. Falta medir la precisión con entradas largas.

~~~powershell
python tests/context_series.py $s $i out/again-control.json --contexts 97536 --cache f16 --ubatch 32 --flash 1
python tests/context_series.py $s $g out/again-budget.json --contexts 65536 --fill 0.75 --warm-budgets 192 512 1024
python tests/capability_matrix.py $s $m out/again-matrix.json
~~~

## GPT-OSS con 49136 tokens de entrada

En la ventana de 65536, el calentamiento y las nueve mediciones devolvieron exactamente la misma cadena visible. Los tres identificadores aparecieron correctamente al final, precedidos de una explicación. La respuesta completa es JSON inválido. Se conserva el fallo sin recortar la salida. Las llamadas terminaron con stop después de 128 tokens y la primera no reutilizó prefijo. Las otras reutilizaron 49135 tokens. Se alternó el orden de los presupuestos 192, 512 y 1024, con 0/3 aciertos en cada uno. En este caso aumentar el límite no corrige el formato. El texto de entrada difiere del ensayo al 95 %, así que la ocupación por sí sola no explica la diferencia.

Al repetir al 75 % con límite de 512, la salida libre falló 4/4 y el esquema estricto acertó 4/4. Cada modalidad empezó sin reutilización y luego reutilizó 49135 tokens tres veces. El esquema consumió 167 tokens en frío y 143 después. Este resultado respalda usar json_schema para esta tarea. No establece una garantía para otras plantillas ni identifica la causa interna del texto adicional.

## Seguimiento convencional por fase

| Fase | Estado | Evidencia y criterio abierto |
|---|---|---|
| 1 Auditoría | PARTIAL | Identificados binarios y preferencias. Falta confirmar el origen histórico de las escrituras manuales. |
| 2 GGUF dividido | PARTIAL | Carga de Qwen4 desde el primer fragmento. Falta interrumpir la publicación de fragmentos. |
| 3 Compatibilidad | PARTIAL | Catálogo de siete familias. Restan variantes y plantillas. |
| 4 Ciclo de vida | PARTIAL | Reinicio y descarga aislados. Queda el estrés prolongado con cambios de familia. |
| 5 Calibración | PARTIAL | Registro con mediciones a 1024 y 2048. Faltan cargas representativas por objetivo. |
| 6 Selección | PARTIAL | Auto persistente y estimación reutilizable. Falta clasificar perfiles por varias métricas de carga real. |
| 7 Contextos | PARTIAL | Qwen4 a 65536 y Qwen3.5 a 128000 con ocupación del 95 %. Faltan curvas completas por tarea. |
| 8 Prefijos | PARTIAL | Comparación en frío y con prefijo. Pendientes edición y cancelación. |
| 9 Razonamiento | PARTIAL | Controles por plantilla. Pendiente separar presupuestos y verificar canales en GPT-OSS. |
| 10 Memoria | PARTIAL | SWA compacta y microlotes medidos. Faltan picos físicos sincronizados. |
| 11 Diagnóstico | PARTIAL | Procedencia en catálogo y tiempos en el plan. Falta contrastar estimaciones en todas las familias. |
| 12 Catálogo Desktop | PARTIAL | Perfil por modelo compilado. Falta validación interactiva de WinUI. |
| 13 Diagnóstico Desktop | PARTIAL | Cliente probado con Server. Falta verificar visualmente los estados. |
| 14 Permisos | PARTIAL | Seguridad 18/18 por backend. Pendientes combinaciones por rol. |
| 15 Acceso privado | PARTIAL | TLS 35/35 por backend. Falta repetir desde Studio remoto. |
| 16 Benchmarks | PARTIAL | Series reproducibles y control de microlote. Pendientes más tareas y ocupaciones. |
| 17 Interoperabilidad | PARTIAL | SDK, curl, CLI, cliente Desktop y plugin. Pendientes OpenCode completo y pruebas prolongadas. |
| 18 Cierre | PARTIAL | Versiones, instaladores y documentación locales. Quedan los criterios convencionales indicados. |

MTP y DFlash2 permanecen DEFERRED_BY_USER y se excluyen de los criterios abiertos. Para listar los cambios del producto y los bancos iniciales, ejecutar git diff --name-status b3ce41e d4d2ce7 en Server y git diff --name-status 9dfe371 69083dd en Desktop.

## Contratos con siete modelos

[Resultados del SDK y capacidades anunciadas](architecture/evidence/capability-matrix-108-1213.json). OpenAI 3.63.0, una instancia temporal sin red externa, Auto, semilla 1234, temperatura cero y salida máxima de 512. Pasaron 50 de 53 comprobaciones. Los siete pasaron SSE con consumo, json_object y json_schema simple. Las ventanas son asignaciones observadas en esta ejecución con entradas cortas. No son máximos validados.

| Modelo | Contexto | Herramienta y segunda vuelta | Objeto anidado Unicode | Controles con salida exacta 43 |
|---|---:|---|---|---|
| Gemma | 109056 | PASS | PASS | Activado y desactivado |
| GPT-OSS | 32768 | PASS | PASS | low, medium, high |
| Inkling | 34560 | PASS | PASS | minimal, low, medium, high, max, xhigh |
| Llama | 62720 | FAIL | FAIL | Sin controles anunciados en la prueba |
| Mistral | 32768 | REJECTED | PASS | Sin controles anunciados en la prueba |
| Qwen3.5 | 96256 | PASS | PASS | Activado y desactivado |
| Qwen4 | 32768 | PASS | PASS | Activado y desactivado, low, high, xhigh |

La herramienta exige una llamada a local_clock con argumentos vacíos, ID, finalización tool_calls y una segunda respuesta con 14:00. Mistral declaró la función incompatible y devolvió HTTP 400 con unsupported_capability. Llama la anunció pero falló una aserción del flujo. La segunda aserción fallida corresponde al objeto anidado con comillas y ñ. En la [repetición aislada](architecture/evidence/llama-recheck-1213.json), los metadatos y argumentos pasaron. Falló la comprobación de la segunda respuesta. En el objeto anidado coincidió stats y divergió label. Un resultado correcto en aritmética confirma la aceptación del control y la respuesta visible de esa muestra. No demuestra cómo se consumió el presupuesto interno. El conjunto tiene una medición por combinación y deja pendientes herramientas paralelas, recuperación de argumentos erróneos y conversaciones prolongadas.

~~~powershell
python tests/context_series.py $s $g out/repeat75.json --contexts 65536 --fill 0.75 --compare-schema --budget 512
python tests/capability_matrix.py $s $m out/repeat-llama.json --llama-only
~~~

Siguiente prueba de contexto recomendada, repetir Qwen4 a 98304 con la misma tarea de código al 50 %, 75 %, 90 % y 95 %, detener la serie ante el primer fallo y repetir después a 131072. Separar calentamiento, reutilización y carga física antes de proponer un límite validado.
