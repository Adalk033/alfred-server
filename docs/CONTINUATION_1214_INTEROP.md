# 14 de diciembre de 2026 · Interoperabilidad de Alfred Server

Continuación de [Catalog](CONTINUATION_1213_CATALOG.md). Base Server eae17a7 con el código 3f45b6a. Se mantuvieron Desktop 69083dd, CLI 90ff163, Unsloth 40163fb94c6d7bc76fc4844352d94d001457b548 y llama.cpp 1579b02545274244eb159d204218d8dfab37baf0. RTX 5070, controlador 621.01, CUDA 13.5.37, 120a. Los binarios Release se compilaron en salidas distintas. No se usaron credenciales del usuario.

## Qué cambió

IMPLEMENTED en 1.0.10. En la base existente se reemplaza una observación por modelo automático al publicar un slot válido de su revisión. Incluye fecha, tamaño por slot, configuración efectiva y distribución observada. Una huella de la identidad de calibración añade revisión del manifiesto, perfil y techo. Abarca hashes ordenados de fragmentos, arquitectura, plantilla, versión, binario, backend, CPU, RAM total, GPU, controlador, VRAM total, KV, batch y microbatch. Se borra al eliminar el registro. Una revisión nueva, incluso de preferencias, invalida de forma conservadora. La importación del mismo archivo sin cambios conserva el manifiesto. Una observación ausente no impide cargar el modelo.

La consulta compara el registro en memoria y los datos del archivo. La lectura del histórico se hace al activar el registro. El orden es slot activo, ventana explícita, historial de sesión, historial persistido compatible, calibración compatible y mínimo. El histórico nunca se entrega al planificador como calibración. La memoria libre cambia y se evalúa de nuevo al cargar. No se certifican ventanas completas. Un cambio de límite de salida actualiza el presupuesto independientemente de la asignación.

Para una ventana inicial de 4096 se conserva el máximo absoluto de 4095 y se recomienda reservar 512 con los valores de fábrica, dejando 3584 para entrada incluida la plantilla. El generador de configuración usa la reserva recomendada cuando el máximo supera media ventana. Los clientes que reserven automáticamente todo el máximo absoluto todavía necesitan adaptar su política. Se mantiene Strict. Un ajuste automático de una petición explícita cambiaría las reservas de cuota, la finalización y el contrato de errores. No se introdujo ese comportamiento.

## Prueba de clientes en Mac

