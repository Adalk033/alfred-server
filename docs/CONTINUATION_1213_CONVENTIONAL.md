# Continuación del 13 de diciembre de 2026 · Inferencia convencional y credenciales

**Resultado parcial.** En una RTX 5070 de 12 GB con Windows x64, Qwen4 y GPT-OSS pasaron de una primera estimación de 4096 a 32768 tokens asignados con F16. Las pruebas de recuperación y la medición de rendimiento son series distintas. El contexto nativo de un archivo no es una garantía de memoria ni de calidad. No se descargaron pesos ni se sustituyó la instalación.

## Segunda serie del 13 de diciembre

Ventana explícita de 65 536 tokens, F16, capas automáticas y tres repeticiones después de un calentamiento por ocupación. Cada respuesta debía terminar en stop y devolver un objeto JSON con los tres valores esperados. La prueba no mide razonamiento multivuelta ni garantiza que toda la ventana sea fiable en otras tareas. Los resultados siguientes actualizan las muestras preliminares del informe.

| Modelo | Salida máxima | Entrada del 50 % | Entrada del 75 % | Entrada del 95 % |
|---|---:|---:|---:|---:|
| Qwen4 | 192 | 32 749 · 3/3 | 49 136 · 3/3 | 62 248 · 3/3 |
| GPT-OSS | 192 | 32 759 · 3/3 | 49 136 · 0/3 | Detenido |
| GPT-OSS | 512 | 32 759 · 3/3 | 49 136 · 3/3 | 62 247 · 3/3 tras fallo inicial |

La repetición con salida máxima de 512 y el mismo hash de entrada produjo tres respuestas correctas de 84 tokens al 75 %. Cambió también el binario y la distribución de pesos de GPT-OSS en GPU y host pasó de 5570 y 5503 MiB a 5436 y 5638 MiB. Se mantuvieron 3072 MiB de contexto en GPU. El resultado no permite atribuir el fallo anterior al límite de salida ni al prefijo. El punto del 95 % con 512 se ejecutó por separado desde un proceso nuevo. El calentamiento sin prefijo terminó en stop con 125 tokens pero el contenido no se pudo analizar como JSON. Las tres repeticiones reutilizaron 62 246 tokens y acertaron con 129 tokens de salida. Resultado PARTIAL. No elevar el límite validado. Qwen4 asignó 6790 MiB de pesos en GPU, 15 048 MiB en host y 1663 MiB de contexto en GPU. Las cifras corresponden al plan asignado, sin medir picos.

En Qwen4 no hubo reutilización de prefijo. La mediana de generación fue de 50,53 tokens/s en las nueve mediciones. En GPT-OSS el calentamiento al 75 % fue correcto. Las tres repeticiones siguientes reutilizaron 49 135 tokens y finalizaron por longitud. El éxito HTTP no se cuenta como recuperación correcta.

[Mediciones por muestra](architecture/evidence/retrieval65-1213.json) · [Cuotas y contratos](architecture/evidence/quota-1213.json)

Los dos backends pasaron 13 pruebas convencionales, 18 de seguridad, 35 de TLS y el contrato de cuotas con SSE. Server 6921b28 y Desktop 9dfe371 añaden presupuestos por minuto, mes, solicitud y generación, acceso sin modelos y consulta del saldo compartido tras rotar. La actualización al esquema 4 requiere seguir el [procedimiento de respaldo y reversión](architecture/API_KEYS.md). Los contratos prueban la conservación de cargos y la denegación por exceso en solicitudes reales. El cliente .NET comprobó dos servidores aislados, un catálogo de 102 claves, permisos restringidos, rechazo cruzado, rotación y revocación. No se verificó visualmente esa escala. Windows no permitió activar la ventana adicional. Las capturas anteriores preceden al nuevo selector de clientes y a los límites ampliados.

Para repetir, usa las variables de la sección Reproducción y sustituye el GGUF por el de cada modelo. Para la segunda serie de GPT-OSS usa 512 y las ocupaciones .5,.75 y luego .95 en otra ejecución. Usa rutas de salida nuevas y servidores aislados.

