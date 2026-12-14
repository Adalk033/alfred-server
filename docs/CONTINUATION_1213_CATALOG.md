# Continuación del 13 de diciembre de 2026 · Catálogo 1.0.9

PARTIAL. El informe anterior vigente es [Discovery](CONTINUATION_1213_DISCOVERY.md). Server partió de 5325d77, posterior al 86eae95 de la cabecera del relevo. Desktop 69083dd (1.0.9), CLI 90ff163 y Unsloth 40163fb94c6d7bc76fc4844352d94d001457b548 permanecen intactos. llama.cpp 1579b02545274244eb159d204218d8dfab37baf0 verificado en el árbol compartido. CMake 4.2.3, VS 18, MSBuild 18.13.1, CUDA 13.5.37, RTX 5070 con controlador 621.01, .NET 11.0.101, Node 26.13.1 y Python 3.12.0.

## IMPLEMENTED · 3f45b6a

El registro ya seleccionaba calibraciones compatibles de esquema 3 para Auto y Performance. El catálogo ignoraba ese dato. inference_service.h y src/server/inference_service.cpp conservan ahora la última asignación al liberar la misma revisión. Orden de consulta en memoria, asignación activa, configuración explícita, historial de sesión, calibración seleccionada y mínimo conservador. Los indicios se acotan al contexto nativo conocido y al techo administrativo. Una nueva inscripción descarta el historial local. La calibración de texto corto tampoco acredita calidad a ventana completa ni disponibilidad actual de memoria. El catálogo no planifica ni carga modelos.

src/server/model_manager.cpp refleja alfred.context como context en la lista administrativa. Si el registro deja de estar disponible devuelve null. Se mantienen el límite de salida de 8192 por defecto, el rechazo explícito y las reglas de inferencia. Cambiaron CMakeLists.txt, ambos README de Server y las pruebas test_model_manager.cpp y discovery_contract.py. No se cambió el contrato requerido por Desktop.

## VALIDATED · CPU Release

[CTest](architecture/evidence/ctest109-cpu.txt) 14/14 en 8,90 s. El primer intento paralelo se bloqueó y la prueba de unión de directorios recibió acceso denegado en sandbox. Se completó la compilación serial y se repitió la suite fuera del sandbox. La prueba unitaria usa una calibración simulada de 86528 y comprueba límites y prioridad manual.

[Prueba HTTP y plugin](architecture/evidence/discovery109-cpu.json) en loopback, base temporal, siete GGUF lógicos, ocho archivos con dos fragmentos Qwen4. Coincidieron ambos catálogos y los límites de discoverAndEnrich en Auto inicial, cambio manual de Llama, reinicio y retorno a Auto. models.dev simulado vacío. Llama pasó de 4096/4095 a 16384/8192 con techo de prueba 16384. Al descargar conservó 16384/8192 como previous_allocation con effective y validated_max nulos. Sin calibración ni historial el primer arranque aún anuncia 4096/4095. No se midió rendimiento de generación.

Reproducción con la caché local de dependencias y el paquete npm cuyo hash comprueba el script.

~~~powershell
cmake -S . -B cmake-build-local-cpu -DCMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE="$PWD/out/discovery109"
cmake --build cmake-build-local-cpu --config Release --parallel 1 -- /nr:false
ctest --test-dir cmake-build-local-cpu -C Release --output-on-failure
python tests/discovery_contract.py out/discovery109/alfred-server.exe "$env:LOCALAPPDATA/AlfredServer/models" out/plugin.tgz out/repeat109.json --cpu
~~~

## Clientes · revisión estática

En Unsloth, studio/backend/routes/providers.py obtiene contexto del listado. En frontend/src/features/chat, sync-external-providers.ts conserva max_output_tokens de conexión y restringe la sincronización específica de capacidades a OpenRouter. provider-capabilities.ts incluye custom entre los proveedores acotados por ventana. Sin límite documentado usa la preferencia de conexión, la ventana servida o de catálogo y finalmente 32768. Sin preferencia ni límite documentado, alcanzar el máximo puede omitir el parámetro. Un valor intermedio superior a 8192 puede provocar el rechazo. El valor original sigue desconocido. stores/chat-runtime-store.ts contempla rememberParamsPerModel y el checkpoint. utils/auto-compaction.ts reserva por defecto 25 %, de ahí 3072 sobre 4096, con umbrales personalizables.

GitHub mostró [21510](https://github.com/unslothai/unsloth/issues/21510) en Backlog sobre niveles por modelo y [17444](https://github.com/unslothai/unsloth/issues/17444) abierta sobre el límite de 32K. El código local ya contempla la ventana para Custom. Eso no acredita que consuma max_output_tokens del listado de Alfred.

El discover.js del paquete 1.0.0 consulta capabilities.reasoning y metadatos externos. No construye variantes desde alfred.capabilities. Esto explica una brecha de descubrimiento, pero falta aislar la decisión final de OpenCode V2. No se encontró opencode en PATH. No se alteraron clientes ni se publicaron variantes universales.

## Continuidad de las 18 fases

Se mantienen PARTIAL las fases 1 a 18 de la tabla del informe anterior. Nueva evidencia para 3, 4, 5, 11 y 17. En 9 y 12 solo se revisó el contrato. PENDING repetir el ciclo en CUDA, probar calibración persistida y su invalidación, medir refresco, identificar el binario V2 y capturar parámetros sintéticos sin contenido ni credenciales. Completar la matriz de seis clientes y siete modelos, verificando variantes, plantillas y streaming. Después retomar Inkling y la progresión de Qwen4 del informe anterior. MTP y DFlash2 siguen DEFERRED_BY_USER. Sin instalador nuevo, despliegue ni push.