El paquete opencode-dynamic-custom-providers-v2 1.0.0 declara @opencode/plugin 2.0.21. Esa referencia no identifica el ejecutable de la Mac. En dist/v2/discover.js el enriquecimiento puede marcar reasoning. En model.js tanto toNativeModel como la aplicación al modelo copian herramientas y modalidades sin controles de esfuerzo ni variantes. La prueba inyecta reasoning y variants en la entrada del conversor real y verifica la pérdida. [OpenCode V2](https://opencode.ai/docs/models) requiere controles de razonamiento o variantes explícitas. Un booleano de soporte por sí solo no ofrece niveles. La selección de agente puede referenciar un modelo con #variante. El modelo raíz no retiene ese sufijo. settings son opciones del proveedor, body son campos de la petición. Se aplican proveedor, modelo y variante seleccionada en ese orden. reasoningField selecciona dónde leer el razonamiento, no lo activa.

1. En la Mac comprobar la versión y listar el catálogo con una clave de lectura ya disponible en el entorno. Usar el origen HTTPS de confianza en ALFRED_URL sin /v1 y el identificador real de proveedor en PROVIDER. No enviar credenciales al simulador.
2. Cargar una vez cada modelo que se quiera configurar y generar el fragmento desde la raíz del checkout. Revisar los identificadores públicos. No sustituir el archivo completo de OpenCode.

~~~sh
opencode --version
curl -fsS -H "Authorization: Bearer $ALFRED_KEY" "$ALFRED_URL/v1/models" |
  python3 scripts/opencode_models.py "$PROVIDER" > alfred-models.generated.json
~~~

3. En una configuración de prueba conservar el paquete @opencode/ai/providers/openai-compatible y fusionar providers.<id>.models. Si se usa el plugin, habilitar options.providers.<id>.discover=true en su entrada. Por defecto se retira del proveedor si hay modelos explícitos. Con discover=true las entradas explícitas ganan, incluidos los límites. Regenerar tras cambios de política. Con --variants-only se omiten límites y modelos sin controles para conservar el descubrimiento dinámico con discover=true. /reload-models y su alias /refresh-models renuevan el descubrimiento y la caché de models.dev, sin sustituir valores fijados explícitamente.
4. Seleccionar Qwen4 y probar /effort. Para contrastar ejecutar el comando siguiente con MODEL igual al id público y repetir sin #high.

~~~sh
opencode run --model "$PROVIDER/$MODEL#high" "Responde únicamente 43"
~~~

5. En Studio Custom volver a listar los modelos de la conexión y comprobar la ventana. sync-external-providers.ts llama a learnServedWindows tras listar. La clave incluye conexión, URL normalizada y modelo. La sincronización específica de capacidades sigue limitada a OpenRouter. No existe una orden de Server que fuerce la renovación. Verificar la actualización real en la interfaz. Fijar el tope de conexión en 8192 cuando proceda y elegir una salida menor si falta espacio.

Para capturar solicitudes sintéticas, ejecutar python3 tests/client_capture.py en el equipo del cliente. Crear una conexión temporal a http://127.0.0.1:18791/v1 con una clave ficticia, sin herramientas reales, en un proyecto vacío. Usar local/qwen4 y una conversación nueva de prueba. Comparar campo vacío, 512, 4096, 8192 y 16384. Repetir tras reiniciar el cliente y tras recargar. Detener con Ctrl+C. La prueba no reenvía solicitudes. Solo registra una lista cerrada de campos, no cabeceras ni mensajes. Si el cliente bloquea loopback no desactivar sus protecciones.

## Unsloth

tests/studio_selectors.mjs ejecuta las funciones TypeScript de la revisión local sin copiar su implementación al producto. Usa un catálogo externo vacío y un modelo sintético. Con Custom, ventana de 32768 y máximo de conexión vacío, 16384 se serializaría como max_tokens=16384 y al elegir 32768 se omite el campo. El adaptador usa params.maxTokens. Un campo vacío de conexión no fija por sí solo el valor del chat. La prueba no reconstruye el cuerpo histórico. Con un tope explícito de 8192 se limita 16384 a 8192 en el selector. Al aprender una ventana de 4096 el máximo vuelve a seguirla. La activación explícita del estilo reasoning_effort devuelve none, low, medium y high incluso anunciando otro conjunto en alfred. No usar medium con Qwen4 ni suponer que none significa siempre apagado.

Para Chat Completions, la matriz Custom de Studio habilitó temperatura, top_p y penalización de presencia. Deshabilitó top_k, min_p y penalización de repetición en el selector probado.

La memoria usa external::proveedor::modelo-codificado. Las funciones de lib/per-model-params.ts conservan muestreo, semilla, máximo, instrucciones y opciones afines, excluyen maxSeqLength de la repetición individual y no incluyen thinking ni effort en esa lista. Se comprobó una ida y vuelta JSON, otro modelo, memoria deshabilitada y la reducción de 16384 a 8192. followServedWindow ajusta el chat activo sin persistir esa reducción. La restauración completa de la interfaz sigue pendiente.

## Reproducción

Usar PowerShell con las cachés existentes, el paquete verificado out/plugin.tgz y las DLL de CUDA en PATH. Cada salida de prueba debe ser nueva.

~~~powershell
cmake -S . -B cmake-build-server-cuda -DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE="$PWD/out/cuda110fix"
cmake --build cmake-build-server-cuda --config Release --parallel 1 -- /nr:false
ctest --test-dir cmake-build-server-cuda -C Release --output-on-failure
$s="out/cuda110fix/alfred-server.exe"
$m="$env:LOCALAPPDATA/AlfredServer/models"
$env:ALFRED_TEST_MODEL_DIR=$m
$l=(Get-ChildItem $m -Filter 'Llama*.gguf' -Recurse).FullName
python tests/model_contract.py $s out/re-admin.json
python tests/security_contract.py $s out/re-security.json cuda
python tests/key_stream_contract.py $s $l out/re-stream.json --backend cuda
python tests/calibration_contract.py $s $l out/re-cal.json --context 16384 --backend cuda
python tests/private_tls_contract.py --native --backend cuda --server $s --openssl 'C:/Program Files/Git/usr/bin/openssl.exe' --output out/re-tls.json
python tests/discovery_contract.py $s $m out/plugin.tgz out/re-auto.json --cycle
python tests/discovery_contract.py $s $m out/plugin.tgz out/re-bounded.json --cycle --ceiling-16k
python tests/usage_contract.py $s out/re-usage.json
node tests/studio_selectors.mjs ../unsloth
$env:PYTHONPATH="$PWD/out/qa-sdk"
python tests/capture_contract.py
~~~
## Resultados del 14 de diciembre

Primera compilación 8451880, anterior al ajuste del planificador 829086a. [1.0.9 CUDA](architecture/evidence/interop-1214-cuda109v.json), [1.0.10 CUDA](architecture/evidence/interop-1214-cuda110.json) y [1.0.10 CPU](architecture/evidence/interop-1214-cpu110.json) incluyen SHA-256. CTest 14/14 en los tres. En ambos binarios CUDA pasaron administración 7/7, seguridad 18/18, TLS local 35/35 y streaming con suspensión, rotación y cuotas. En 1.0.9 el primer contrato de administración falló al exigir 400 para n_ctx=0. Auto permite cero. Se añadió el control negativo con 511 y se repitió en los dos binarios. El servidor 1.0.9 CUDA se probó con calibración de backend CPU. En 1.0.10 se calibró Llama con ambos backends a 16384, se recuperó como calibration en Auto y se comprobó invalidación al cambiar hilos. Uso y liquidación de cuotas 7/7 en 1.0.10 CUDA.

[Descubrimiento y solicitudes](architecture/evidence/auto-1214.json). La primera serie con techo 16384 obtuvo HTTP 503 al cargar tras liberar Llama. El banco original no registró el siguiente ID. No se atribuye a un modelo o al techo sin evidencia. La repetición se hizo con techo normal 131072, timeout de petición de 600 s, orden de registro variable y registro individual de errores. No hubo errores de carga en las 14 cargas. Se midieron 27 consultas públicas locales con siete registros, incluyendo HTTP y lectura de JSON. Mediana 15,78 ms, rango 7,05 a 29,39 ms. No es una prueba de concurrencia.

| Modelo | Primera carga | Segunda carga | Tras reinicio | Controles efectivos omitidos | Variantes SSE ensayadas |
|---|---:|---:|---:|---|---|
| Qwen3.5 | 93184 | 89600 | 89600 | thinking false | off, on |
| Qwen4 | 32768 | 32768 | 32768 | false y off | off, on, low, high, xhigh |
| Inkling | 31232 | 32000 | 32000 | none | none, minimal, low, medium, high, max, xhigh |
| GPT-OSS | 32768 | 32768 | 32768 | low | low, medium, high |
| Gemma | 103936 | 104192 | 104192 | thinking false | off, on |
| Llama | 61952 | 61952 | 61952 | sin controles | ninguna |
| Mistral | 32768 | 32768 | 32768 | sin controles | ninguna |

Todos empezaron en auto_floor. La descarga conservó previous_allocation y el reinicio recuperó persisted_allocation con effective y validated_max nulos. Reducir el techo a 8192 invalidó las siete referencias. Se verificó también cambio de batch, selección manual a 8192 y retorno a Auto. El cambio de batch fue posterior a la invalidación, por lo que no demuestra su causa aisladamente. La comparación administrativa y pública usó el mismo registro en cada estado. Pendiente reproducir cambios físicos de GPU y pesos, sin alterar archivos del usuario.

De 31 peticiones sintéticas directas a Alfred, 29 finalizaron con stop. Una de ellas, Mistral, no devolvió exactamente 43. Las otras dos fueron los rechazos esperados de 8193 y 16384 en Qwen4. Los 19 flujos SSE de variantes terminaron con uso y [DONE] y devolvieron 43. El generador usó capacidades del motor después de cargar. En Inkling none hubo razonamiento separado. En Gemma on no apareció en esta tarea. Qwen4 on resolvió high, y low, high y xhigh consumieron 13 tokens cada uno. La aceptación del control no demuestra un cambio de calidad ni un presupuesto exacto. No se modificó la plantilla ni se guardó razonamiento.

En el perfil sin preferencias, Qwen4 usó legacy_default para false/off y server_defaults para la salida 512. Se comprobaron 512, 4096 y 8192 explícitos. Las preferencias válidas del cliente prevalecen sobre las persistidas, sujetas a compatibilidad y límites. En muestreo se superponen recomendaciones del perfil, metadatos GGUF y preferencias sobre la base de Server. La política de thinking depende de controles de plantilla y acoplamiento con el esfuerzo. No se cambió globalmente por una tarea aritmética. El diagnóstico por petición sigue en alfred.configuration.

[Captura y selectores](architecture/evidence/clients-1214.json). El SDK OpenAI 3.63.0 y curl enviaron solicitudes al simulador. Se comprobó un nulo explícito, límites con nombres distintos, opciones anidadas, datos ocultos y el conteo de herramientas. Los cuerpos de las variantes se enviaron desde Python al Server real. No se ejecutaron las interfaces remotas. El esquema de los catálogos es aditivo. Desktop ya lee contexto efectivo, estimaciones, calibración y máximos de plan, aunque no presenta aún la nueva procedencia histórica. Se mantiene 1.0.9.

### Matriz incremental de clientes

Esta tabla cruza los siete modelos de la tabla anterior con los seis clientes. V indica VALIDATED solo para el recorrido precisado a continuación, L indica SUPPORTED_WITH_LIMITATIONS y P indica PENDING. Los resultados de SDK anteriores se conservan en [Discovery](CONTINUATION_1213_DISCOVERY.md). No se han repetido contra 1.0.10.

| Modelo | Desktop | CLI | OpenCode | Studio | SDK previo | curl real 1.0.10 |
|---|---|---|---|---|---|---|
| Qwen3.5 | V | V | L | P | V | P |
| Qwen4 | P | P | L | L | V | P |
| Inkling | V | V | L | P | V | P |
| GPT-OSS | P | P | L | P | V | P |
| Gemma | P | P | L | P | V | P |
| Llama | P | P | L | P | L | P |
| Mistral | P | P | L | P | L | P |

OpenCode solo acredita el plugin para límites y la conversión sin variantes. Studio solo acredita selectores para una conexión sintética. El SDK previo cubre streaming, controles detectados, herramientas y JSON. Mistral rechazó herramientas (UNSUPPORTED en esa prueba). Llama falló continuación y JSON anidado. Para cada cliente queda PENDING la matriz completa de 1.0.10 con permisos, sampling, herramientas, JSON y compactación. Las variantes sin controles de motor permanecen fuera del generador.

[Contrato CPU con tres clientes](architecture/evidence/cross-1214.json) 10/10 sobre 8451880. Se usaron claves temporales distintas para SDK 3.63.0, CLI 0.5.0 y servicios de producción de Desktop mediante el ejecutable de pruebas. Se comprobaron Inkling y Qwen3.5 con 4096, parámetros aislados, titularidad de uso, denegación de parada, descarga por inactividad y reinicio. No fue una prueba visual. Reproducción con ALFRED_TEST_BACKEND=cpu, ALFRED_TEST_AUTO_PLACEMENT=1, ALFRED_TEST_MODEL_DIR y PYTHONPATH del bloque anterior.

~~~powershell
python tests/cross_client_contract.py --server out/cpu110/alfred-server.exe --cli ../alfred-cli/src/cli.js --desktop-contract ../alfred-desktop/tests/ClientContract/bin/Release/net11.0-windows10.0.19041.0/ClientContract.dll --output out/re-cross.json
python tests/summary_contract.py out/cpu110fix/alfred-server.exe $l out/re-summary.json
~~~

El cliente sigue siendo responsable de resumir. En CPU con Llama, tests/summary_contract.py repitió 301 tokens con 300 reutilizados, reemplazó el historial por un resumen de 65 y reutilizó 30. Otra clave reutilizó cero y obtuvo la misma respuesta. Tras recortar a 45 se rechazó otro mensaje excesivo con context_length_exceeded y se comprobó recuperación. Falta combinar la compactación automática del cliente con el cambio de modelo. No se guardaron mensajes ni estados de conversación.
## Corrección de Auto con techo reducido

[Repetición con techo de 16384](architecture/evidence/limited-before-1214.json) sobre 8451880. Fallaron con HTTP 503 las dos cargas de Qwen4 y las dos de GPT-OSS. Al obtener un ajuste inicial de 4096, search_current_memory probaba 32768, 16384 y 8192. Solo filtraba por ventana nativa. El primer candidato excedía la política, por lo que la validación lanzaba invalid_argument antes de probar 16384 o conservar el ajuste inicial. El commit 829086a limita los candidatos al menor entre la ventana nativa y la administrativa. No cambió el validador ni se amplió la política del usuario.

[CPU final](architecture/evidence/final-1214-cpu110fix.json) y [CUDA final](architecture/evidence/final-1214-cuda110fix.json) del commit 829086a. CTest 14/14 en cada backend. La prueba de resumen en CPU volvió a pasar. Sobre CUDA se repitieron administración 7/7, seguridad 18/18, TLS 35/35, uso 7/7, claves y streaming y calibración con persistencia e invalidación. Las ejecuciones anteriores al ajuste se mantienen separadas.

[Repetición corregida](architecture/evidence/limited-after-1214.json). Pasaron 14 cargas. Los siete modelos recuperaron exactamente 16384 como referencia histórica al reiniciar. El segundo reinicio con techo 8192 descartó las siete referencias. La mediana de 27 consultas locales fue 14,081 ms. Las 19 variantes de streaming aplicaron los controles solicitados, con [DONE] y uso. Se mantuvieron los dos rechazos esperados de presupuesto y la discrepancia de texto de Mistral. Las ventanas de la tabla sin techo reducido corresponden al binario anterior 8451880. El recorrido final de siete modelos corresponde al techo de 16384. Usar únicamente el instalador del directorio 20261214-102427-3ce685. La primera compilación de prueba del día quedó marcada como sustituida.

## Instalador de prueba

Server 1.0.10, código 829086a, Windows x64 CUDA 120a. Ejecución de ./installer.ps1 -Backend cuda -CudaArchitecture 120a -SkipBuild -OfflineDependencies con el Release probado. Inno Setup completó la compilación. El ejecutable del payload confirmó la versión, arrancó con --help y coincide por SHA-256 con el sometido a las pruebas. No se instaló.

- Ruta local `out/installers/20261214-102427-3ce685/Alfred-Server-v1.0.10-win-x64-cuda-sm120a-setup.exe`
- SHA-256 del setup `100A276D320194D932AE2CF327F23ABD899559F7BA50454D8C1B06B2D86114E0`
- SHA-256 del ejecutable `E717B6B50C89C39BF94F1C098D8F5E31387CC70B378569F7C76B5138758B6FE8`

Para actualizar, detener Server, conservar una copia privada de configuración y base con el proceso detenido, verificar el hash del setup y ejecutarlo con el mismo usuario. Confirmar la versión, la salud y los modelos antes de conectar la Mac. No se necesitan pesos nuevos. Para revertir, detener el proceso y volver a instalar la versión previa de confianza (1.0.8 según el último dato de instalación). Si hace falta restaurar datos, usar la copia correspondiente con el servidor detenido y considerar cambios de claves y cuotas posteriores a la copia. No mezclar bases activas.

## Continuidad de las 18 fases

Se mantienen PARTIAL las fases 1 a 18 del [cuadro anterior](CONTINUATION_1213_DISCOVERY.md). Avanzaron 1–5 con inventario, carga, persistencia, calibración y regresiones. En 6 y 7 se comprobó que Auto recalcula el contexto. En 8 se probaron resumen e aislamiento. En 9 y 11 hubo peticiones y diagnóstico de origen. En 10 y 16 se midió planificación de Inkling. En 12 y 13 se mantuvo la compatibilidad aditiva. En 14 y 15 pasaron pruebas de permisos, cuotas y TLS. En 17 y 18 se añadió evidencia y empaquetado de prueba.

PENDING verificar OpenCode y Studio desde la Mac, aislar la salida de Mistral y la ausencia de razonamiento separado en Gemma. Falta el recorrido completo de Desktop y CLI y la estabilidad prolongada. MTP y DFlash2 continúan DEFERRED_BY_USER.
## Inkling · memoria de cómputo

[Estimación CUDA 1.0.10](architecture/evidence/inkling-1214.json) obtenida con python tests/conventional_fit.py $s $m out/re-ink.json --matrix --only Inkling. Con F16, batch 512 y microbatch 256, swa_full=false, el salto de 65536 a 98304 cambia la distribución.

| Contexto | Pesos GPU MiB | Contexto GPU MiB | Cómputo GPU MiB | Pesos host MiB |
|---:|---:|---:|---:|---:|
| 16384 | 7159 | 716 | 396 | 235 |
| 32768 | 7159 | 1228 | 394 | 235 |
| 49152 | 6621 | 1740 | 394 | 772 |
| 65536 | 6064 | 2252 | 394 | 1329 |
| 98304 | 2019 | 3276 | 3481 | 5374 |
| 131072 | 991 | 3762 | 3355 | 6402 |

En ese salto el cómputo estimado aumenta 3087 MiB y el contexto 1024 MiB. La revisión fijada de src/models/inkling2.cpp construye el sesgo relativo con ggml_mul_mat y lo entrega a build_attn. La tabla no identifica por sí sola el tensor responsable ni mide picos. Siguiente experimento, localizar el umbral entre 65536 y 98304 con colocación controlada y repetir con microlotes de 32 y 128 antes de cambiar la política. Conservar la comparación de calidad y lectura inicial del informe anterior. No se copió código externo ni se cambió llama.cpp. Sigue después Qwen4 a 98304 y 131072 con ocupación creciente.