~~~powershell
python tests/advanced_inference_validation.py --server $s --model-dir $m --gguf $f --output out/new65.json --contexts 65536 --occupancies .5,.75,.95 --gpu-layers -1 --profile auto --cache f16 --skip-error-recovery --repetitions 3 --max-tokens 192
dotnet build ../alfred-desktop/tests/ClientContract -c Release --no-restore -m:1
python ../alfred-desktop/tests/api_key_contract.py out/final-local-cpu/alfred-server.exe ../alfred-desktop/tests/ClientContract/bin/Release/net11.0-windows10.0.19041.0/ClientContract.dll out/new-client.json
~~~

## Por qué se detenía Auto

En la revisión integrada 1579b02545274244eb159d204218d8dfab37baf0, common/fit.cpp mide el grafo sin asignar pesos. Cuando no cabe todo en los dispositivos, prueba el mínimo y puede reducir el contexto antes de ajustar la residencia. El mínimo efectivo lo suministra Alfred mediante fit_min_context. El valor inicial de 4096 no procede de HTTP ni de la arquitectura. La rama para modelos con expertos usa patrones para ffn_up, ffn_gate, ffn_gate_up y ffn_down de expertos. Puede trasladar esos tensores al host manteniendo otras partes de las mismas capas en CUDA. El número de capas no equivale a la fracción de pesos en GPU. El plan no incluye el grafo auxiliar si la profundidad MTP es cero.

En src/app/llm_engine.cpp, search_current_memory devolvía inmediatamente cualquier primer estimated_fit. La búsqueda binaria de hasta doce candidatos solo intervenía ante un fallo. No agotaba su presupuesto al elegir 4096. common_fit_measure distingue pesos, contexto y cómputo por host y dispositivo. La reserva de 1 GiB en cada uno y el control del driver permanecen. La estimación conserva la memoria recurrente y el grafo por arquitectura. Los buffers compartidos y las lecturas globales no deben sumarse a las asignaciones para inferir un pico de proceso.

Ahora Auto convencional con capas automáticas comprueba si el primer candidato viable se quedó en el mínimo. Si es así intenta 32768, 16384 y 8192 de mayor a menor, siempre por encima del candidato inicial y dentro del máximo nativo. Cada intento fija la ventana y vuelve a resolver la distribución de pesos. Se conserva el primer ajuste exacto con RAM verificada y presupuesto suficiente. Se registran candidatos y rechazos. Si ninguno mejora se mantiene el original. El límite de 32768 es un objetivo acotado para este rescate, no el máximo general de Auto. Los parámetros explícitos siguen siendo obligatorios.

La primera implementación ascendente hizo cuatro evaluaciones en Qwen4 y tardó 56,85 s en planificar. En la segunda serie, con orden descendente, hizo dos y tardó 30,93 s. Las condiciones de memoria y la carga de CPU variaron. El tiempo de planificación es adicional al de generación. En Inkling la ampliación desde una estimación de 11520 hasta 32768 desplazó más de 6 GiB de pesos fuera de CUDA. El ajuste final limita el rescate a ventanas en el mínimo. Los resultados intermedios se conservan para mostrar ese coste.

El registro existente conserva hasta 64 mediciones por modelo. prepare_load_plan vuelve a comparar la medición elegida con los presupuestos actuales. Auto descarta una calibración más pequeña que el nuevo ajuste. Performance puede preferir un contexto medido y exige colocación completa cuando las capas son automáticas. Long Context empieza por el contexto nativo. Manual usa las cifras expresas. No se incorporó un perfil Low Memory ni una calibración multidimensional completa.

## Auditoría de Unsloth en modo de lectura

Se revisó studio/backend/core/inference/llama_cpp.py en e538602a57, 221 commits después de v0.1.934-beta (d42b2e35c3). En ambas revisiones existen _fit_context_to_vram, _spilled_moe_context y el suelo 8192 en Manual + Auto. El cambio posterior 12283db532 trata el cálculo de fallos de caché de expertos en CPU. No se trasplantó código de Studio. El ejecutable instalado se identificó por --version como 1.1.1-dev, build 13146, commit 963971fd8. La instalación contiene binarios sin historial git. No se verificó equivalencia de kernels entre los dos runtimes.

