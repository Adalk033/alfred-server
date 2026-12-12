# Alfred · Ejecución del 12 de diciembre

Seguimiento parcial de [las 18 fases](../MASTER_PROGRESS.md). No se han cambiado los pesos, las claves, la configuración del servidor instalado, el firewall ni los certificados. Los servidores temporales se configuraron offline en loopback. Se conservaron las ramas y no hubo push.

## Base experimental

RTX 5070 de 12 227 MiB, 2063 MiB en uso en la observación inicial, driver 621.01, nvcc 13.5.37, CMake 4.2.3 y Visual Studio 18 2026. La caché CUDA especifica 120a. El [inventario](architecture/evidence/inventory-1212.json) cubre los ocho archivos de siete modelos y el ejecutable instalado. Los dos SHA-256 de Qwen4 coinciden con la recuperación documentada. Sus 23 396 782 368 bytes impiden la residencia íntegra de los pesos en esa VRAM. La distribución real depende de la asignación de buffers.

## Razonamiento, almacenamiento y administración

El GGUF de GPT-OSS interpola texto libre después de Reasoning y usa medium si no se especifica. Ese comportamiento generaba falsos positivos en el sondeo de llama-common. El [contrato del modelo](https://huggingface.co/openai/gpt-oss-20b) define low, medium y high. En 9e4d8e7 se identificó la cabecera del sistema Harmony y se comprobó el render de cada nivel. El validador existente rechaza none antes de generar, incluso con streaming. La [prueba CPU](architecture/evidence/harmony-cpu-1212.json) contiene tres repeticiones por nivel y dos rechazos. No demuestra que se haya aislado el motivo interno de cada fallo histórico del parser. El banco avanzado omite el campo por defecto y conserva los valores explícitos.

El commit 7a23ffc suma los bytes pendientes de trabajos en cola y activos bajo el bloqueo de Model Manager. Al pausar se libera la reserva y al reanudar se recalcula. Se mantiene un margen de 1 MiB y se revisa el fragmento al guardar progreso. Una reserva es lógica, el sistema operativo no inmoviliza bloques. La publicación aún usa rename. No hay copia transaccional entre volúmenes ni pruebas de fallo eléctrico. El contrato incluye una transferencia simulada que consume el espacio necesario para otra.

Los commits dc38f96 y cf7d947 incorporan latencias, identidad de ejecutable y distinción de asignaciones efectivas al registro limitado a 16 entradas. Las mediciones anteriores sin hash quedarán obsoletas. El selector continúa usando la mediana de decode para cargas cortas compatibles. [Calibración CPU con Llama](architecture/evidence/calibration-final-1212.json) verifica cinco muestras, persistencia, permisos, cancelación, invalidación por hilos y prioridad del contexto explícito. Las cifras durante compilación no se usan para recomendar perfiles.

Desktop 83b5d63 y a3e8054. El catálogo conserva revisiones simples y rutas GGUF en enlaces tree, blob y resolve. Rechaza rutas codificadas y caracteres fuera del subconjunto admitido. El cliente consulta exclusivamente el catálogo de Server, que resuelve la revisión inmutable. Las revisiones con barras quedan pendientes. La selección no inicia descargas. Los incrementos de temperatura, Top P y repetición pasan a 0,01. Min P ya lo usaba. La carga de valores todavía redondea a cuatro decimales. El monitor usa snapshots del servidor, descarta refrescos superpuestos y cancela al salir. Intervalo inicial de diez segundos o selección manual de 5, 10, 30 o pausa. No se añadió historial de prompts. El contrato de cliente requiere PDFium con el digest de scripts/fetch-pdfium.ps1. Falló sin la biblioteca y pasó 7/7 al incluir la copia local verificada.

## Unsloth v0.1.933-beta — Differential Analysis and Integration

Comparación Git de 6c8dd01a1ef6a22d9e4933263d478d32036b1a2c a [339a5c8d1218c3ce7ba711466228466c8357ea16](https://github.com/unslothai/unsloth/tree/v0.1.933-beta). Checkout sin cambios en dcc1c4ed6c. Studio bajo AGPL-3.0 se consultó como referencia. El ejemplo compilado por 525d410 pertenece a llama.cpp bajo MIT. No se enlazó Studio. En studio/backend/utils/llama_cpp_update.py el marcador de instalación y get_installed_llama_version identifican el binario del fork unslothai/llama.cpp. El tag de Studio por sí solo no identifica el ejecutable activo. No se verificó una instalación activa de Studio ni una causa de ralentización tras actualizar.

| Cambio y componente | Condiciones, integración y decisión |
|---|---|
| b2cb19b42c, studio/backend/core/inference/llama_cpp.py | _auto_dflash_spill_predicted suma VRAM libre y comprueba que bytes previstos por 1,1 superen la memoria libre y que los bytes previstos no excedan 1,25 veces la memoria libre. Es predicción, no telemetría de residencia. Qwen4 con derrame usa profundidad MTP 3 frente a 2 de otros MoE. DEFERRED para la política de Alfred. |
| 368d1dc5a0, mismo archivo | _embedded_mtp_pays_ctx y márgenes de 65536 y 32768 para contexto automático. DEFERRED. No se recortó historial ni contexto solicitado. |
| 8834b2273e, mismo archivo | Qwen4 CUDA conserva F16 si permite 131072. F16, Q8_0 y Q4_0 manuales ALREADY_AVAILABLE. Selección por calidad y coste pendiente. |
| 2f82b17c98, mismo archivo | Microbatch del drafter DFlash o DSpark para el ajuste. BLOCKED_BY_DEPENDENCY para DFlash2. |
| 585c1d67e1, studio/frontend/src/features/monitor/use-live-monitor.ts | Polling con temporizador al finalizar y pausa. IMPLEMENTED_PENDING_VALIDATION en Desktop para frecuencia y pausa. Sin medición de CPU, tráfico, TTFT ni historial por GPU. |
| 9764ebabf4, studio/backend/hub/utils/download_reservations.py | Reservas para descargas concurrentes. IMPLEMENTED_AND_VALIDATED en la admisión simulada de Server. Falta validación física entre volúmenes. |
| c28c8dada9, studio/frontend/tests/sampling-hundredths-step.test.ts | Incrementos finos en Desktop. IMPLEMENTED_PENDING_VALIDATION visual. |
| de723edde8, studio/frontend/src/features/hub/lib/search-text.ts | Reconocimiento de enlaces. IMPLEMENTED_AND_VALIDATED en el parser de Desktop para el subconjunto documentado. Falta consultar un repositorio real desde la interfaz. |
| 75d1181f1b, studio/backend/core/inference/mlx_qwen4_moe.py | patch_qwen4_moe integra rutas de mlx_lm y mlx_vlm y selección de operaciones fusionadas. NOT_APPLICABLE en el runtime CUDA. |
| d23c991f5d, de4bc67f48 y db9731e0ab, backend de Studio | Profundidades Metal para Qwen4 y atención de Inkling. NOT_APPLICABLE en Windows CUDA. MLX requiere un motor diferente, fuera de alcance. |

La predicción de Studio resta del tamaño GGUF los bytes de entradas que prevé fijar en host, acota la diferencia a cero y suma 1 GiB de margen para KV y, si existe, el proyector. Filtra las GPU seleccionadas y puede sumar a la memoria libre la asignación recuperable del proceso anterior. El umbral de 1,25 acota una franja de derrame leve. No se ha usado el tamaño del archivo como medida directa de VRAM ocupada.

El monitor de Studio consulta /api/system/live y datos del sistema con antigüedad de GPU limitada por el intervalo de consulta. live-history.ts permite ventanas de 1, 5 y 15 minutos. Alfred reutiliza /api/v1/system/status, resources y settings, más modelos y descargas según permisos. Todavía no guarda series históricas del monitor. Las reservas de Studio coordinan procesos mediante filelock. Alfred serializa la admisión en el proceso propietario de su registro y reconstruye los compromisos desde los trabajos persistentes. Una futura versión de macOS tendría que presupuestar memoria unificada, validar el backend Metal y medir el rendimiento en el dispositivo. La Mac sigue como cliente remoto.

No hay series A/B equivalentes que demuestren ganancias de velocidad, memoria o calidad por los cambios específicos de Studio. Las rutas de entrenamiento y Transformers no intervienen en este servidor GGUF. Las referencias del fork [filtrado del vocabulario](https://github.com/unslothai/llama.cpp/pull/538) y [entradas DFlash2](https://github.com/unslothai/llama.cpp/pull/544) no se trasplantaron. El modelo principal conserva el vocabulario completo.

### Dependencia opcional DFlash2

Metadatos LFS de [unsloth/Qwen4-35B-A3B-GGUF](https://huggingface.co/unsloth/Qwen4-35B-A3B-GGUF/tree/3260a77d6f04ad2a5b227b1915b6a1d148140fad/MTP). Revisión 3260a77d6f04ad2a5b227b1915b6a1d148140fad. No se descargaron pesos.

| Archivo | Bytes | SHA-256 |
|---|---:|---|
| MTP/dflash-Qwen4-35B-A3B-Q4_K_M.gguf | 240357440 | 6105d5449d575c797247cd624b72fe8c36f5507d371285ce1036a902edb8b4ca |
| MTP/dflash-Qwen4-35B-A3B-Q8_0.gguf | 431124544 | 641fb7844ce537112ac48b6a73d24dc5069eddb206e8a4f9e2fe21511640546c |

Con autorización, probar primero Q4_K_M. Presupuestar aproximadamente 229 MiB de pesos o 411 MiB para Q8_0 según ubicación CPU/GPU, más activaciones, caché y buffers todavía sin medir. Confirmar extracción de las filas ocultas de Qwen4, comparar aceptación y latencia con MTP a igual contexto, plantilla, semilla y offload. No se garantiza compatibilidad con este GGUF hasta verificar los logits y las salidas.

## Resultados previos a la activación experimental en Server

La [matriz CUDA convencional](architecture/evidence/seven-cuda-1212.json) identifica el ejecutable 13d4e6ae y la primera parte de cada GGUF. Se ejecutó tests/advanced_inference_validation.py por archivo con contexto 4096, ocupación 0,5, retrieval y code, tres repeticiones después de calentar cada caso, --profile auto --gpu-layers -1 --skip-error-recovery. Presupuesto 192 salvo Inkling con 768. No se ejecutaron dos bancos intensivos a la vez. Hubo compilaciones en paralelo con parte de la serie. Los resultados cortos incluyen posibles aciertos de caché y no son velocidades sostenidas. No permiten estimar una mejora respecto al día anterior.

| GGUF | Exactos tras calentamiento | Mediana decode (tokens/s) |
|---|---:|---:|
| Llama 3.2 | 6/6 | 190,19 |
| Gemma 4 | 6/6 | 125,52 |
| Mistral | 6/6 | 112,02 |
| GPT-OSS | 6/6 | 92,35 |
| Inkling | 6/6 | 86,74 |
| Qwen3.5 | 6/6 | 76,63 |
| Qwen4 | 6/6 | 75,28 |

La [serie Harmony CUDA](architecture/evidence/harmony-cuda-1212.json) confirma también 9/9 más dos rechazos con el mismo binario. La [serie sostenida CPU](architecture/evidence/sustained-cpu-1212.json) de Llama 3.2 obtuvo 16,31 tokens/s de mediana con 291 tokens por respuesta. Variación elevada por compilación simultánea. No usar para elegir entre CPU y CUDA. Los [diez ciclos sin pesos](architecture/evidence/cycles-1212.json) terminaron con código cero. El contrato de seguridad offline pasó 13/13. CTest CUDA falló inicialmente en tres pruebas al coincidir con la recuperación de plantillas por CMake. Las tres pasaron con las fuentes restauradas en 1579b025. Las dependencias usadas en el enlace incremental se conservaron en la misma revisión.

La [sonda aislada](architecture/evidence/mtp-cuda-1212.json) compiló examples/speculative-simple desde la dependencia fijada. Con 12 capas CUDA, contexto 4096, temperatura cero y una secuencia numérica en español obtuvo 24,848 / 30,357 / 33,673 / 35,512 tokens/s para profundidades 1 / 2 / 3 / 4. Solo una ejecución por punto. Aceptación del 100 % en una tarea repetitiva, sin evidencia de rendimiento general. El ejemplo de upstream produjo 98 a 100 tokens al solicitar 96 al completar lotes. No se usa para cuotas ni para entregar respuestas HTTP.

## MTP integrado en Alfred Server

El commit 183f332 incorpora la ejecución en memoria en el motor C++ de Alfred. La aplicación no inicia llama-server ni la sonda. Para probar en una configuración aislada se añade `"mtp_draft_tokens": 3` dentro de `resources` antes de cargar. El valor predeterminado es 0 y admite enteros de 0 a 4. Se aplica al servidor de prueba, por lo que conviene aislar el GGUF que se desea probar. No existe activación automática en producción. El plan de carga distingue lo solicitado y lo asignado, y expone el motivo si se descarta MTP. La detección de NextN en metadatos no demuestra que el cabezal se pueda ejecutar.

La primera [prueba HTTP](architecture/evidence/q4-http-3-1212.json) quedó en modo convencional. El código inicial exigía remoción parcial normal. Qwen4 necesita la ventana de retroceso recurrente de llama-common. Se reserva n_rs_seq con la profundidad solicitada en el contexto principal y cero en el auxiliar. Se comprueba el rollback antes de usarlo. El ajuste automático recibe common_fit_extra_model con pesos compartidos. El contexto auxiliar se libera antes del principal. La memoria de pesos de las dos tablas de buffers no debe sumarse dos veces.

Cada solicitud especulativa empieza con estado limpio, sin reutilizar prefijos ni checkpoints de otra petición. El sampler principal decide cada token. Al discrepar se truncan ambas secuencias antes de continuar. El presupuesto limita los candidatos verificables. Los contadores de uso solo reflejan tokens del modelo principal. Los candidatos no utilizados incluyen los descartados al terminar y no equivalen a rechazos individuales. Los tiempos de verificación incluyen la actualización del contexto auxiliar. Los datos agregados de la última generación aparecen en el estado administrativo y en Desktop 0264da9 cuando existe una asignación verificada. No se muestran mientras la inferencia está activa.

### Comparación controlada a contexto 4096

Ejecutable CUDA 30f2d12e, Qwen4 UD-IQ2_XXS, F16 K/V, batch 512, microbatch 256, temperatura 0, semilla 1234, thinking desactivado. Una solicitud de calentamiento y tres medidas con claves distintas. Las cuatro devolvieron el objeto JSON exacto con 378 tokens generados en cada modalidad. La asignación automática informó 42 capas en ambas. El número de capas no determina por sí solo la proporción de pesos en GPU.

| Ejecución | Prefill t/s | Primer token ms | Decode t/s | HTTP ms |
|---|---:|---:|---:|---:|
| [Auto convencional](architecture/evidence/q4-auto-0-1212.json) | 1624,22 | 254,89 | 85,34 | 4707,15 |
| [Auto MTP 3](architecture/evidence/q4-auto-3-1212.json) | 955,50 | 431,93 | 120,30 | 3589,71 |

El decode subió 41,0 % y el tiempo total mediano bajó 23,7 %. El primer token se retrasó 177 ms y disminuyó el prefill. MTP aprovechó 283 de 285 propuestas por respuesta. La tarea de copia favorece la predicción y los datos no justifican habilitarla para toda carga. La [serie manual de 12 capas convencional](architecture/evidence/q4-http-0-1212.json) registró 17,09 t/s y [MTP 3](architecture/evidence/q4-http-3-rs-1212.json) 25,75 t/s. Esas dos series usaron revisiones distintas y hubo compilación concurrente, por lo que no constituyen una comparación controlada.

La [validación de recuperación y código](architecture/evidence/mtp-qa-1212.json) pasó 6/6 a 25 % de ocupación con 12 capas y profundidad 3, con 26 propuestas útiles de 30 en cada respuesta. Pasaron dos desbordamientos, dos desconexiones SSE y las cuatro recuperaciones posteriores. El instante de desconexión no identifica por sí solo la fase de inferencia. Quedan sin validar streaming completo con herramientas, gramáticas complejas, sesiones largas, vocabulario reducido, otras familias y profundidades distintas de tres en la ruta de servicio. No se habilitó selección automática de profundidad, DFlash2 ni nuevos kernels CUDA.

Para repetir con un archivo de salida distinto para cada ejecución:

```powershell
$bin = 'cmake-build-server-cuda/Release/alfred-server.exe'
$root = Join-Path $env:LOCALAPPDATA 'AlfredServer/models'
$q4 = (Get-ChildItem $root -Recurse -Filter 'Qwen4*00001*.gguf').FullName
foreach ($n in 0,3) {
    python tests/sustained_decode.py --server $bin --gguf $q4 --backend cuda --mtp-draft-tokens $n --output "out/repeat-auto-$n.json"
}
python tests/advanced_inference_validation.py --server $bin --model-dir $root --gguf $q4 --contexts 4096 --occupancies .25 --fixtures retrieval,code --repetitions 3 --max-tokens 192 --profile manual --gpu-layers 12 --mtp-draft-tokens 3 --output out/repeat-mtp-qa.json
```

## Caché K/V y residencia

Mismo binario CUDA y protocolo sostenido, con MTP desactivado, 4096 tokens y asignación automática. Cada configuración completó el calentamiento y las tres respuestas medidas con JSON exacto. Los bytes son buffers del dispositivo publicados por llama.cpp, no el pico de memoria ni la memoria total utilizada por el proceso.

| K/V | Contexto CUDA en bytes | Pesos CUDA en bytes | Decode t/s | HTTP ms |
|---|---:|---:|---:|---:|
| [F16](architecture/evidence/q4-kv-f16-1212.json) | 171016192 | 9988326272 | 85,16 | 4714,76 |
| [Q8_0](architecture/evidence/q4-kv-q8_0-1212.json) | 127274752 | 10075423616 | 83,53 | 4798,48 |
| [Q4_0](architecture/evidence/q4-kv-q4_0-1212.json) | 101059072 | 10075423616 | 87,88 | 4550,11 |

El buffer de contexto bajó 25,6 % con Q8_0 y 40,9 % con Q4_0 frente a F16. El planificador también cambió la residencia de pesos. La pequeña diferencia de tiempo entre formatos no aísla el impacto de la cuantización. Se conserva F16 por defecto y queda pendiente medir calidad a mayor ocupación. Para repetir, añadir `--cache f16`, `--cache q8_0` o `--cache q4_0` a tests/sustained_decode.py con profundidad cero.

## Administración, privacidad y recuperación

El [contrato de administración](architecture/evidence/admin-1212.json) aprobó 12 casos con el ejecutable CPU final, perfiles aislados y los servicios reales de Desktop. Incluye modelo cargado por otro cliente, permisos de solo lectura, persistencia de la política al reiniciar y cierre del cliente sin detener el servidor. El script test_migration.py pasó con una base sintética, exportación DPAPI, segunda ejecución idempotente y detección de respaldo corrupto. También se conservaron los casos de [seguridad](architecture/evidence/security-1212.json) y [cliente](architecture/evidence/desktop-1212.json). No se agregaron a Git las bases temporales, claves ni logs sin filtrar.

## Ejecución local y reversión

El [inventario de Release](architecture/evidence/binaries-1212.json) recoge rutas, tamaños y hashes SHA-256 de CPU, CUDA, la sonda y Desktop, incluido el ensamblado administrado. [CTest](architecture/evidence/ctest-1212.json) pasó 12/12 en ambos árboles tras el enlace incremental, unittest de Python 12/12 y ClientContract 7/7. Las series previas identifican sus propios binarios. No se realizó revisión visual ni actualización de la instalación habitual.

La [regresión CUDA final](architecture/evidence/seven-final-1212.json) volvió a ejecutar los siete modelos con MTP desactivado en el ejecutable 30f2d12e. Los 42 casos medidos pasaron tras los calentamientos. Medianas de decode en tokens/s para los casos cortos de extracción y código a 4096: Llama 182,54, Gemma 122,29, Mistral 107,98, GPT-OSS 92,27, Inkling 86,59, Qwen3.5 75,02 y Qwen4 77,30. El banco verificó el hash del archivo inicial antes y después. La comprobación del segundo fragmento de Qwen4 corresponde al inventario independiente.

Rutas desde H:\Projects\Alfreds\alfred-server. CPU en cmake-build-local-cpu\Release\alfred-server.exe y CUDA en cmake-build-server-cuda\Release\alfred-server.exe. Desktop en ..\alfred-desktop\ui\Alfred.UI\bin\x64\Release\net11.0-windows10.0.19041.0\win-x64\Alfred.Desktop.exe. Conservar el directorio de salida completo de WinUI, incluido PDFium. CUDA necesita las DLL del toolkit y un controlador compatible con sm_120a. MSVC x64 y el runtime de Visual C++ deben estar disponibles.

Para compilar desde las fuentes fijadas y validar sin usar la instalación habitual, en PowerShell y con las dependencias de desarrollo del repositorio disponibles:

```powershell
cmake -S . -B cmake-build-local-cpu -G "Visual Studio 18 2026" -DALFRED_CUDA=OFF
cmake --build cmake-build-local-cpu --config Release --parallel 4
ctest --test-dir cmake-build-local-cpu -C Release --output-on-failure
cmake -S . -B cmake-build-server-cuda -G "Visual Studio 18 2026" -DALFRED_CUDA=ON -DALFRED_CUDA_ARCH=120a
cmake --build cmake-build-server-cuda --config Release --parallel 4
cmake --build cmake-build-server-cuda --config Release --target alfred_spec_probe
$env:PATH = "C:\Program Files\NVIDIA GPU Computing Toolkit\CUDA\v13.5\bin\x64;" + $env:PATH
ctest --test-dir cmake-build-server-cuda -C Release --output-on-failure
python tests/headless_smoke.py cmake-build-local-cpu/Release/alfred-server.exe
../alfred-desktop/scripts/build-desktop.ps1 -NoRestore
dotnet run --project ../alfred-desktop/tests/ClientContract -c Release --no-restore -- unit
```

Para actualizar tras autorización, cerrar el proceso que sirve solicitudes, respaldar binarios y datos con el servicio detenido, conservar las ACL y reemplazar solo el conjunto de aplicación elegido. Reiniciar y cotejar binary_sha256, llama_commit y process_id en /api/v1/system/status con system:read. La identidad se calcula una vez al arrancar. Si falla la validación, detener la nueva versión y recuperar el conjunto anterior y su configuración compatible. Omitir mtp_draft_tokens en versiones anteriores. No restaurar una base de datos antigua sobre actividad posterior sin reconciliar los cambios. No se ejecutó este procedimiento en la instalación real.