- La lectura GGUF separa el límite nativo de la recomendación de memoria y de lo que se envía al hijo. _gguf_tensor_scan permite separar pesos de expertos. _estimate_kv_cache_bytes y _kv_cache_cell_layout consideran el tipo de caché, las capas, la distribución por slots y la atención de ventana deslizante. _fit_context_to_vram recibe presupuesto, tamaño de modelo, microbatch, Flash Attention y ubicación KV. _spilled_moe_context evalúa la fracción de expertos que puede quedar fuera de GPU y comprueba la viabilidad de arranque. No se trata de una suma intercambiable de toda la RAM y VRAM.
- El generador de argumentos distingue selección manual de capas, colocación propia y ajuste de llama.cpp. Según los modos y capacidades detectados puede usar --fit off con capas y --n-cpu-moe explícitos, o --fit on. Con contexto manual solicitado puede fijar --fit-ctx al valor efectivo. En Manual + Auto omite -c y usa mínimo 8192 y margen 512 MiB. La ruta heredada puede reservar 1024 MiB. No se puede extrapolar una ruta a todas las opciones de Studio.
- La UI distingue native_context_length, vram_fit_context_length, requested_n_ctx y context_length. La capacidad efectiva se contrasta con el runtime y sus slots. Hay rutas de reintento y reducción tras errores de memoria, entre ellas _halved_ctx_after_oom. El binario de referencia anuncia --moe-cache-mib. Alfred utiliza common_fit_params, márgenes, n_gpu_layers, overrides y offload_kqv. No expone toda la CLI del fork ni usa un proceso externo para servir inferencia.

Como antecedentes se consultaron [la propuesta de configuración GGUF](https://github.com/unslothai/unsloth/pull/6414), [la discusión de ajuste](https://github.com/ggml-org/llama.cpp/discussions/18049) y [la documentación del servidor de llama.cpp](https://github.com/ggml-org/llama.cpp/blob/master/tools/server/README.md). Las revisiones locales y la salida real de cada binario prevalecen.

## Comparación con el mismo texto

U representa llama-server de Unsloth con los parámetros de Manual + Auto reproducidos en loopback. No se ejecutó la UI de Studio. A representa el servidor integrado en la serie 9172543, anterior a restringir la ampliación a la ventana mínima. Ambos usan los mismos GGUF, un slot, F16, batch 512, microbatch 256, temperatura cero, semilla 1234 y la misma tarea de 50 líneas con 192 tokens de salida. Las dos implementaciones recuperaron los tres valores exactos en los siete modelos. Una muestra por motor y modelo, sin garantía estadística. Plantillas, tokens de razonamiento, margen, runtime y contexto pueden variar. No atribuir las diferencias a una sola optimización. TTFT es interno de Alfred, no se capturó el primer token de U. Latencia HTTP excluye la carga.

| GGUF | Nativo | U efectivo | A efectivo | Prefill U / A (tok/s) | Decode U / A (tok/s) | TTFT A (ms) | HTTP U / A (ms) |
|---|---:|---:|---:|---:|---:|---:|---:|
| Qwen4-35B-A3B-UD-IQ2_XXS | 1048576 | 8192 | 32768 | 673.1 / 620.9 | 46.3 / 59.9 | 2940 | 3516 / 3556 |
| gpt-oss-20b-Q4_K_M | 131072 | 8192 | 32768 | 1652.6 / 738.1 | 56.2 / 53.1 | 1908 | 3718 / 3336 |
| Inkling-2-Mini-UD-IQ1_S | 1048576 | 97536 | 32768 | 761.6 / 221.8 | 78.7 / 16.4 | 6892 | 4172 / 16918 |
| Qwen3.5-9B-Q5_K_M | 262144 | 151808 | 116992 | 1842.6 / 3097.5 | 47.9 / 75.9 | 588 | 1937 / 1210 |
| Llama-3.2-3B-Instruct-Q4_K_M | 131072 | 77824 | 68864 | 5573.0 / 4848.6 | 127.2 / 162.7 | 286 | 516 / 530 |
| gemma-4-E4B_q4_0-it | 131072 | 131072 | 123392 | 4390.3 / 4926.6 | 133.6 / 105.5 | 372 | 703 / 737 |
| Mistral-7B-Instruct-v0.3-Q4_K_M | 32768 | 32768 | 32768 | 3591.1 / 3611.7 | 94.1 / 101.5 | 567 | 1062 / 1045 |

| Modelo | Pesos CUDA U / A (MiB) | Pesos host A (MiB) | Contexto A (MiB) | Cómputo CUDA A (MiB) | Capas solicitadas al runtime A | Plan A (s) | Entrada exacta mayor, serie preliminar |
|---|---:|---:|---:|---:|---:|---:|---:|
| Qwen4 | 10049.61 / 8477.6 | 13360.6 | 863.1 | 258.9 | 42 | 30.9 | 24546 |
| GPT-OSS | 10019.67 / 7862.5 | 3211.4 | 1536.0 | 239.6 | 25 | 40.6 | 24574 |
| Inkling | 7158.57 / 990.7 | 6402.5 | 5379.2 | 3228.3 | 43 | 7.8 | 807 |
| Qwen3.5 | 5595.78 / 5595.8 | 666.9 | 3706.2 | 315.6 | Auto | 4.2 | 5755 |
| Llama | 1918.35 / 1918.4 | 308.2 | 7532.0 | 170.9 | Auto | 3.0 | 3346 |
| gemma | 2696.06 / 2696.1 | 2730.0 | 6748.0 | 295.0 | Auto | 2.9 | 5802 |
| Mistral | 4097.52 / 4097.5 | 72.0 | 4096.0 | 74.0 | Auto | 0.2 | 1626 |

La primera serie usó 25 % y 75 % en Qwen4 y GPT-OSS y 5 % en el resto. Hubo tres repeticiones medidas por ocupación después del calentamiento, con 27/27 recuperaciones correctas. Una repetición puede reutilizar prefijo. El máximo de entrada de esta tabla corresponde a esa serie y no sustituye la evidencia histórica de Qwen3.5 con 121578 tokens. No se midieron ancho de banda PCIe, número individual de expertos residentes, picos físicos por etapa ni consumo del proceso de referencia. Los buffers del registro son asignaciones de llama.cpp, no contadores de memoria física. Los ficheros de evidencia separan versiones del ejecutable.

## Validación después de ajustar el mínimo

La serie de 007e58c midió las asignaciones reales, la calidad y los tiempos de ejecución por separado. Una recuperación por configuración, tres marcadores distribuidos y coincidencia exacta de JSON. No es una prueba de estabilidad ni del último token utilizable.

| Modelo | Contexto pedido | Asignado | Entrada | Salida | Calidad | TTFT (s) | Decode (tok/s) | HTTP (s) |
|---|---:|---:|---:|---:|---|---:|---:|---:|
| Qwen4 | Auto | 32768 | 31103 | 36 | PASS | 30.01 | 55.41 | 30.69 |
| Qwen4 | 65536 | 65536 | 32749 | 36 | PASS | 36.64 | 49.66 | 37.39 |
| GPT-OSS | Auto | 32768 | 31126 | 83 | PASS | 28.62 | 43.93 | 30.59 |
| GPT-OSS | 65536 | 65536 | 32759 | 132 | PASS | 43.69 | 33.81 | 47.69 |
| Inkling | Auto | 11520 | 1528 | 192 | FAIL | 1.47 | 83.55 | 3.79 |
| Inkling | Auto | 9728 | 1528 | 287 | PASS | 1.53 | 79.11 | 5.18 |

La matriz de 9172543 midió sin asignar pesos 4096, 8192, 16384, 32768, 49152, 65536, 98304 y 131072 en Qwen4 y GPT-OSS con F16. Los 16 planes dieron estimated_fit. La RAM estimada de Qwen4 pasó de 12,21 a 15,48 GiB y la de GPT-OSS de 1,57 a 7,75 GiB. El límite explícito de 131072 en server_config.cpp y model_manager.cpp bloquea 196608 y 262144 para Qwen4. GPT-OSS declara 131072 nativos. Los ensayos a 98304 y 131072 quedan pendientes de carga y generación. Ningún valor estimado se convirtió en validated_max_context_length.

[Alta ocupación](architecture/evidence/high-1213-conventional.json) · [Inkling](architecture/evidence/inkling-1213-conventional.json)

Con la política final, Inkling mantuvo 7158,6 MiB de pesos en GPU en la prueba de 11520. Falló al consumir los 192 tokens de salida. En otra carga, con 9728 de contexto automático y presupuesto de 512, terminó con stop tras 287 tokens y acertó los tres marcadores. Cambiaron dos condiciones y faltan repeticiones controladas. Para la misma tarea, Qwen4 y GPT-OSS alcanzaron 65536 asignados. En esta primera serie se limitó la ocupación alta a las ventanas de 32768.

## API Keys

La [auditoría, contrato y recuperación](architecture/API_KEYS.md) describe las restricciones de delegación, revisión, estados y almacenamiento. Desktop 1.0.8 añade una página WinUI que separa las claves de conexión y las que gestiona el servidor. Incluye perfiles, selección granular, ACL, vigencia, búsqueda, actividad y confirmación. Se probó el catálogo y el editor en Windows, con un servidor de prueba local y una identidad sintética. Se revisaron el [selector](architecture/evidence/keys-modelos.jpg) y la [actividad](architecture/evidence/keys-actividad.jpg) en la sesión aislada. No se capturó ningún secreto.

[Catálogo](architecture/evidence/keys-catalogo.jpg) · [Editor](architecture/evidence/keys-editor.jpg) · [Contratos de seguridad](architecture/evidence/keys-1213.json)

La serie de seguridad repetida tras 007e58c pasó 18/18 por backend, las pruebas TLS aisladas 28/28 por backend y CTest convencional 13/13 por backend. Los ensayos con junctions y el generador OpenSSL se ejecutaron fuera del sandbox tras los errores de acceso. Una primera corrida CPU usó un ejecutable previo a la recompilación y falló tres comprobaciones nuevas. Se repitió una vez terminado el enlace. El contrato de concurrencia lanza dos PATCH con igual revisión, comprueba 200 y 409 y suspende tras detectar dos solicitudes activas en la contabilidad. En CPU y CUDA el SSE y la segunda solicitud terminaron, la nueva autenticación fue rechazada y quitar el permiso de inferencia produjo 403. El contador de activas no informa por sí solo de la posición exacta en la cola.

Se verificaron en local el [tema claro](architecture/evidence/keys-claro.jpg) y el [periodo personalizado](architecture/evidence/keys-periodo.jpg). Quedan pendientes HTTPS remoto en Desktop, validación visual de grandes catálogos, otros tamaños de ventana y pérdida de red durante una operación. No se añadió eliminación física, transición con dos secretos vigentes, agregación de errores por clave ni detalle exhaustivo por experto. El catálogo usa el estado actual y la actividad real por credencial. Se documentaron los clientes externos sin ejecutar cada ejemplo. No se probaron credenciales del usuario.

## Seguimiento del plan existente

Se mantienen las 18 fases y la [evidencia anterior](CONTINUATION_1213_ENGINE.md). DEFERRED_BY_USER se aplica a MTP y DFlash2, auxiliares, vocabulario del drafter, profundidad adaptativa, proyección reducida, checkpoints y restauración especulativos, selección de especulación y nuevas validaciones experimentales. MTP sigue apagado por defecto. DFlash2 queda fuera de producción.

| Fase original | Estado convencional y siguiente verificación |
|---|---|
| 1 Auditoría | PARTIAL. Se identificaron los binarios locales. Falta otra máquina |
| 2 Split GGUF | PARTIAL. Qwen4 en dos partes. Falta recuperación de altas incompletas |
| 3 Compatibilidad | PARTIAL. Siete familias con la misma tarea. Faltan formatos restringidos |
| 4 Ciclo de vida | PARTIAL. Falta presión variable sostenida |
| 5 Registro | PARTIAL. Faltan fronteras por tarea y cuantización |
| 6 Selección | PARTIAL. Se corrigió la salida prematura. Faltan Low Memory y comparación por perfil |
| 7 Contexto | PARTIAL. Faltan ocupaciones y tareas multivuelta |
| 8 Prefix caching | Aislamiento convencional y restauración previa verificados. Falta medir edición parcial y coste de captura. Auxiliares aplazados |
| 9 Razonamiento | PARTIAL. JSON estricto y herramientas por arquitectura siguen abiertos |
| 10 Memoria | PARTIAL. Falta instrumentación de picos y transferencia |
| 11 Diagnóstico API | Estimación y asignación diferenciadas. Falta desglose de expertos residentes |
| 12 Catálogo Desktop | Catálogo convencional existente y selector de ACL. Se comprobó el selector con un modelo de prueba. Catálogo auxiliar aplazado |
| 13 Diagnostics Desktop | PARTIAL. Pendiente revisión visual con TLS |
| 14 Permisos | PARTIAL. Edición y concurrencia verificadas. Faltan pruebas remotas y de desconexión |
| 15 Acceso privado | PARTIAL. Sin Mac físico para Studio y SSE |
| 16 Benchmarks | PARTIAL. Sin atribución a kernels o perfil PCIe |
| 17 Estabilidad | PARTIAL. Sin corridas de 8 y 24 h |
| 18 Cierre | PARTIAL. Persisten criterios convencionales |

## Reproducción

Usa archivos de salida nuevos y los modelos originales. Los contratos escriben en directorios aislados. La prueba de TLS crea certificados temporales sin instalarlos. El servidor de referencia debe proceder de la instalación local.

~~~powershell
$m = 'C:/Users/adal_/AppData/Local/AlfredServer/models'
$env:ALFRED_TEST_MODEL_DIR = $m
$s = 'out/final-server-cuda/alfred-server.exe'
python tests/reference_fit.py C:/Users/adal_/.unsloth/llama.cpp/build/bin/Release/llama-server.exe $m out/replay-reference.json
python tests/conventional_fit.py $s $m out/replay-auto.json
python tests/conventional_fit.py $s $m out/replay-estimates.json --matrix
python tests/conventional_fit.py $s $m out/replay-high.json --high
python tests/conventional_fit.py $s $m out/replay-inkling.json --only Inkling --max-tokens 512
$f = (Get-ChildItem $m -Recurse -Filter 'Qwen4*00001*.gguf').FullName
python tests/advanced_inference_validation.py --server $s --model-dir $m --gguf $f --output out/replay-retrieval.json --contexts 0 --occupancies .25,.75 --gpu-layers -1 --profile auto --cache f16 --skip-error-recovery --repetitions 3 --max-tokens 192
$l = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
python tests/key_stream_contract.py $s $l out/replay-sse.json --backend cuda
python tests/security_contract.py $s out/replay-keys.json cuda
python tests/private_tls_contract.py --native --server $s --openssl 'C:/Program Files/Git/usr/bin/openssl.exe' --output out/replay-native.json
~~~

[Auto y asignación](architecture/evidence/auto-1213-conventional.json) · [Referencia](architecture/evidence/reference-1213-conventional.json) · [Recuperación preliminar](architecture/evidence/retrieval-1213-conventional.json) · [Matriz sin asignar pesos](architecture/evidence/matrix-1213-conventional.json)

Para revertir el código, compila 9919647 de Server y d2afb61 de Desktop en directorios separados. Antes de usar una versión anterior revisa los privilegios y sigue las precauciones de la guía de credenciales. No se modificó la instalación habitual.
