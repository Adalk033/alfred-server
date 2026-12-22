# Actualización Alfred · 20 diciembre 2026

Continuación vigente: [21 de diciembre, OpenMP causal, fases y Muse](CONTINUATION_1221_OPENMP_PHASES_AND_MUSE.md).
Los resultados conservados debajo son históricos y no sustituyen las nuevas
identidades, mediciones ni pendientes.

Actualización posterior: [acceso, Muse y A/B Qwen4](CONTINUATION_1220_ACCESS_MUSE_AND_QWEN_RECOVERY.md).
Resuelve acceso de Muse, aplica Auto solo a ese modelo por autorización, añade
mediciones finales, identifica OpenMP como confusor y obtiene trazas CUDA. Los
bloqueos descritos debajo se conservan como histórico de su momento, sin cambiar
los criterios originales de18 fases ni sustituir resultados posteriores.

Estado: PARTIAL. Esta intervención no certifica Server 1.0.18 ni Desktop 1.0.13.

## Instrucción del usuario sobre modelos

El usuario indica que Muse-Glimmer-1.5-30B-UD-IQ2_XXS.gguf ya está descargado y pesa aproximadamente 10 GB. Por instrucción explícita del usuario NO descargar otro modelo, otra cuantización ni proyector. El tamaño es declarado por el usuario; no se ha verificado su hash. La enumeración del directorio models/dl_eb34b9096457963c devuelve acceso denegado, también con ejecución ampliada.

## Investigación vigente

- Qwen4: se inició una nueva sonda del binario final CUDA SHA-256 bde33dfc7681bf121b5edbb35094353894bb500022bcdd93498a7f1fdd43685f, contexto 4096, GPU layers 12, batch 512, microbatch 64, KV F16, cinco muestras y held-out. Evidencia: out/iteration1220-qwen4-final.json. Resultado: BLOCKED al cargar, HTTP503 model_load_failed; no se ejecutaron las cinco muestras ni el held-out. No hay nuevas cifras de rendimiento. El -26,96% histórico pertenece al binario intermedio: no demuestra la misma regresión en el final.
- Unsloth: la [release oficial v0.1.939-beta](https://github.com/unslothai/unsloth/releases/tag/v0.1.939-beta) identifica f1476d3 y anuncia cambios de frecuencias NVIDIA Windows y batch Qwen4/Inkling. Son pistas, no causalidad ni evidencia local. No se copió código Studio. Git ls-remote falló por resolución DNS; SHA completo y auditoría diferencial pendientes.
- Glimmer: el pin local reconoce muse-glimmer en src/llama-arch.cpp. Eso no certifica carga, razonamiento, herramientas o calidad. La [PR 35153](https://github.com/ggml-org/llama.cpp/pull/35153) incorpora proyector de imágenes/video; no demuestra soporte textual ni multimodal completo en Alfred. No se alteró el pin.
- LiteRT: la [guía oficial NVIDIA](https://developers.google.com/edge/litert/next/nvidia) exige 16 GB para Gemma 4 26B-A4B. Con RTX 5070 de 12 GB esa combinación queda BLOCKED. El backend NVIDIA está en paquetes nightly y usa npu; gpu corresponde a ML Drift. No se instalaron dependencias ni descargaron modelos. E2B/E4B y backend CPU requieren auditoría adicional.

## Verificación y limitaciones

CTest en out/runtime117-final-cpu no descubre pruebas. En out/runtime117-cpu descubre 15, pero no encuentra los ejecutables Release: NOT RUN, no fallo funcional demostrado. La invocación directa exploratoria sin argumentos aprobó provider, request y tool protocol; otros binarios requieren fixtures/argumentos y no constituyen una ejecución válida de la suite. Usage store devolvió un error al invocarlo sin su directorio. No se declara nueva regresión funcional por estas invocaciones.

No hay corrección causal de Qwen4, mejora medida de memoria, nuevo perfil automático, Low Memory global, checkpoints adaptativos ni integración LiteRT implementados en este bloque. No se promueven registros ni se generan instaladores nuevos. Las evidencias históricas conservan sus identidades.

## Pendientes conservados

Las 18 fases mantienen sus criterios originales y evidencia en MASTER_PROGRESS.md y AGENT_HANDOFF.md. Prioridad: A/B final16/final17 y reproducción nativa; auditoría935→939 aislada; profiling sin contadores privilegiados; selección conjunta y Pareto respetando Manual; Low Memory opt-in medido; contextos ocupados y Registry con cinco muestras frías y held-out; amortización de checkpoints; FA efectiva unknown; variantes OpenCode macOS; Hermes CLI/gateway; Desktop y QA visual; ciclo de vida, seguridad, TLS, segundo host y entrega reproducible.

MTP, DFlash2, otras técnicas especulativas y estabilidad8/24h: DEFERRED_BY_USER. Checkpoints default0/cap256MiB. Sin push, instalación, cambios globales CUDA/red ni modificación intencional de datos habituales.

## Consolidación documental

Los informes de continuación anteriores se integran íntegros debajo para conservar pendientes y resultados negativos. Los contratos técnicos, OpenAPI, guías operativas y evidencias se conservan porque siguen siendo necesarios para interpretar y probar el código. Esta limpieza no elimina toda la documentación técnica solicitada: hacerlo antes de consolidar sus contratos perdería información vigente.



---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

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


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# Continuación del 12 de diciembre de 2026 · Contexto automático

**PARTIAL**. Se reprodujo una causa de selección de 16 384 en un entorno controlado. La prueba del usuario permanece sin identificar. Se conservan las 18 fases de MASTER_PROGRESS.md. Se procesó el conjunto de evidencias por archivo y se revisaron registros seleccionados. No se completó la lectura semántica de todos los registros históricos.

## Línea base y diagnóstico

Las cuatro ramas main estaban limpias. Server 25525b91, Desktop 0b274aee, CLI 90ff1633, Unsloth 7f026a4a. Sin commits nuevos. El ejecutable instalado coincide por SHA-256 con el CUDA inicial d1f178e9… y sigue intacto. Windows denegó leer server.json y SQLite incluso al reintentar con autorización. No se puede determinar si se usó una preferencia persistente, otra compilación o un modelo concreto. Las dos cachés CMake apuntan al mismo checkout limpio 1579b02545274244eb159d204218d8dfab37baf0. Release, VS 18 2026, MSVC 19.52, CMake 4.2.3, CUDA 13.5, 120a, driver 621.01, TLS estático desde out/openssl-3.5.10. Identidades y resultados individuales en [context-1212.json](architecture/evidence/context-1212.json).

En src/server/model_calibration.cpp la identidad excluye n_ctx y Auto clasifica la latencia de texto corto. ModelManager registra la asignación ganadora cuando n_ctx vale cero. Desde 4467b604, prepare_load_plan en src/app/llm_engine.cpp devolvía esa asignación al comprobar que seguía cabiendo. Con Llama 3.2 CPU Q4_K_M, cuatro hilos y calibración a 16 384, un reinicio con n_ctx=0 reprodujo exactamente ese plan. Tras el cambio, la misma secuencia recomienda 131 072 y conserva 16 384 como evidencia. La prueba a 1024 también pasó. Se verificaron persistencia, permisos, cancelación, selección explícita de 2048 e invalidación al cambiar hilos. El resultado de /plan no certifica generación a 131 072.

En src/server/server_config.cpp el valor inicial 4096 proviene de 81d46d84. El límite de entrada 131072 y la política de ajuste de fa9d5e19 no fijan 16K. Las apariciones literales 16384 en hf_transport e inference_request limitan URL y descripción de herramienta. El GGUF aporta el nativo. common_fit_params decide contexto y residencia, common_fit_measure estima el grafo. Se suman modelo, contexto y cómputo por dispositivo y para el host por separado, en bytes. Se exige la misma reserva de 1 GiB al verificar el ajuste frente a memoria libre, sin descontarla de nuevo del saldo ya reducido. Los contadores globales del driver y del proceso tienen distinto alcance. No se aisló fragmentación, recurrentes, checkpoints ni memoria del drafter. No se halló evidencia suficiente para atribuir 48,4K a un commit. La prueba histórica de 118 393 tokens se conserva en FINAL_REPORT.md.

## Cambios y límites

El motor evalúa el ajuste actual antes del candidato histórico. Auto descarta la calibración inferior, Performance puede conservarla y Long Context sigue su propia búsqueda. Se conserva el tratamiento explícito. El mayor candidato estimado es relativo al perfil y al conjunto explorado. Los máximos de runtime y de calidad quedan nulos cuando faltan pruebas. La búsqueda interna conserva doce intentos y puede haber una comprobación adicional del registro. Desktop recibe la decisión del servidor en AlfredApiClient.Server.cs y la prueba ClientContract comprueba el texto, los valores desconocidos y la ocultación de asignaciones antiguas. Sin comprobación visual. Cambios adicionales en tests/calibration_contract.py, tests/context_estimates.py y tests/advanced_inference_validation.py.

## Matriz CUDA · solo estimación Auto F16

Modelo | Nativo | Recomendado | GPU MiB | Host MiB
---|---:|---:|---:|---:
Qwen3.5 | 262144 | 129280 | 10008 | 746
Inkling | 1048576 | 12800 | 9956 | 277
Llama | 131072 | 72192 | 9987 | 355
Mistral | 32768 | 32768 | 8268 | 104
Gemma | 131072 | 128000 | 10000 | 3001
GPT-OSS | 131072 | 4096 | 9884 | 1609
Qwen4 | 1048576 | 4096 | 9945 | 12323

La memoria de dispositivo libre reportada por el grafo fue 11571036160 bytes. GPT-OSS y Qwen4 usan distribución parcial. Queda por comparar otras distribuciones con generación real. Los datos de memoria pueden variar entre consultas.

## Otras fases

CTest CPU y CUDA 11/12 en aislamiento, model_manager pasó por separado en ambos al permitir la unión temporal. MSBuild paralelo se interrumpió al quedar detenido. Compilaciones seriales completadas con avisos de conversión y API obsoleta. Pasaron las 12 pruebas Python de fixtures y ClientContract Release. El contrato TLS nativo CPU pasó 23/23 en loopback tras repetir fuera del sandbox por fallo de inicialización de OpenSSL. Incluye TLS 1.3 y rechazo de 1.2. No demuestra rechazo de todas las versiones anteriores. En main.cpp PATCH private-network solo está registrado en el listener local y requiere system:manage. Las cabeceras no prueban el origen tras un proxy local. Sigue pendiente separar la administración por IPC con ACL y revisar permisos de claves. Conservar reinicio controlado, Mac aplazada y LAN sin cambios.

MTP continúa EXPERIMENTAL y apagado por defecto. Ambos auxiliares DFlash2 se verificaron localmente (6105d544… y 641fb784…). La integración sigue BLOCKED por validación de estados, memoria y rollback. Se revisaron las referencias de [vocabulario del drafter](https://github.com/unslothai/llama.cpp/pull/538), [PLE](https://github.com/unslothai/llama.cpp/pull/544), [router](https://github.com/unslothai/llama.cpp/pull/583), [reducción MoE](https://github.com/unslothai/llama.cpp/pull/584) y [atención GQA](https://github.com/unslothai/llama.cpp/pull/586). No se incorporaron kernels. Sin nuevas mediciones de especulación, reutilización o clientes externos. Siguen pendientes calibración multidimensional, selección conjunta, herramientas, generación restringida, publicación transaccional, controles Desktop y estabilidad. Fases 1–14 y 16–18 PARTIAL, 15 DEFERRED en la prueba física. Ver tabla individual en MASTER_PROGRESS.md.

## Reproducción desde Server en PowerShell

Usar rutas de salida nuevas. Los comandos largos de 1, 8 y 24 h quedan pendientes. Ejecutar cada duración de forma independiente con el CUDA 65e2d494… verificado en la evidencia.

~~~powershell
$d='C:/Users/adal_/AppData/Local/AlfredServer/models'
$l=(Get-ChildItem $d -Recurse -Filter Llama*.gguf).FullName
$s='cmake-build-server-cuda/Release/alfred-server.exe'
foreach($b in 'cmake-build-local-cpu','cmake-build-server-cuda'){
  cmake --build $b --config Release --parallel 1
  ctest --test-dir $b -C Release --output-on-failure
}
python tests/calibration_contract.py out/before-context.exe $l out/repro-before.json --context 16384 --baseline
python tests/calibration_contract.py cmake-build-local-cpu/Release/alfred-server.exe $l out/repro-after.json --context 16384
python tests/context_estimates.py $s $d out/repro-estimates.json
python tests/advanced_inference_validation.py --server $s --model-dir $d --gguf "$d/Qwen3.5-9B-Q5_K_M.gguf" --output out/repro-q35.json --contexts 49152,128000 --occupancies .25 --gpu-layers 99 --cache f16 --skip-error-recovery --repetitions 3
foreach($kv in 'q8','q4'){
  $ctx=if($kv -eq 'q8'){16384}else{32768}
  python tests/advanced_inference_validation.py --server $s --model-dir $d --gguf "$d/Inkling-2-Mini-UD-IQ1_S.gguf" --output "out/repro-$kv.json" --contexts $ctx --occupancies .25 --gpu-layers 99 --cache "${kv}_0" --skip-error-recovery --repetitions 3
}
$seconds=3600 # repetir con 28800 y 86400
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds $seconds --output "out/soak-$seconds.json"
~~~

Rollback operativo mediante el ejecutable instalado sin sustituir datos. Para comparar el código anterior usar un checkout separado de las revisiones iniciales. No restaurar indiscriminadamente archivos del usuario.

## Recuperación funcional · VALIDATED solo para estas entradas

CUDA, perfil manual, 99 capas solicitadas, batch 512, microbatch 256, semilla 1234, temperatura cero. Se pidió recuperar tres valores distribuidos y devolver JSON exacto sin truncamiento. Un calentamiento excluido y tres mediciones por ventana. Ocupación objetivo del 25 %. Las instantáneas RAM y VRAM son globales o del proceso según el campo. Hubo actividad de pruebas CPU en paralelo. No atribuir diferencias de latencia al KV ni al cambio del selector.

Modelo y KV | Asignado | Entrada | Exactas | Mediana HTTP ms
---|---:|---:|---:|---:
Qwen3.5 F16 | 49152 | 12269 | 3/3 | 3794
Qwen3.5 F16 | 128000 | 31999 | 3/3 | 9725
Inkling Q8_0 | 16384 | 4092 | 3/3 | 5840
Inkling Q4_0 | 32768 | 8173 | 3/3 | 10881

Siguiente paso: repetir con ocupaciones .5,.75,.9,.95 y recuperación de errores habilitada, detener la progresión ante fallos de calidad y comprobar la asignación automática real de las demás familias antes de promover estos valores a perfiles.


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# Continuación técnica del 12 de diciembre de 2026

## Línea base y diferencias de Studio

Los cuatro árboles estaban limpios en main. Server 992e46d, Desktop 0264da9, CLI 90ff163 y Unsloth af56588cdc. El checkout reutilizado por ambos backends de Alfred fue 1579b02545274244eb159d204218d8dfab37baf0, llama.cpp 1.1.1. El ejecutable CUDA de q4-http-3-1212.json tiene un digest distinto del instalado en el árbol al inicio. No se han mezclado sus tasas con esta serie.

Se obtuvo v0.1.934-beta desde el origen oficial sin cambiar HEAD. El [diferencial 933 a 934](https://github.com/unslothai/unsloth/compare/v0.1.933-beta...v0.1.934-beta) hasta d42b2e35c3fa45c2b1017ecbe5898c3c81d46c8c comprende 445 archivos. Los cinco commits de studio/backend/core/inference/llama_cpp.py permiten separar las siguientes decisiones de los cambios de entrenamiento, exportación y UI.

| Commit | Hallazgo | Consecuencia para Alfred |
|---|---|---|
| 0def45e0e6 | Profundidad 2 en vez de 3 en Qwen4 con expertos descargados a RAM | El caso original usó otra cuantización y hardware. Medir las cinco opciones. |
| 9de53f3117 | El microbatch debe superar la cola recurrente de profundidad más uno | Reproducible por inspección de llama-memory-recurrent.cpp y llama-batch.cpp. Alfred rechaza los límites inseguros antes de inferir. |
| 88207573e5 | La recuperación de microbatch evita ocultar un fallo de capacidades | Conservar errores específicos y no desactivar Flash Attention por este motivo. |
| 3ceffd8354 | Cambio de reparto de caché MoE en PCIe 3 | No aplicar heurísticas de enlace ni de CPU sin medir transferencias. |
| 50db419654 | Ajuste de caché de prompts para copia de expertos ROCm | No acredita mejora CUDA. |

No se identificó una revisión única del fork instalada por todas las distribuciones de Studio. Las verificaciones de capacidades y etiquetas en su cargador no demuestran la presencia del arreglo en un binario concreto. No se importó Studio ni su código de entrenamiento.

## Mediciones HTTP de Qwen4

Los archivos mtp-native-0.json a mtp-native-4.json de architecture/evidence proceden del mismo ejecutable CUDA. Se ejecutó tests/sustained_decode.py con el primer fragmento de UD-IQ2_XXS, contexto 4096, KV F16, batch 512, microbatch 256, asignación automática, temperatura 0, semilla 1234 y pensamiento desactivado. Cada variante tuvo un calentamiento y tres mediciones de 378 tokens, sin prefijo reutilizado. Las medianas corresponden a una copia de secuencia JSON.

| Profundidad | Prefill t/s | Primer token ms | Decode t/s | HTTP ms |
|---:|---:|---:|---:|---:|
| 0 | 1652.78 | 250.51 | 85.52 | 4693.40 |
| 1 | 1162.11 | 355.73 | 109.28 | 3849.61 |
| 2 | 1152.50 | 359.00 | 126.21 | 3358.18 |
| 3 | 1182.59 | 349.71 | 133.64 | 3195.48 |
| 4 | 1132.48 | 364.92 | 150.27 | 2916.07 |

Las 15 respuestas medidas y cinco calentamientos pasaron la calidad exacta y el control de contadores. La profundidad 4 redujo la mediana total 37,9 % y aumentó el tiempo al primer token 45,7 %. El orden fue fijo. Esta carga es muy predecible y no mide equivalencia estocástica, conversación multivuelta ni rendimiento sostenido en prosa. El valor predeterminado sigue en cero.

## Contrato DFlash2

Los dos archivos proceden de [MTP en la revisión inmutable de Qwen4](https://huggingface.co/unsloth/Qwen4-35B-A3B-GGUF/tree/3260a77d6f04ad2a5b227b1915b6a1d148140fad/MTP). Se verificaron tamaño y SHA-256 antes de publicar los auxiliares bajo out/dflash2 junto con DFLASH_NOTICE y DFLASH_LICENSE. El aviso atribuye la conversión a RadixArk/Qwen4-35B-A3B-Dflash2, revisión 162f0a55c9d0649a91eaf7d4514df15f6c5c95c8 bajo Apache 2.0. El catálogo de conversación no se modificó.

La [corrección del fork para Qwen4](https://github.com/unslothai/llama.cpp/pull/544) importa para estos auxiliares. El grafo fijado entrega hc_stream_mean antes de build_ple. La sonda experimental mueve la captura de las capas solicitadas a attn_mix.cur después de PLE. El cambio se genera solo en la carpeta de compilación. La selección en llama-common usa los estados intermedios h_nextn, las posiciones del bloque y el límite entrenado. Hay que preservar los tokens de anclaje y el rollback del verificador. No es seguro compartir directamente el checkpoint convencional con el estado del auxiliar. Para integrar en producción falta comprobar las capas y la representación por pareja de modelos, dimensionar los buffers del segundo modelo, verificar cancelación y recuperación, medir aceptación en prosa y asegurar aislamiento del estado.

| Sonda CUDA, profundidad 2 | Aceptadas / propuestas | Decode t/s | Tokens solicitados / producidos |
|---|---:|---:|---:|
| Original Q4_K_M | 64 / 70 | 29.662 | 96 / 99 |
| Original Q8_0 | 65 / 68 | 30.554 | 96 / 99 |
| Después de PLE Q4_K_M | 66 / 66 | 30.887 | 96 / 99 |
| Después de PLE Q8_0 | 66 / 66 | 30.816 | 96 / 99 |

Una ejecución por combinación con 12 capas del objetivo en GPU, 99 solicitadas para el auxiliar y secuencia numérica en español. El ejemplo upstream speculative-simple comprueba el tope después de un bloque y usa una comparación estricta mayor que. Los cuatro resultados superan el presupuesto. La sonda mide contadores y marca within_output_budget como falso. Ninguno acredita conformidad de la API ni una mejora general. No comparar directamente con los tokens/s HTTP anteriores. Archivos dflash-*.json y mixed-*.json. Para reproducir compilar alfred_spec_probe y alfred_dflash_probe y pasar a tests/mtp_probe.py las opciones --binary, --gguf, --dflash2, --layers 12 --tokens 96 --depth 2 y --output bajo out. Los logs de esa herramienta contienen rutas y no deben publicarse.

## Calibración y calidad

El registro conserva hasta 64 mediciones por modelo y prioriza retirar identidades obsoletas. Auto compara latencia mediana del servidor en el ejercicio corto y desempata por decode. Performance conserva decode como objetivo. El resultado influye sobre el contexto automático, sin seleccionar drafters ni cambiar la configuración manual. calibration-latency.json verifica el ciclo en Llama 3.2 CPU. Quedan pendientes la comparación controlada de varios candidatos, perfiles por tarea y calibraciones de siete modelos.

mtp-functional-2.json cubre límites de uno y dos tokens, sampling, razonamiento, stop, cancelación y SSE Unicode posterior. Los campos grammar y response_format no se admiten en este endpoint y se rechazaron con HTTP 400. No equivalen a un ensayo de generación restringida. La validación previa de Harmony continúa vigente sin aislar la causa interna del antiguo fallo del parser.

## Transporte y Desktop

Server 1cad1f7, Desktop 56e79cc. CPU y CUDA superaron 12/12 CTest cada uno. El contrato con Llama 3.2 completó 17 comprobaciones por backend, incluido SSE. Una segunda tanda sin modelo completó 23 por backend, con solapamiento entre ambas. Incluye rechazo de origen, SAN y cadena, puerto ocupado, apagado, persistencia y reinicio local. No se probaron clientes físicos, rotación con conexiones abiertas, certificados fuera de vigencia, TLS 1.0/1.1, replay real ni carga prolongada. La configuración del contexto fija TLS 1.3 en ambos límites y early data a cero. dumpbin /dependents no encontró DLL de OpenSSL en los dos ejecutables. Los hashes están en native-builds.json.

En /health sobre loopback con 20 conexiones nuevas por protocolo y una solicitud adicional por conexión, HTTP midió 0,442 ms de mediana total nueva y 0,140 ms reutilizada. HTTPS midió 4,283 y 0,144 ms. La conexión TCP con negociación TLS midió 3,861 ms. La biblioteca 3.0.11 indicada en health-tls.json es la del cliente Python. No hubo inferencia en esta microprueba. No estima el coste en LAN, Caddy o una sesión de generación.

Desktop compiló en Release sin restauración ni descarga de PDFium. Sus siete contratos unitarios existentes pasaron. No se verificó visualmente el panel. La administración de la política requiere reinicio y conexión directa local. La emisión y renovación se realizan fuera de Desktop. Faltan el inventario de interfaces, la lectura de vigencia y huella en UI y la rotación en caliente. Ver [operación y rollback](private-network/README.md) y [dependencias](../THIRD_PARTY_NOTICES.md). No se sustituyó la instalación habitual.

## Corrección posterior de la sonda y comprobación de herramientas

La comparación anterior corresponde al commit 100cee9. La sonda experimental posterior corrige dos límites en su copia de compilación del driver. Detiene el bucle al alcanzar el presupuesto y evita iniciar un borrador cuando queda un único token, ya que llama-common interpreta n_max igual a cero como ausencia de recorte. Con el mismo objetivo y profundidad 2, Q4_K_M produjo exactamente 96 tokens a 31,189 t/s y Q8_0 produjo 96 a 30,249 t/s. La prueba adicional Q4_K_M produjo 97 de 97 solicitados. En cada caso se aceptaron 64 propuestas de 64. Ver bounded-Q4_K_M.json, bounded-Q8_0.json y odd-Q4_K_M.json. Son resultados de una sola secuencia por combinación. El driver original sigue disponible para reproducir el exceso.

La ejecución adicional mtp-tools-4.json probó la API de Alfred con profundidad 4 y --functional. Produjo una única llamada válida a la función sintética local_clock, sin ejecutarla. Pasaron las comprobaciones de límites, stop, pensamiento, muestreo, cancelación y SSE Unicode posterior. No demuestra equivalencia de logits ni habilita automáticamente MTP.


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# Continuación del 13 de diciembre de 2026 · Catálogo 1.0.9

PARTIAL. El informe anterior vigente es [Discovery](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Server partió de 5325d77, posterior al 86eae95 de la cabecera del relevo. Desktop 69083dd (1.0.9), CLI 90ff163 y Unsloth 40163fb94c6d7bc76fc4844352d94d001457b548 permanecen intactos. llama.cpp 1579b02545274244eb159d204218d8dfab37baf0 verificado en el árbol compartido. CMake 4.2.3, VS 18, MSBuild 18.13.1, CUDA 13.5.37, RTX 5070 con controlador 621.01, .NET 11.0.101, Node 26.13.1 y Python 3.12.0.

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


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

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

Se mantienen las 18 fases y la [evidencia anterior](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). DEFERRED_BY_USER se aplica a MTP y DFlash2, auxiliares, vocabulario del drafter, profundidad adaptativa, proyección reducida, checkpoints y restauración especulativos, selección de especulación y nuevas validaciones experimentales. MTP sigue apagado por defecto. DFlash2 queda fuera de producción.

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


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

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


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# Alfred · Motor de inferencia · 13 de diciembre de 2026

## Resumen y trazabilidad

PARTIAL. Se partió de Server a6344eb y Desktop 0b274ae. La ventana de contexto y la memoria conjunta del modelo y el borrador se pueden auditar por separado. La evidencia de calidad pertenece al ejecutable y la carga que la produjeron. Se mantiene la generación convencional por defecto.

Server 292eecc migró el procesamiento de lotes a common_batch y llama_process, expuso la reserva para checkpoints, añadió estimación de MTP y amplió el registro por contexto. 6017114 limita el presupuesto de una GPU por la memoria libre del controlador y permite tres reajustes. Desktop eff4a12 y e9a2869 consolidaron los diagnósticos y la lectura del certificado activo. Los archivos exactos se obtienen con `git diff --name-only a6344eb 6017114` en Server y `git diff --name-only 0b274ae e9a2869` en Desktop. Se amplió además tests/calibration_contract.py para verificar la coexistencia de dos ventanas.

Se usaron Windows, i5-14400F, 32 GB, RTX 5070 de 12 GB, controlador 621.01, CUDA 13.5 y llama.cpp 1579b02545274244eb159d204218d8dfab37baf0. Ver hashes en [el relevo](../AGENT_HANDOFF.md). Se conservaron la instalación habitual, los pesos, la red y los repositorios CLI y Unsloth.

## Contexto, memoria y selección

[Qwen3.5 F16](architecture/evidence/q35-128k-1213.json) tenía 262144 de contexto nativo. Se solicitaron, estimaron y asignaron 128000. Se recuperaron datos distribuidos con 63990, 95984, 115200, 118393 y 121578 tokens de entrada, 15/15 repeticiones más cinco calentamientos. Pasaron diez controles de recuperación tras cancelación y desbordamiento. El binario 65e2d494 es anterior a la migración. Esta prueba no determina el máximo ni acredita otras cuantizaciones.

[Antes del ajuste](architecture/evidence/placement-before-1213.json) las profundidades 1 a 4 daban HTTP 503. A profundidad 3 faltaban 59915904 bytes. La sonda de planificación corrigió el déficit conservando 1 GiB de margen. Los pesos compartidos se contabilizan una vez. Se incluyen las necesidades del contexto auxiliar y su cómputo. Las instantáneas globales del dispositivo no representan picos por solicitud. El consejo de contexto se basa en el tokenizador y aplica a una futura carga en frío. Se conserva la ventana activa y la selección manual.

## Límites del motor

- DFlash2 EXPERIMENTAL. Dos GGUF locales pasaron la comparación de 248320 entradas por índice, dimensiones, capas 20, 24, 28, 32 y 36 y bloque de ocho. Model Manager evita su alta como chat. En qwen4exp.cpp se obtiene t_layer_inp antes de build_ple. Se necesita capturar attn_mix.cur tras PLE y verificar ancla, posiciones, reversión, memoria y cancelación antes de habilitarlo.
- Prefijos PARTIAL. La ruta especulativa informa mtp_paired_state_unavailable. Falta restaurar ambos estados en la misma posición y probar aislamiento, cancelación y expulsión. No se atribuyen aceleraciones por reutilización.
- Vocabulario reducido EXPERIMENTAL en la sonda y NOT_IMPLEMENTED en HTTP. common_speculative_draft hace la proyección y el muestreo dentro de llama.cpp. Recortar los candidatos ya generados no ahorra esa proyección. Se requiere una proyección exclusiva del auxiliar con mapa reversible de IDs y fallback. El verificador mantiene el vocabulario completo.
- CUDA y MoE PARTIAL. Cambió la colocación de capas. Faltan perfiles de kernels, transferencias, atención y enrutamiento antes de justificar cambios al runtime. No se atribuyen ganancias a kernels nuevos.
- El sampler de gramática interno se usa con plantillas de chat. La API pública rechaza grammar y response_format con HTTP 400. La petición libre de JSON se puntúa estrictamente sin retirar cercas Markdown.

## Desktop y acceso privado

Release y ClientContract pasaron. Se verificó visualmente Servidor con Llama en 4096 frente a 131072 nativos, datos ausentes, permisos y servidor desconectado. Al cerrar Desktop el servidor siguió vivo. Se usó una copia temporal del ejecutable y PRI en perfil aislado, con HTTPS apagado. El certificado se probó por separado. El usuario confirmó desde macOS TLS 1.3, SAN, salud 200, catálogo autenticado y conexión de Studio. Quedan generación y SSE desde ese equipo y rotación en caliente.

## Reversión

Detener solo los procesos de prueba. Volver al ejecutable habitual intacto o generar en una carpeta independiente los commits de partida con la misma revisión de llama.cpp. Mantener los datos de prueba separados de los perfiles de usuario. Para deshacer en Git, revertir los commits propios del más reciente al más antiguo tras comprobar cambios locales. Conservar la evidencia y los pesos. No se requiere cambiar firewall, CA ni configuración LAN.

## MTP y recuperación

[Matriz HTTP](architecture/evidence/mtp-1213.json) con Qwen4, 4096, F16, 22 capas, orden 0, 1, 3, 4, 2. Por candidato se hizo un calentamiento de extracción y una extracción medida, luego tres repeticiones por tarea. Las tasas agrupan 24 respuestas de distinta longitud. La compilación en parte de la corrida y la comprobación de estabilidad en segundo plano impiden atribuir causalidad a las diferencias. Se conservan las latencias por tarea, controles y contadores.

| Profundidad | Mediana decode tok/s | Aceptados / propuestos | Igualdad determinista con 0 |
|---|---:|---:|---:|
| 0 | 17,23 | — | referencia |
| 1 | 21,54 | 410 / 642 | 15 / 21 |
| 2 | 20,55 | 518 / 1040 | 15 / 21 |
| 3 | 20,49 | 533 / 1377 | 15 / 21 |
| 4 | 19,63 | 577 / 1855 | 15 / 21 |

El peso en GPU pasó de 6037893760 a 6524686720 bytes con MTP. En profundidad 1 el auxiliar informó además 10485760 de contexto y 57923968 de cómputo en GPU. No sumar de nuevo los pesos del objetivo. Contadores coherentes, cancelación y herramienta correctas en las cinco configuraciones. Las respuestas abiertas es/en difieren en hash o fin de generación. Fallaron las 15 extracciones libres de ciudad y año en JSON estricto, incluida la referencia. El programa devolvió 1 correctamente. Falta revisar semántica, equivalencia estadística con muestreo y divergencia inicial antes de promover MTP.

El contrato en include/alfred/draft_contract.h y tests/test_draft_contract.cpp detecta ancla, posición, presupuesto y tokens inválidos, exceso de memoria, identidad de modelo o credencial distinta y restauraciones parciales. Se probaron trazas sintéticas en CPU y CUDA. La API del motor aún debe producir esos datos a partir de una ejecución real.

## Proyección del auxiliar y calibración

La prueba de [proyección](architecture/evidence/projection-1213.txt) usa la cabeza Q5_K real, cinco vectores sintéticos de 2048 elementos con semilla 1213, un calentamiento y orden alternado en un hilo CPU. include/alfred/draft_projection.h y tests/draft_projection_probe.h seleccionan 32808 de 248320 filas, conservan tokens de control, fin, acentos, Unicode, código y herramientas de la muestra. El mapa reservó 262144 bytes y los logits 131232 frente a 993280 bytes completos. No se duplicaron los pesos de salida. Se midieron medianas de 27,5343 y 3,7058 ms para la proyección completa y reducida. Todos los logits seleccionados coincidieron exactamente. El ganador global se conservó en 2/5. La sonda descarta el mapa si no caben los IDs obligatorios. Integrar la selección en la rama MTP de build_lora_mm y medir aceptación real sigue pendiente. CMakeLists.txt activa UTF-8 para el fixture. No se modificó llama.cpp.

La prueba de registro con Llama en CPU conservó 2048 y 16384 en el mismo perfil. Pasaron reinicio, cancelación sin perder la medición anterior, permisos, precedencia manual e invalidación por cambio de hilos. Todavía falta una frontera de calidad, memoria y velocidad para cada carga. Una calibración corta no limita la estimación de Auto.

## Colocación y regresiones intermedias

502241c añadió las pruebas de proyección y calibración. Las matrices siguientes pertenecen a 6017114. [Auto F16](architecture/evidence/auto-1213.json) usó ventana solicitada 0. Los siete completaron un calentamiento y tres extracciones cortas. [KV cuantizada](architecture/evidence/kv-1213.json) siguió el mismo protocolo en tres modelos.

| Modelo | F16 estimado | F16 asignado | Q8_0 asignado | Q4_0 asignado |
|---|---:|---:|---:|---:|
| Llama | 49408 | 48128 | — | — |
| Mistral | 27904 | 27136 | — | — |
| Gemma | 87040 | 84480 | — | — |
| Inkling | 4096 | 4096 | 4096 fallo de calidad | 4864 |
| Qwen3.5 | 66304 | 63232 | — | — |
| GPT-OSS | 4096 | 4096 | 4096 | 4096 |
| Qwen4 | 4096 | 4096 | 4096 | 4096 |

Inkling Q8 consumió los 160 tokens de salida del calentamiento sin resolver la extracción. Se detuvo esa celda. [MTP Auto 3](architecture/evidence/mtp-auto-1213.json) rechazó una colocación por déficit de 2466397824 bytes y completó 26 solicitudes con 42 capas. Falló el JSON en las tres repeticiones. No comparar directamente con la corrida de 22 capas.

El contrato cruzado con 99 capas y el reintento con Auto a 4096 dieron 7/10, SDK 10/13 y curl interrumpido tras dos comprobaciones de autenticación. Inkling devolvió 503. La prueba de 16384 Q8 registró déficits de 1812891776, 665094272 y 102399616 bytes, seguidos de 8026112 aún sin cubrir. c6c87bf añade 128 MiB al último reajuste de búsqueda ante la granularidad de los tensores y comprueba desbordamiento aritmético. Se conserva el umbral de admisión. El banco de PowerShell necesitó actualizar sus argumentos para Experiment. Las pruebas de clientes permiten ALFRED_TEST_AUTO_PLACEMENT=1 en perfiles temporales.

## Otras ventanas y contratos finales

Con 6017114, [Inkling Q4_0](architecture/evidence/ink4-1213.json) asignó 32768 y procesó 16382, 24571, 29485 y 31129 tokens. [Qwen3.5 F16](architecture/evidence/q35-1213.json) asignó 49152 y procesó 24571, 36856, 44212 y 46679. Cada modelo pasó 12/12 repeticiones, cuatro calentamientos y ocho controles de recuperación. [Inkling Q8_0](architecture/evidence/ink8-1213.json) con 16384 falló antes de generar con ese binario. Los resultados describen extracción distribuida en código. No certifican todas las tareas.

La compilación final incluye el cambio independiente de versión 684f628 a 1.0.6. Se conservó intacto. En [contratos](architecture/evidence/contracts-1213.json), el sufijo final identifica c6c87bf. b61db41 actualizó los bancos tests/client_placement.py, tests/cross_client_contract.py, tests/sdk_contract.py, tests/curl_contract.py y tests/external_provider_contract.py. Solo afecta los perfiles temporales con la variable de prueba activa. Se conservaron las ejecuciones anteriores para reproducir el fallo.

- CPU y CUDA Release pasaron 14/14 por backend combinando 13 en sandbox y el fixture model_manager_junction fuera del sandbox por acceso denegado en la creación. TLS nativo 28/28 en cada uno. Seguridad CPU 13/13, Python 12/12 y nueve comprobaciones del registro.
- Con Auto y 4096 pasaron SDK oficial OpenAI 13/13, curl 12/12, prueba cruzada Desktop, SDK y CLI existente 10/10 y catálogo con PowerShell 2/2. Se verificó aislamiento entre credenciales. El servidor usa una ranura de inferencia. Las solicitudes concurrentes no implican inferencia paralela.

## Reproducción

PowerShell desde Server, con el SDK oficial en el entorno, CUDA 13.5 en PATH y ALFRED_TEST_MODEL_DIR apuntando a los GGUF existentes. Usar archivos de salida nuevos. Los árboles CMake configurados apuntan a los binarios finales. La prueba de junction requiere crear una unión temporal. No usar el perfil habitual.

~~~powershell
$m = $env:ALFRED_TEST_MODEL_DIR
$cpu = 'out/final-local-cpu/alfred-server.exe'
$cuda = 'out/final-server-cuda/alfred-server.exe'
$llama = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
foreach ($b in 'local-cpu','server-cuda') {
    cmake --build "cmake-build-$b" --config Release --parallel 1
    ctest --test-dir "cmake-build-$b" -C Release --output-on-failure
    python tests/private_tls_contract.py --native --server "out/final-$b/alfred-server.exe" --openssl 'C:/Program Files/Git/usr/bin/openssl.exe' --output "out/replay-tls-$b.json"
}
python -m unittest discover -s tests -p test_advanced_inference_validation.py
python tests/security_contract.py $cpu out/replay-security.json
python tests/calibration_contract.py $cpu $llama out/replay-cal.json --context 16384
$files = (Get-ChildItem $m -Recurse -Filter Qwen4*.gguf | Sort-Object Name).FullName
$draft = (Get-ChildItem out/dflash2/*.gguf | Sort-Object Name).FullName
& out/final-local-cpu/test_draft_contract.exe @files @draft
python tests/inference_matrix.py $cuda $m out/replay-auto.json --suite auto
python tests/inference_matrix.py $cuda $m out/replay-kv.json --suite kv
python tests/inference_matrix.py $cuda $m out/replay-mtp.json --suite mtp --layers 22
python tests/inference_matrix.py $cuda $m out/replay-mtp-auto.json --suite mtp --depths 3
python tests/advanced_inference_validation.py --server $cuda --model-dir $m --gguf "$m/Inkling-2-Mini-UD-IQ1_S.gguf" --output out/replay-ink.json --contexts 16384 --occupancies .5,.75,.90,.95 --gpu-layers -1 --profile auto --cache q8_0 --fixtures code --repetitions 3 --max-tokens 512
$env:ALFRED_TEST_AUTO_PLACEMENT='1'
python tests/cross_client_contract.py --server $cuda --cli ../alfred-cli/src/cli.js --desktop-contract ../alfred-desktop/tests/ClientContract/bin/Release/net11.0-windows10.0.19041.0/ClientContract.dll --output out/replay-cross.json
python tests/sdk_contract.py $cuda out/replay-sdk.json
python tests/curl_contract.py --server $cuda --model-dir $m --output out/replay-curl.json
python tests/external_provider_contract.py --server $cuda --model-dir $m --output out/replay-ps.json --powershell
python tests/endurance.py --server $cpu --gguf $llama --backend cpu --seconds 3600 --interval 20 --output out/replay-hour.json
~~~

Para las otras ventanas usar 32768 con q4_0 en Inkling y 49152 con f16 en Qwen3.5-9B-Q5_K_M.gguf, cambiando el archivo de salida. Para 128000 reproducir la configuración manual de q35-128k-1213.json. Las pruebas de 8 y 24 horas requieren ejecuciones independientes con 28800 y 86400 segundos, salidas distintas y proceso supervisado.

## Regresión del ejecutable final

[Auto F16 final](architecture/evidence/auto-final-1213.json) completó los siete calentamientos y 21 extracciones. Las ventanas corresponden a esa captura de disponibilidad. En Inkling había 11198791680 bytes libres frente a 9300869120 en la serie previa. No atribuir la diferencia de tamaño al cambio del planificador.

| Modelo | Estimado | Asignado | Extracciones medidas |
|---|---:|---:|---:|
| Llama | 69376 | 68096 | 3/3 |
| Mistral | 32768 | 32768 | 3/3 |
| Gemma | 123648 | 116992 | 3/3 |
| Inkling | 11776 | 11008 | 3/3 |
| Qwen3.5 | 122624 | 118272 | 3/3 |
| GPT-OSS | 4096 | 4096 | 3/3 |
| Qwen4 | 4096 | 4096 | 3/3 |

[Inkling Q8 final](architecture/evidence/ink8-final-1213.json) pasó 12/12 repeticiones de código y ocho controles en 16384, con entradas de 8172, 12267, 14743 y 15544 tokens. La salida tenía presupuesto de 512. No invalida el fallo previo con 160. [Qwen4 MTP 3 final](architecture/evidence/mtp-final-1213.json) volvió a cargar con 42 capas y conservó los tres fallos de JSON.

## Estado de las 18 fases originales

| Fase | Estado | Verificación y criterio abierto |
|---|---|---|
| 1 Auditoría | PARTIAL | Identidades y pruebas locales registradas. Falta repetir en otra máquina. |
| 2 Split GGUF | PARTIAL | Qwen4 en dos fragmentos verificados. Falta recuperación transaccional de altas incompletas. |
| 3 Compatibilidad | PARTIAL | Siete modelos en HTTP. Faltan combinaciones de auxiliares y formato restringido. |
| 4 Ciclo de vida | PARTIAL | Reinicio, desconexión y cancelación probados. Falta estrés sostenido con presión variable. |
| 5 Calibration Registry | PARTIAL | Dos ventanas independientes. Falta comparar fronteras por tarea y cuantización. |
| 6 Selección | PARTIAL | Auto medido. Faltan comparaciones controladas de los perfiles de rendimiento y contexto largo. |
| 7 Contexto | PARTIAL | Recuperación distribuida medida. Ampliar tareas y familias. |
| 8 Prefix caching | PARTIAL | Aislamiento comprobado. Falta restauración coordinada en MTP y DFlash2. |
| 9 Razonamiento | PARTIAL | Herramienta y límites de generación probados. JSON estricto falla. |
| 10 Memoria | PARTIAL | Medición conjunta y reintentos. Faltan picos por etapa y más dispositivos. |
| 11 API de diagnóstico | PARTIAL | Se distinguen estimación y asignación. Falta telemetría de estado auxiliar. |
| 12 Catálogo Desktop | PARTIAL | Contrato de servicios verificado. Falta catálogo completo de auxiliares. |
| 13 Diagnostics Desktop | PARTIAL | Pantalla Servidor revisada. Pendiente QA visual con TLS activo. |
| 14 Permisos | PARTIAL | Seguridad local y separación de clientes verificadas. Ampliar pruebas sostenidas de varias credenciales. |
| 15 Acceso privado | PARTIAL | Falta generación y SSE desde Studio en macOS. |
| 16 Benchmarks | PARTIAL | Tasas y calidad separadas. Faltan equivalencia estocástica y perfil de kernels. |
| 17 Estabilidad e interoperabilidad | PARTIAL | Clientes locales comprobados. Faltan corridas independientes de 8 y 24 horas. |
| 18 Cierre | PARTIAL | Evidencias y reversión documentadas. Permanecen criterios abiertos. |

## Reproducción del fallo bajo presión y contexto histórico

6c7c55d amplía tests/test_resource_planner.cpp. Se [repitió la estimación](architecture/evidence/pressure-1213.json) con las dos lecturas exactas del controlador. En 8899264512 y 8786018304 bytes libres, los déficits de 8026112 y 9705344 bajaron a cero conservando la reserva. Las tres colocaciones rechazadas y el plan final están en el archivo. Es una prueba sin asignación. La generación real posterior de Inkling Q8 se hizo con más VRAM libre.

El [ejecutable CUDA final](architecture/evidence/q35-128-final-1213.json) reprodujo con Qwen3.5 la recuperación en 63990, 95984, 115200, 118393 y 121578 tokens de entrada, incluidos 15/15 intentos medidos, cinco calentamientos y 10/10 controles de recuperación. Se fijó la ventana de 128000. Auto eligió la colocación de 31 capas. Esto verifica la ventana solicitada con los pesos ensayados y no establece el máximo del modelo. El checkout b61db41 contiene el motor c6c87bf.

~~~powershell
foreach ($free in '8899264512B','8786018304B') {
    & out/final-server-cuda/test_resource_planner.exe "$m/Inkling-2-Mini-UD-IQ1_S.gguf" cuda 0 -1 $free 16384 q8_0
}
python tests/advanced_inference_validation.py --server $cuda --model-dir $m --gguf "$m/Qwen3.5-9B-Q5_K_M.gguf" --output out/replay-128.json --contexts 128000 --occupancies .5,.75,.9,.925,.95 --gpu-layers -1 --profile auto --cache f16 --fixtures retrieval --repetitions 3 --max-tokens 512
~~~

## Estabilidad y próxima acción

VALIDATED para la carga acotada de una hora en CPU con Llama, contexto 2048, JSON sintético y dos credenciales alternadas. La ejecución final duró 3601,297 s, pasó 168/168 en protocolo y calidad, sin tokens reutilizados entre claves, mantuvo el PID y cerró con código cero. Los bytes privados crecieron de 1826263040 a 1848340480. Una hora no permite descartar crecimiento sostenido. La ejecución intermedia duró 3601,922 s con 165/165. Coincidieron parcialmente en perfiles independientes y hubo trabajo de GPU. Estas corridas verifican estabilidad, sin comparar rendimiento. La evidencia compacta conserva primeras y últimas muestras, mínimos, medianas y máximos en contracts-1213.json.

DEFERRED para 8 y 24 horas. No se contó con una ventana supervisada continua adicional de 32 horas en este equipo compartido. No quedaron procesos desatendidos. Antes de promover la selección especulativa, registrar la primera divergencia de tokens en es/en con el mismo prefijo y separar errores de formato del contenido de JSON en el banco. Para DFlash2, capturar primero filas pos-PLE en una compilación de prueba y comparar con la sonda anterior por posición antes de conectar un verificador real.


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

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

No se modifica el runtime ni se promociona globalmente `GGML_OP_OFFLOAD_MIN_BATCH=96`. Las series 1.0.12 de 96/64 (mediana corta decode 60.22 t/s, prefill 225.83 t/s; 25 % ocupado 2/2) permanecen experimentales y se conservan en [el informe previo](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). La referencia 963971fd8 usó otro runtime/compilador/colocación, y la disponibilidad de su fuente exacta sigue sin acreditarse. No se declara una nueva comparación A/B ni paridad.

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


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# 14 de diciembre de 2026 · Server 1.0.11 · PARTIAL

Continuación de [Interop](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Se conserva el plan de 18 fases y sus criterios. No se interpreta el porcentaje orientativo como aceptación. MTP, DFlash2 y optimización especulativa siguen `DEFERRED_BY_USER`.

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


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# 14 de diciembre de 2026 · Interoperabilidad de Alfred Server

Continuación de [Catalog](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Base Server eae17a7 con el código 3f45b6a. Se mantuvieron Desktop 69083dd, CLI 90ff163, Unsloth 40163fb94c6d7bc76fc4844352d94d001457b548 y llama.cpp 1579b02545274244eb159d204218d8dfab37baf0. RTX 5070, controlador 621.01, CUDA 13.5.37, 120a. Los binarios Release se compilaron en salidas distintas. No se usaron credenciales del usuario.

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

Esta tabla cruza los siete modelos de la tabla anterior con los seis clientes. V indica VALIDATED solo para el recorrido precisado a continuación, L indica SUPPORTED_WITH_LIMITATIONS y P indica PENDING. Los resultados de SDK anteriores se conservan en [Discovery](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). No se han repetido contra 1.0.10.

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

Se mantienen PARTIAL las fases 1 a 18 del [cuadro anterior](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Avanzaron 1–5 con inventario, carga, persistencia, calibración y regresiones. En 6 y 7 se comprobó que Auto recalcula el contexto. En 8 se probaron resumen e aislamiento. En 9 y 11 hubo peticiones y diagnóstico de origen. En 10 y 16 se midió planificación de Inkling. En 12 y 13 se mantuvo la compatibilidad aditiva. En 14 y 15 pasaron pruebas de permisos, cuotas y TLS. En 17 y 18 se añadió evidencia y empaquetado de prueba.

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


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# Continuación de recursos · 14 de diciembre de 2026

Estado global `PARTIAL`; Server actualizado de 1.0.11 a 1.0.12 y Desktop permanece en 1.0.9. Un agente, sin despliegue ni push; sin cambios en pesos, instalación habitual, credenciales o Unsloth. Las evidencias anteriores se conservan como resultados históricos.

## Política vigente de estabilidad

Por instrucción expresa del usuario, los criterios de 8 y 24 horas son `DEFERRED_BY_USER` hasta la consolidación final. Se mantienen `tests/endurance.py` y sus instrucciones históricas. No ejecutar pruebas de varias horas durante estas optimizaciones. Mantener pruebas cortas, ciclos de carga/descarga, liberación de recursos, detección de fugas y regresiones CPU/CUDA. El aplazamiento no bloquea fases ni instaladores y no acredita estabilidad prolongada.

## Validación real reportada por el usuario

OpenCode en macOS, Qwen4 xhigh: descubrimiento, `/effort`, razonamiento histórico, inspección del proyecto, lecturas y herramientas, continuación tras herramientas, compactación y análisis posterior satisfactorios; sin `Unsupported parameter`. La interfaz informó 4 pensamientos, 10 lecturas, 2 herramientas, compactación de 19.3K de entrada/1.1K de salida y 3m33s. Son observaciones reportadas por el usuario, sin repetir ni inspeccionar remotamente su proyecto. La afirmación del agente de no modificar archivos no se comprobó con git. El defecto original de `reasoning_content` queda validado en esta ruta. Otros esfuerzos, escritura/pruebas, umbral de compactación y overlay siguen fuera de esta evidencia. Las tasas del cliente 802.1/78.1/294.8 no se interpretan como decode del servidor; la duplicación de texto copiado es incierta.

## Alcance técnico

Prioridad: Inkling, Qwen4, Plan Cache, Calibration Registry, selección automática y prefix caching convencional. Runtime integrado conservado en `1579b02545274244eb159d204218d8dfab37baf0`; no se establece 1024 como política global de offload. Una asignación o estimación no valida calidad a ocupación alta.

## Investigación de Inkling

La sonda `test_resource_planner` admite el argumento optativo final `trace`. Activa `GGML_SCHED_DEBUG=2` antes de inicializar el backend, filtra líneas en memoria y conserva únicamente metadatos técnicos acotados. Descarta el resto del log. No modifica el runtime fijado ni introduce diagnóstico en producción. El proceso de sonda debe ser nuevo para cada valor de `GGML_OP_OFFLOAD_MIN_BATCH`: CUDA lee esa variable una vez al inicializar el backend; no es un control seguro por etapa o solicitud. Cambiarla durante generación no implementa prefill/decode independientes.

En replay de 10498342912 bytes libres, F16, SWA compacto, contexto 98304, batch 512/microbatch 256, umbral 32 reproduce unos 3480 MiB de cómputo GPU frente a unos 394 MiB con 1024. Se observan entradas CUDA de expertos `blk.*.ffn_gate_up_exps.weight` y `ffn_down_exps.weight`. Por ejemplo `blk.5.ffn_gate_up_exps.weight` tiene dimensiones GGUF `[2304,2304,128,1]`, tipo IQ2_XXS y **175177728 bytes exactos**. El tamaño mostrado por scheduler para ese tensor es redondeado (167 MiB). `output.weight` mide 246053376 bytes y `[2304,201024,1,1]` IQ4_XS. El trace incluye probes intermedios del fitter: no sumar sus entradas únicas como si fueran simultáneamente el pico del grafo final.

El scheduler integrado crea copias al consumir en otro backend una entrada cuyo buffer no es compatible (`ggml-backend.cpp`, construcción de splits). Añade dependencias para asignarlas al comienzo del split e intenta permitir reutilización al iniciar otro split por pesos offloaded. La observación de expertos como entradas de splits identifica transferencias concretas que antes faltaban en el diagnóstico. No demuestra todavía los lifetimes exactos de cada copia, memoria reutilizada ni una equivalencia entre la suma de esas entradas y el buffer reservado. No se atribuye el salto únicamente al sesgo posicional. Los valores de nodos y fuentes provenientes del logger pueden estar truncados por el propio runtime; las dimensiones y bytes exactos proceden del directorio GGUF, sin leer valores de tensores.

La referencia local 963971fd8 sigue siendo un binario con DLLs, sin checkout reproducible confirmado de su fuente. Se conservan los hashes y diferencias de compilador de la evidencia 1.0.11. No se atribuye una mejora a un commit/kernel concreto sin esa identidad. No se copió código AGPL de Studio ni se actualizó masivamente la dependencia. La comparación de referencia anterior no es una prueba A/B del mismo runtime.

## Plan Cache

Server 1.0.12 incorpora candidatos de colocación en memoria compartidos entre estimación y **carga real**, ocho entradas/60 segundos, con cadenas de patrones propias. El hit evita `common_fit_params` pero ejecuta `common_fit_measure`, conserva reserva y verifica RAM/VRAM actuales. Fallar esa puerta vuelve al fitter. La identidad, exclusiones y límites se describen en [Resource Planner](architecture/RESOURCE_PLANNER.md). No hay persistencia ni migración de base de datos. La historia de capacidad y la caché de GET continúan siendo mecanismos distintos. El contexto automático no usa esta caché todavía.

## Registry, selección automática y prefijos

La inspección confirma retención actual de **64** calibraciones, prioridad para retirar identidades obsoletas y un frente contexto/latencia/decode acotado cuando se alcanza el límite. La tarea medida sigue siendo `short_identifier_v1_cold_prefix`, cinco repeticiones tras un calentamiento, con calidad exacta. Esto no representa programación, documentos, herramientas ni alta ocupación. No se amplía la retención ni se promueven las sondas del fitter a calibraciones. La futura comparación multidimensional debe separar tarea, ocupación, presupuesto, calidad y variabilidad, conservar fallos y evaluar fixtures de validación diferentes a los de selección; la frontera de tareas distintas no es comparable directamente.

No se cambia silenciosamente KV, batch, hilos o Flash Attention explícitos ni se anuncia óptima la selección conjunta. El siguiente paso de Registry y Automatic Profile Selection depende de ampliar evidencia de carga/calidad; permanece abierto. Los prefijos conservan tokens de la plantilla efectiva, ámbito por credencial/modelo, fallback y límite de checkpoints de 256 MiB, sin persistencia privada. No se introduce una política adaptativa de checkpoints sin medición de restauración/equivalencia.

## Evaluación de las 18 fases

Estado anterior: `PARTIAL` en cada fase según el informe 1.0.11. Se conserva el alcance original y se evalúan los criterios concretos; no se sustituye por un porcentaje. El aplazamiento de 8/24 horas es un criterio independiente `DEFERRED_BY_USER`, sin bloquear los cierres convencionales restantes. MTP/DFlash2 permanecen `DEFERRED_BY_USER`.

| Fase | Evidencia/criterio convencional de esta intervención | Pendiente para cierre y dependencia | Estado |
|---|---|---|---|
| 1 Auditoría | Fuente final, binarios, runtime y restricciones de la referencia identificados | Inventario final en segundo host; no se reconstruyó la fuente de referencia | PARTIAL |
| 2 Model Manager/split | Identidad de candidatos incluye todas las partes GGUF hermanas; validación del registro conservada | Matriz original de importación/recuperación completa | PARTIAL |
| 3 Compatibilidad | Regresiones dirigidas de las familias existentes | Limitaciones Llama/Mistral/Gemma y tareas adicionales por familia | PARTIAL |
| 4 Ciclo de vida | Cargas reales con revalidación, descarga y estabilidad corta | Presión progresiva y alternancia de familias; 8/24 h aplazadas, no bloqueantes | PARTIAL |
| 5 Calibration Registry | Retención/frontier de 64 registros auditada; no se promocionan estimaciones | Tareas/ocupación, validación independiente y selección multidimensional | PARTIAL |
| 6 Automatic Profile Selection | Candidatos reutilizados respetando controles explícitos | Selección conjunta basada en calidad y carga; depende de 5 y 16 | PARTIAL |
| 7 Contexto/planificación | Puerta no_alloc actual antes de asignar; TTL y fallback acotados | Auto-contexto persistente y calidad ocupada 96/128K | PARTIAL |
| 8 Prefijos/checkpoints | Ámbitos y representación efectiva conservados | Política adaptativa y equivalencia tras edición/error; depende de medidas de restauración | PARTIAL |
| 9 Razonamiento | OpenCode Qwen4 xhigh real reportado con compactación y continuación | Otros esfuerzos/familias y presupuestos largos; no repetir la ruta ya acreditada | PARTIAL |
| 10 Memoria/rendimiento | Tensores de expertos/transferencias identificados sin valores privados | Lifetimes/pico exacto y política mejor equilibrada; no hay paridad con referencia | PARTIAL |
| 11 API diagnóstica | Métricas aditivas de hit, elegibilidad y revalidación de colocación | Cierre de matriz diagnóstica original y coste por entorno | PARTIAL |
| 12 Catálogo Desktop | Contrato aditivo compatible; Desktop permanece 1.0.9 | Validación visual/catálogo completo remotos | PARTIAL |
| 13 Diagnósticos Desktop | Sin duplicación de políticas ni controles experimentales nuevos | Representación de evidencia/limitaciones conforme al contrato | PARTIAL |
| 14 Seguridad | No se modifica autenticación, cuotas, ámbitos ni persistencia | Completar criterios originales por rol además de regresiones locales | PARTIAL |
| 15 Acceso privado | OpenCode macOS reportado con generación/herramientas/compactación | Generación/SSE real desde Studio; no se exige repetir TLS ya acreditado | PARTIAL |
| 16 Benchmarks | Replay causal y mediciones separadas de planificación/asignación | Ampliar repeticiones/tareas ocupadas y comparación reproducible de referencia | PARTIAL |
| 17 Estabilidad/interoperabilidad | Pruebas cortas y ruta OpenCode diferenciada del simulador | Alternancia/errores y clientes restantes; 8/24 h DEFERRED_BY_USER | PARTIAL |
| 18 Documentación/cierre | README, arquitectura, seguimiento, versión y entrega de prueba | Criterios abiertos arriba impiden cierre global; no depende de ejecutar ahora 8/24 h | PARTIAL |

## Reproducción y límites de esta entrega

Usar las salidas `out/resource112-final-{cpu,cuda}`; las salidas sin `final` son compilaciones intermedias. No instalar automáticamente. El binario final debe publicar `source_revision=f3dee7abd9310d2117b790e7c29dd264e212c5735fe2b3ba77174f1b0ddc1614`. Los commits posteriores de documentación/evidencia no cambian esa revisión compilada. Todas las pruebas reales usan estado temporal, puerto loopback y claves ficticias independientes del entorno habitual.

```powershell
$s = 'out/resource112-final-cuda/alfred-server.exe'
$m = 'C:/Users/adal_/AppData/Local/AlfredServer/models'
$i = Join-Path $m 'Inkling-2-Mini-UD-IQ1_S.gguf'
$l = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
python tests/placement_cache_contract.py $s $i out/re-placement112.json --context 98304 --ubatch 32 --samples 5
$env:PATH = 'C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;' + $env:PATH
out/resource112-final-cuda/test_resource_planner.exe $i cuda 0 -1 10498342912B 98304 f16 256 -1 1 trace
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 300 --interval 10 --output out/re-short112.json
# DEFERRED_BY_USER: ejecutar solo en consolidación final, no ahora:
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 28800 --interval 30 --output out/re-8h112.json
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 86400 --interval 30 --output out/re-24h112.json
```

Para comparar umbrales, ejecutar cada proceso con su entorno propio y restaurarlo al terminar. No mutar el entorno global de un servidor activo. Rollback: conservar el instalador/binarios 1.0.11 documentados; 1.0.12 no migra la base de datos ni crea una caché persistente que deba revertirse.

## Resultados 1.0.12

### Barrida dirigida, presupuesto fijo

Contexto 98304, batch 512, SWA compacto, reserva 1 GiB, snapshot independiente 10498342912 bytes; todos son **estimados no_alloc**, no presión física ni inferencia. Las cifras son MiB truncados. No se ejecutó el producto cartesiano ni batch 256 en esta intervención.

| Umbral | Microbatch | KV | Pesos GPU | Cómputo GPU |
|---|---:|---|---:|---:|
| 32, 48, 64, 96, 128, 256 | 256 | F16 | 2187 | 3480 |
| 512, 1024 | 256 | F16 | 5269 | 393 |
| 96 | 32 | F16 | 5527 | 49 |
| 96 | 64 | F16 | 5527 | 98 |
| 96 | 128 | F16 | 3640 | 1999 |
| 96 | 64 | Q8 | 6620 | 438 |
| 96 | 64 | Q4 | 7158 | 438 |

El umbral 96/microbatch 64 es candidato experimental, no un nuevo default. Q8/Q4 no se promocionan por liberar pesos: falta su calidad real en esta configuración. La no monotonía de cómputo frente a microbatch/KV queda conservada. Los cambios de residencia de pesos no equivalen a una reducción física total de VRAM.

### Inkling, inferencia real del candidato

F16, contexto 98304, batch 512, microbatch 64, umbral 96 estable durante el proceso, seed 1234/temperatura 0, fixture de 1528 tokens, reserva de salida 512. Un calentamiento y cinco mediciones: **6/6 PASS**, JSON exacto y `stop`, sin prefijo reutilizado. Cada ejecución generó 208 tokens. Medianas posteriores al calentamiento: prefill **225.83 tokens/s**, decode **60.22 tokens/s** (59.60–60.51), TTFT **6.768 s**, HTTP **10.227 s**. Asignación nativa observada: GPU pesos 5437 MiB, contexto 3275 MiB, cómputo 98 MiB; host pesos 1955 MiB y cómputo 37 MiB. No confundir estos buffers con un pico físico.

Frente a las series históricas 1.0.11, este candidato resulta prometedor respecto de 1024/256 en prefill y decode, pero conserva TTFT más lento que 32/256. Son diferentes microbatches, colocaciones y longitudes generadas (208 frente a 217/275); no atribuir toda la mejora a una sola variable ni comparar HTTP como trabajo idéntico. No se proclama superioridad universal ni paridad con el binario de referencia.

### Plan Cache en asignaciones reales

Inkling 98304/microbatch 32, política de offload nativa: estimación inicial 15.757 s; seis cargas reales, cinco después del calentamiento. Las dos primeras no reutilizaron candidato por invalidación de identidad de memoria; planificaron 16.047 y 15.378 s. Las cuatro siguientes fueron hits revalidados de 398/404/411/386 ms, con cero llamadas al fitter y una medida independiente por hit. Mediana de las cinco cargas posteriores al calentamiento **404 ms**, frente a 15.757 s de la estimación inicial (reducción orientativa del 97.4 %). Es evidencia de cargas reales, no de GET repetido; la referencia inicial es una muestra y la comparación no constituye cinco pares independientes de arranques fríos. Calidad exacta y protocolo pasaron en la primera y última carga. Los misses son parte del resultado, no se excluyen de la mediana de cinco cargas.

CPU/Llama 4096: seis cargas reales, seis hits; planificación inicial 376 ms frente a mediana posterior cercana a 190 ms. No se garantiza un 50 % en todos los modelos/entornos. La caché solo acelera casos compatibles: reiniciar el proceso, cambiar preferencias o buckets de memoria obliga a recomputar.

### Qwen4 ocupado

Contexto 98304 F16/microbatch 256: fixture **49136 tokens**, aproximadamente 50 %, sin tokens reutilizados; calentamiento y medición **2/2 PASS**, JSON exacto y `stop`, 36 tokens generados. Medición: prefill 789.96 tokens/s, decode 48.26 tokens/s, TTFT 62.203 s y HTTP 62.977 s. GPU nativa: pesos 6019 MiB, contexto 2463 MiB, cómputo 269 MiB; host pesos 15818 MiB y cómputo 23 MiB. No valida todavía 75/90/95 %, herramientas largas ni otras tareas.

### Regresiones y estabilidad corta

CTest final CPU **14/14**, CUDA **14/14**. Pasaron las cinco familias con historial/continuación SSE; seguridad CPU/CUDA, administración, uso/cuotas, streaming y rotación en ambos backends, calibración con persistencia/cancelación/invalidez, TLS nativo en ambos backends y descubrimiento/ciclo de los siete modelos. La prueba corta CUDA pasó **30/30** solicitudes durante **300.297 s**, alternando credenciales sin reutilizar tokens entre ellas. Esto no prueba ausencia de fugas a largo plazo ni sustituye 8/24 horas.

La sonda nativa inicial CUDA falló en una aserción que exigía hit en toda carga aun cuando la memoria externa había cambiado de bucket. El servidor había realizado correctamente un ajuste completo y una asignación verificada. La prueba se corrigió para permitir ese fallback seguro y verificar fit=0/measure=1 cuando sí hay hit; las sondas corregidas de carga CPU y CUDA pasaron. También pasó el contrato nativo de prefijos/errores/cancelación en CPU y CUDA. No fue necesario cambiar el ejecutable de producción por esa corrección de prueba.

### Entrega

Instalador generado y **no instalado**: `out/installers/20261214-142929-dc8d4b/Alfred-Server-v1.0.12-win-x64-cuda-sm120a-setup.exe`. SHA256 `4f4c2d535355464d640b3ae2043ebc4cc07a34ab9177d6431bd65e043de43698`. Los **43 archivos** del manifiesto coinciden en tamaño/hash; el ejecutable empaquetado coincide con el probado. CUDA: `c5759b8646466e326660d31e7014a1ddaf962f0e8bca837b791fc65c50be25f7`; CPU: `93145cc09efa3b7aab58e800ff6c839a1d228c84398af58e59eb1ed7140c8a36`. Licencias, runtime VC y tres DLL CUDA incluidos; sin pesos. Véase [manifiesto verificado](architecture/evidence/release112-delivery.json).

El límite temporal de revisión automática impidió dos recompilaciones auxiliares inicialmente; después de continuar la sesión la revisión volvió a permitir la compilación. No queda un bloqueo de aprobación pendiente ni se eludió la revisión. No hubo push ni despliegue.

### Liberación observada en ciclos cortos

En las seis cargas/descargas de Inkling, VRAM libre tras descargar fue **9864 MiB en las seis observaciones**, frente a 930–1030 MiB con el modelo cargado. Memoria privada descargada pasó de aproximadamente 1455 a 1464 MiB y working set de 989 a 997 MiB; se conserva esa variación de unos 9 MiB, sin declararla fuga ni demostrar ausencia de fugas con seis ciclos. CPU/Llama tras descargar: privados 10–13 MiB y working set 21–23 MiB. Las muestras completas y el contador OS de pico de vida del proceso quedan en la evidencia; no son picos físicos de VRAM por solicitud. No se hizo presión física destructiva ni alternancia prolongada de siete familias.

### Continuación prioritaria

Completar ocupación 50/75/90/95 % del candidato Inkling y 75/90/95 % de Qwen4, ampliando también tareas y muestras frías independientes al 50 %; después Qwen3.5 largo y GPT-OSS con distribución/presupuesto controlados. La nueva evidencia 25/50 % no cierra ventanas completas. Probar batch 256 y KV cuantizado real solo donde la barrida lo justifique. Estudiar lifetimes/copias exactos antes de proponer backport alguno. Continuar Registry multidimensional (retención 64, tareas/ocupación/calidad), selección conjunta y checkpoints adaptativos sin sustituir preferencias explícitas. Plan Cache persistente/Auto-contexto continúa pendiente. Mantener los bancos 8/24 h aplazados hasta consolidación final. Los casos Mistral/Gemma/Llama siguen secundarios y con sus límites históricos; no se investigaron nuevos comportamientos de esas familias en esta intervención.

### Inkling, ampliación de ocupación del candidato

Umbral 96/microbatch 64, contexto 98304 F16: **24573 tokens de entrada**, 234 generados, cero tokens reutilizados, un calentamiento y una medición, **2/2 PASS** con JSON exacto y `stop`. Medición: prefill 227.15 tokens/s, decode 55.99 tokens/s, TTFT 108.183 s. Esta es evidencia al 25 % para el candidato nuevo; no acredita 50/75/90/95 % ni estabilidad prolongada. Las dos muestras y su variación se conservan, sin mezclarlas con la serie corta de cinco repeticiones.

### Qwen4, ampliación 128K

Ventana **131072**, fixture **65511 tokens** (aproximadamente 50 %), F16/microbatch 256, 36 tokens generados y cero reutilizados. Calentamiento y medición: **2/2 PASS**, JSON exacto y `stop`; sin errores de descarga observados. Medición: prefill **694.22 tokens/s**, decode **44.01 tokens/s**, TTFT **94.369 s**. El calentamiento obtuvo 683.91/39.50 tokens/s y 95.792 s de TTFT. La colocación cambió respecto de 98K: GPU pesos 5331 MiB, contexto 3263 MiB, cómputo 274 MiB; host pesos 16506 MiB y cómputo 27 MiB. No combinar esas colocaciones como si fueran el mismo punto de rendimiento. Falta 75/90/95 %, tareas de código/herramientas/razonamiento largas y más repeticiones independientes. Qwen3.5 larga y GPT-OSS ocupado no se repitieron en esta intervención.

## Evidencias y revisiones

[Resultados curados de recursos](architecture/evidence/resource-optimization-1214.json) conserva parámetros, hashes, asignaciones, calidad, tiempos, muestras de recursos y fallos; excluye cuerpos de conversación y razonamiento. [Entrega](architecture/evidence/release112-delivery.json) separa fuente compilada de commits auxiliares. Los campos de HEAD recogidos por bancos identifican el repositorio al ejecutar la prueba, no sustituyen `system/status.source_revision` ni el hash binario. La sonda final registra además hashes de su ejecutable y fuentes. Las primeras trazas tuvieron nombres de fuente incompletos en el parser; se repiten con el parser corregido. No se suman probes como un pico simultáneo.

| Commit | Alcance |
|---|---|
| f07659b | Caché de colocación para cargas reales, límites e identidad efímera, versión 1.0.12. |
| f3dee7a | TTL desde almacenamiento del candidato, traza optativa y banco de cargas reales; fuente compilada final. |
| f8fb83e | Presupuesto descendente en sonda, nombres de fuentes y OpenAPI aditiva; no cambia producción. |
| b196831 | Aserciones de sonda compatibles con invalidación legítima por memoria externa; validada CPU/CUDA. |

No se conserva un porcentaje global nuevo ni se cierran fases por añadir una función. Los criterios convencionales pendientes están enumerados arriba; las 8/24 horas y MTP/DFlash2 permanecen aplazados por decisión del usuario y no bloquean estos avances ni el instalador de prueba.


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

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

Esta entrega usa ventanas de calibración de 8192 y registra la ocupación real por muestra. No equivale a validar 8K lleno ni a validar 96K/128K. Las mediciones anteriores de contexto largo mantienen su alcance: Inkling 98304/F16/batch512/ubatch64/offload96 tuvo 6/6 en fixture corto y 2/2 al 25%; Qwen4 98304 y 131072 tuvo 2/2 por ventana al 50%. Ver [recursos 1.0.12](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). No son mediciones nuevas de 1.0.14.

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



---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# Consolidación de inferencia, contexto ocupado y seguridad · 15 diciembre 2026

## Resumen ejecutivo

Estado **PARTIAL**, Server **1.0.15**, Desktop **1.0.10**. Prevalece este informe
para esta continuación; el [informe 1.0.14](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md)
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


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# Configuración híbrida e inferencia · 16 diciembre 2026

**Entrega de prueba con criterios pendientes explícitos.** No se instaló ni se
publicó. Las 18 fases conservan estado PARTIAL; la QA visual sigue BLOCKED.

## 1. Resumen ejecutivo

Server 1.0.16 y Desktop 1.0.11 añaden configuración granular con herencia real,
opciones automáticas soportadas y valores manuales independientes del perfil.
Se preserva el comportamiento de clientes anteriores. No cambia el runtime
fijado ni se aumenta el presupuesto de checkpoints. Las 18 fases siguen
**PARTIAL** y se conservan los criterios históricos del
[informe anterior](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md).

La serie uniforme de Inkling 98304/95% pasó calentamiento, medición y held-out
en un proceso. Es exploratoria: no cumple cinco repeticiones para promoción.
La fixture nueva `tool_roundtrip` sí exige cinco muestras y held-out, argumentos
semánticos y una respuesta posterior basada en un resultado sintético nuevo,
sin ejecutar herramientas. Los controles experimentales no cambian defaults.

## 2. Repositorios y entorno

Server final: fuente nativa `ae546cec3daf19e70b0c4d1ea5f49f01e57310d96427ce2bd1a77825508402f4`,
salidas `out/interop116-final-{cpu,cuda}`. Las sondas largas principales pertenecen
a `228456e`, conservada aparte; Inkling95 usa `e8333d9`, identificado en9. Desktop: fuente compilada `410eb51`,
con contrato C# de producción. CLI y Unsloth permanecen sin cambios;
Unsloth se consultó exclusivamente en lectura, sin copiar código. El pin nativo
sigue en `1579b02545274244eb159d204218d8dfab37baf0`.

Host i5-14400F, 32 GiB nominales de RAM y RTX 5070 12 GiB, CUDA 13.5, sm120a.
Un solo agente; commits locales, sin push, despliegue ni instalación. Todos los
servidores, claves, puertos y perfiles de QA son temporales. No se modifican
GGUF, credenciales, certificados, red, firewall ni bases habituales.

## 3. Arquitectura híbrida

Ver [contrato completo](architecture/HYBRID_CONFIGURATION.md). API de
configuración 2 describe quince parámetros. Predeterminado elimina solo el
override; Automático es un opt-in real del planificador o Registry; Manual es
una restricción explícita. Contexto/capas usan sentinelas existentes, las seis
dimensiones medidas conservan fallback y los demás campos no reciben un modo
automático inventado. Manual admite herencia de otros campos, pero requiere
contexto positivo y capas no negativas resueltos.

La lectura de configuración no asigna pesos ni ejecuta planificación. Solo
publica efectivos para el modelo/revisión cargados y observables. Las escrituras
usan CAS y un flag transitorio de compatibilidad; nunca reintentan un conflicto
sobrescribiendo cambios ajenos. Los cambios se aplican en la próxima carga.

## 4. Desktop y evidencia visual

El editor utiliza rangos y modos publicados por Server, borradores vinculados a
modelo/conexión, restablecimiento individual/todos y envío de campos editados.
Muestra contexto declarado, administrativo, anunciado, histórico, estimado y
efectivo por revisión, con calidad desconocida cuando falta evidencia. La
estimación explícita corresponde a la configuración **guardada**. Previsualizar
el borrador sin guardar continúa pendiente, sin presentar un resultado obsoleto
como si correspondiera al borrador.

La QA visual está **BLOCKED**: Computer Use devuelve `window id … no longer
belongs to …; current owner is …` incluso tras recuperar el objeto de ventana
y reintentar una vez. No se obtuvo captura ni se hicieron acciones de UI. Los
procesos temporales propios se cerraron. No se certifican DPI, tamaños de
ventana, accesibilidad visual, persistencia visual ni estados visuales de error.
La compilación y los contratos HTTP no sustituyen esos criterios.
El último reintento con helper26.1212.42035 repite el mismo error de propietario
tras recuperar una ventana nueva. Se cerraron el perfil y servidor temporales;
no se capturaron imágenes ni se ejecutaron inputs.

## 5. Ejemplos individuales

```json
{"if_revision":7,"preserve_resource_overrides":true,"load_profile":"auto","n_ctx":98304,"n_batch":512,"n_ubatch":256}
```

```json
{"if_revision":8,"preserve_resource_overrides":true,"n_ctx":null}
```

El segundo ejemplo hereda contexto y conserva lote/microlote. Para seleccionar
evidencia en una dimensión medida se añade su nombre a `automatic_parameters`,
sin enviar simultáneamente un valor manual de ese mismo campo. FA Auto nativo
no equivale a FA activa observada ni a selección calibrada.

## 6. Compatibilidad, migración y rollback

No hay migración SQLite. Los flags de PATCH son transitorios y la API nueva es
aditiva. Sin el flag de conservación, un cambio de perfil mantiene el reset
histórico de contexto/capas para clientes anteriores. Desktop detecta la API y
conserva su editor anterior al conectarse a Server antiguo.

`op_offload` es una preferencia opcional de modelo; no añade una clave a
server.json. Server 1.0.15 la ignora y usa su default nativo. Restablecerla a null
antes del rollback si se requiere la misma política efectiva. Conservar el
estado y las credenciales; no restaurar bases antiguas de producción para
simular una reversión. Los artefactos 1.0.15/1.0.10 anteriores se preservan.

## 7. Contextos realmente asignados

La serie Inkling asignó exactamente 98304 tokens, con Q8 K/V y microlote64,
umbral96 exclusivo del proceso. Las pruebas híbridas cargan contextos explícitos
cortos y comprueban que una revisión pendiente no reutiliza efectivos obsoletos.
El techo administrativo sigue en 131072 por defecto, configurable hasta1048576;
no es una certificación de memoria, posicionamiento ni calidad. Los límites de
repeat_last_n y del tamaño del documento Plan Cache son límites distintos.

## 8. Ocupación realmente evaluada

Inkling: 93377 tokens nativos en calentamiento/medición y93381 en held-out,
aproximadamente94.988%. Se incluye overhead de plantilla y reserva de salida512.
Cada solicitud utiliza una credencial fría; el held-out cambia hechos,
posiciones y corrección. No hay truncado silencioso ni mezcla de procesos.

## 9. Rendimiento y comparación

Inkling uniforme95%: prefill310.83/304.58/302.73 tokens/s para
calentamiento/medición/held-out; decode51.72/53.51/52.32 tokens/s. Serie965.953s.
Fuente de esta sonda: `e8333d9`, binario experimental previo a la fixture nueva.
La colocación difiere de1.0.15; no se atribuye el cambio a una optimización causal
del motor ni se mezclan tiempos entre identidades.

## 10. RAM, VRAM y offload

En esa carga Inkling: pesos GPU6671703424bytes, pesos host1080654336,
contextoGPU1830453248 y cómputoGPU459776768; cómputohost39422752.
Son buffers del runtime, distintos de RSS y memoria global libre.

El umbral `GGML_OP_OFFLOAD_MIN_BATCH` es estático por proceso en el pin vigente;
no se cambia entre peticiones. Se añade `op_offload`, permiso nativo por contexto
para operaciones host, con defaulttrue y trazabilidad `runtime_input_only`.
No garantiza dónde se ejecuta cada kernel ni se selecciona automáticamente.
La procedencia del binario histórico Unsloth963971fd8 sigue sin identificarse;
no se afirma reproducción exacta. FA activa conserva unknown por falta de getter.

La pareja op_offload on/off pasa los tres estadios de calidad, pero asigna
6358506624/6671703424bytes de pesos GPU respectivamente, pese a49 capas en ambos.
No es colocación equivalente: la diferencia de tasas no demuestra causalidad.
Se conserva el defaulttrue y no se promociona una política. Ver [estudio y límites](architecture/OFFLOAD_POLICY_STUDY_116.md).

## 11. Automatic Profile Selection

Las seis dimensiones conservan precedencia manual, fallback, frente Pareto por
tarea/presupuesto/fixture e identidad. El contexto fijo no se reduce por cambiar
perfil. No se inventa Low Memory ni una política de colocación óptima universal.
Colocación adaptativa, objetivos adicionales y Low Memory medido siguen pendientes.

## 12. Calibration Registry

Se mantiene schema6/API3, aislamiento, cancelación, plazos, exclusión frente a
inferencia, cuotas y retención. `tool_roundtrip` divide el presupuesto entre dos
inferencias frías; verifica argumentos exactos y continuación a un resultado
nuevo, con cinco muestras y held-out. No ejecuta herramientas. Latencia/tasas
abarcan ambas vueltas; TTFT es el primer token de la primera y ocupación el mínimo
de ambas. La evidencia se limita a su fixture, sin certificar toda la ventana.

Desktop ofrece tareas publicadas, presupuestos96/192/256/512 y un candidato
opcional de seis recursos. No modifica preferencias ni activa opt-ins. Contexto,
ocupación arbitraria y objetivos no soportados por API3 no se simulan en la UI.

## 13. Bancos de pruebas

Se conservan los bancos de contexto largo, costes de checkpoint, estabilidad,
seguridad, TLS, modelos, clientes y calibración. El nuevo banco híbrido usa HTTP
real, revisión, reinicio, carga/descarga e identidad Plan Cache. El cliente de
contratos vincula los servicios reales de Desktop y utiliza un perfil temporal.
No se repite la sesión OpenCode Qwen4 xhigh ya acreditada sin cambios relevantes.

## 14. Validaciones aprobadas

CTest15/15 CPU y15/15 CUDA de la compilación nueva. Compilación WinUI y contrato
C# sin errores ni advertencias. Contrato local de cliente y aserciones del borrador
aprobados. Calibración semántica CPU/CUDA: cinco medidas y held-out, argumentos y
continuación correctos,33tokens de salida combinada por muestra medida, sin
ejecución de herramientas. Los 26 casos del contrato híbrido pasan en cada backend, y el cliente real pasa cuatro grupos de edición, conflictos, reapertura y permisos con un techo temporal de 131K. La medición privada de structured_output/256 pasa; code_analysis/256 termina normalmente, con formato válido pero sin coincidencia exacta (217 tokens), y se conserva rechazada sin modificar preferencias. La identidad final obtiene 13/13 grupos aprobados; los resultados externos opcionales se detallan abajo, sin presentarlos como requisitos del motor. Ver la [matriz de los 27 criterios](architecture/HYBRID_ACCEPTANCE_MATRIX.md), que conserva los límites de pruebas de servicios frente a UI y de rechazo NoAlloc frente a presión física.

## 15. Fallos conservados

La primera expectativa del test CAS esperaba400; el contrato devuelve409 y se
corrigió la expectativa. El sandbox rechazó la fixture junction de Windows; el
mismo banco completo pasó con permisos adecuados, sin retirar esa prueba.
El primer banco Desktop intentó 96K bajo un techo de 16K y fue rechazado correctamente; se corrigió el techo de la fixture. Seguridad buscó pesos bajo AppData del sandbox y levantó un catálogo vacío; con ruta explícita pasa18/18 por backend. OpenSSL falló al iniciar en sandbox; TLS temporal pasa36/36 con ejecución adecuada. El banco de modelos recibió erróneamente un binario CPU aunque exige CUDA; se conserva el rechazo y se repite con el backend correcto. El primer build Desktop falló por usar `FrameworkElement.IsEnabled`; el editor
se tipó como `Control` y los builds siguientes pasaron. Fallo visual descrito en4.

## 16. Limitaciones y clasificación

Implementado no equivale a validado. Las sondas largas y la comparación
`op_offload` son exploratorias, no cinco réplicas ni una política óptima universal. Previsualización de borradores y QA
visual permanecen pendientes/bloqueadas. Checkpoints adaptativos tienen un
[diseño](architecture/CHECKPOINT_ADAPTIVE_DESIGN.md), sin activación automática;
default0/cap256MiB se conservan. Presión física y equivalencia bit a bit general
no se acreditan mediante estimaciones de memoria.

## 17. Estado individual de las 18 fases

Todas parten de **PARTIAL** y conservan ese estado. Las columnas de pendientes
se añaden a los criterios acumulados en MASTER_PROGRESS y los informes previos.

| Fase | Cambio y criterio acotado | Evidencia nueva | Limitación y próxima acción |
|---|---|---|---|
|1 Auditoría|Contratos, pin y límites revisados|Código/documentación de configuración|Referencia Unsloth histórica sin procedencia; identificar fuente y flags|
|2 Model Manager|Null individual, CAS y compatibilidad|CTest y banco híbrido|Mantener matriz de shards/fallos/publicación y ampliar recuperación|
|3 Familias|Fixture genérica de herramientas|Calibración CPU Llama|No certifica siete familias; ampliar cobertura dirigida|
|4 Ciclo de vida|Revisión pendiente no fabrica efectivos|Recarga y restart híbridos|Presión física y escenarios extendidos siguen pendientes|
|5 Registry|Argumentos semánticos y continuación|Cinco medidas+held-out CPU/CUDA|Otras familias y ocupación alta por tarea pendientes|
|6 Selección automática|Restricciones manuales independientes|Borrador y HTTP|Low Memory/colocación/FA medidos pendientes|
|7 Contexto|Serie uniforme Inkling95%|Tres respuestas correctas|Exploratoria; faltan réplicas/tareas y ventanas de otras familias|
|8 Prefix/checkpoints|Diseño de activación por beneficio medido|Documento de diseño y bancos preservados|Sin política adaptativa activada ni equivalencia general|
|9 Razonamiento|Contratos nativos preservados|CTest y antecedentes|Más tareas/budgets y familias pendientes|
|10 Memoria/rendimiento|Control op_offload por contexto|Aplicación nativa e identidad|Comparativa y profiling antes de recomendar|
|11 Diagnósticos Server|Snapshot sin asignación y por revisión|API2 y banco híbrido|Memoria instantánea no es pico por solicitud|
|12 Catálogo Desktop|Editor con quince parámetros|Build y contratos C#|QA visual bloqueada; probar tamaños/DPI/roles|
|13 Diagnósticos Desktop|Tarea, presupuesto, candidato, procedencia|Servicios de producción|Preview del borrador pendiente; resolver helper visual|
|14 Seguridad|Scopes/ACL/CAS en operaciones nuevas|Contratos administrativos|Completar matriz final de cuotas/concurrencia/roles|
|15 Acceso privado|Contrato TLS conservado|Seguridad18 y TLS36 por backend|Segundo host/certificados reales pendientes; no tocar existentes|
|16 Benchmarks|Ocupación nativa, frío y held-out|Serie Inkling completa|No promoción exploratoria; ampliar comparaciones controladas|
|17 Estabilidad/interoperabilidad|Bancos cortos preservados|Regresión final y estabilidad corta|8/24h aplazados; segundo host pendiente|
|18 Documentación/cierre|Contrato híbrido, OpenAPI y diseño|Commits locales|Instaladores/manifiestos verificados; QA visual pendiente|

## 18. Pendientes conservados y aplazamientos

MTP, DFlash2, especulación y estabilidad8/24h: **DEFERRED_BY_USER**. Sus bancos,
implementaciones, instrucciones y criterios se conservan. No bloquean instaladores
de prueba ni certifican estabilidad prolongada. Los demás pendientes siguen
activos: QA visual, preview de borradores, presión física, perfiles medidos,
amortización de checkpoints, familias/tareas/ocupaciones, clientes y segundo host.

## 19. Commits

Server: e8333d9, cccb147,228456e,321d55f,9642ac3,759013e,a9d113a,ae546ce,18a121f.
Desktop:09cf0d9,1ee5c30,9583860,723574c,410eb51.
El HEAD documental final puede diferir de la fuente embebida; los manifiestos
deben conservar ambos valores. No hay push ni despliegue.

## 20. Instaladores

Se generaron instaladores de prueba, sin instalación ni push. El manifiesto de
cada payload se verificó completo; el binario Server coincide con el probado.
Desktop es self-contained y excluye los hosts de QA. Inferencia y reinicio reales
del payload Server pasan con PATH limitado al payload y Windows, sin toolkit.

- server: `H:\Projects\Alfreds\alfred-server\out\installers\20261216-205446-05805f\Alfred-Server-v1.0.16-win-x64-cuda-sm120a-setup.exe`; SHA256 `cfd883ba666eb05a1dc0e6b1aaf5483dcd58d14e1d10498e1b03ec9af23797ae`; 43 archivos verificados.
- desktop: `H:\Projects\Alfreds\alfred-desktop\out\installers\20261216-205556-d60029\Alfred-Desktop-v1.0.11-win-x64-setup.exe`; SHA256 `cfbc1480c9ecce897c764f244975cc868eade373f687079d0d65cae106e7db6c`; 595 archivos verificados.

[Identidades y entrega](architecture/evidence/release116-delivery.json).

## 21. Próximas acciones fundamentadas

Conseguir cinco réplicas antes de promover las sondas largas, ampliar tareas y
familias, medir Low Memory/FA/colocación, presión física y amortización adaptativa
de checkpoints. Completar preview del borrador, UI/DPI y persistencia visual,
cliente Hermes completo, compaction/cancelación/herramientas de clientes y segundo
host. Mantener los resultados negativos y los bancos 8/24h aplazados.

## Complemento de interoperabilidad recibido el 16 de diciembre

La ampliación complementa el prompt principal. La auditoría read-only identificó
OpenCode1.19.6/V1 frente al pluginV2>=2.0.21; V1 omite xhigh en la petición.
La configuración generada envía low/medium/high/on/off en transporte sintético.
Hermes1.0.4 duplica el carrier de historial; el adaptador explícito normaliza una
sola vez, rechaza conflictos y conserva reasoning_content canónico. Se verifican
parser y HTTP/SSE. El componente instalado de Hermes reenvía dos turnos de
inferencia real con ambos carriers iguales y recibe HTTP200; su criterio de
salida visible figura en la matriz de interoperabilidad. OpenCode CLI instalado completa su control nativo low
contra un Server temporal. Esto no acredita herramientas, compaction/cancelación,
todos los modelos ni la CLI/gateway completa de Hermes. Ningún perfil habitual,
clave o instalación se modificó. Ver [matriz y límites](architecture/CLIENT_INTEROPERABILITY.md).

### Sondas largas acotadas

Una medida por punto más warmup/held-out; no promoción Registry. Se preserva
la identidad exacta de cada serie y los buffers reales en la evidencia.

| Modelo / contexto | Ocupación | Prefill medida tokens/s | Decode medida tokens/s | Calidad de los tres estadios |
|---|---|---|---|---|
|Inkling-2-Mini-UD-IQ1_S.gguf / 98304|95%|304.58|53.51|PASS/PASS/PASS|
|Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf / 98304|90%|848.29|40.75|PASS/PASS/PASS|
|Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf / 98304|95%|849.35|40.84|PASS/PASS/PASS|
|Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf / 131072|90%|746.47|35.55|PASS/PASS/PASS|
|Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf / 131072|95%|752.84|34.48|PASS/PASS/PASS|
|Qwen3.5-9B-Q5_K_M.gguf / 65536|90%|3341.78|63.09|PASS/PASS/PASS|
|Qwen3.5-9B-Q5_K_M.gguf / 98304|95%|2874.69|53.31|PASS/PASS/PASS|
|Qwen3.5-9B-Q5_K_M.gguf / 131072|95%|2592.81|50.01|PASS/PASS/PASS|
|gpt-oss-20b-Q4_K_M.gguf / 65536 libre|90%|664.58|32.20|PASS/PASS/PASS|
|gpt-oss-20b-Q4_K_M.gguf / 65536 schema|90%|722.57|32.44|PASS/PASS/PASS|
|gpt-oss-20b-Q4_K_M.gguf / 98304 schema|95%|656.13|22.36|PASS/PASS/PASS|
|Inkling-2-Mini-UD-IQ1_S.gguf / 98304 op=on|25%|319.00|57.40|PASS/PASS/PASS|
|Inkling-2-Mini-UD-IQ1_S.gguf / 98304 op=off|25%|326.06|58.59|PASS/PASS/PASS|


---

## Histórico conservado: CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md

# Runtime117 y consolidación · 16–17 diciembre2026

Estado **PARTIAL**. Server1.0.17 y Desktop1.0.12 de pruebas. Continúa íntegro el
plan original de18 fases, el [informe116](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md)
y todos sus pendientes. Este informe prevalece para los cambios117; no convierte
evidencia116 en validación del nuevo runtime. Un agente, commits locales, sin
push, instalación ni modificación de pesos, perfiles habituales, claves,
certificados, firewall, red, bases habituales o configuración global de CUDA.
CLI y Unsloth habituales permanecen sin modificaciones.

## 1. Motor y procedencia

Se cambió efectivamente FetchContent de llama.cpp v1.1.1
`1579b02545274244eb159d204218d8dfab37baf0` a la release oficial v1.2.0,
`7b923e60af99239b876f33c192b736623ab573cf`. Ver [auditoría, APIs y rollback](architecture/RUNTIME_MIGRATION_LLAMA_1_2_0.md).
No se confundió el tag con ggml, una versión de Studio o un fork.
CMake valida HEAD de las fuentes, incluidos overrides offline, contra el pin.
Las compilaciones usan directorios y checkout nuevos. Baseline116 CPU/CUDA e
instaladores16/11 copiados con hashes; [manifiesto](architecture/evidence/runtime117-baseline.json).

Fuente funcional final Server: `51c43e969060b27316b33a2266beab8e9cc8aad7493f6b42036c298ae184814e`.
Fuente Desktop: `aae9cb60b61c6fc65da47cbd5e1fce531701cae257cc6cd0bf8b403e6b7f75e3`.
SHA-256 CPU final: `89d96725e53ae9f79b59d4aa0c8cb6c5d3fbe227d373a0aedf35bdbe06ecd91b`.
SHA-256 CUDA final: `bde33dfc7681bf121b5edbb35094353894bb500022bcdd93498a7f1fdd43685f`.
Los commits posteriores de bancos y documentación no cambian esas fuentes funcionales.
La primera configuración incrustaba12b99 aunque contenía cambios sin commit;
se conserva como preliminar. Se reconfiguró expresamente antes de cada identidad
final; ni los binarios7732/e744 ni sus instaladores son la entrega final51c.
Las cifras A/B pertenecen a la compilación intermedia2fdfd3a, preservada aparte,
y no se transfieren como mediciones del ejecutable51c.

## 2. Unsloth y oportunidades

La referencia oficial es **v0.1.935-beta**, commit
`d199f17f0726e43e6d13a9ca5d0a3f5a09fa619c`; no se encontró un tag estable935.
La biblioteca Python declara2026.12.9; no identifica libllama integrada.
La revisión se hizo en otro clon, comparando contra c7e65d0455. Ver
[auditoría y clasificación de oportunidades](architecture/UNSLOTH_0_1_935_REVIEW.md).
Se encontraron cambios de catálogo/contexto nativo descargado, planificación de
Qwen4 por microlote/caché de expertos y enlace PCIe, correcciones de aislamiento
de razonamiento y BOS. No se copiaron fuentes AGPL de Studio ni se atribuyeron
sus cifras de otro hardware a este host.

El nuevo runtime aporta kernels Inkling, MoE/Blackwell, BF16 y KV CPU tiled.
Se aprovechan los que se ejecuten en el grafo nativo del modelo, sin asumir que
una opción de llama-server existe como API pública en Alfred. Servicio, MCP,
UI, compaction y caché de expertos de llama-server no se anuncian como funciones
de Alfred. No se elimina el planificador, scheduler, seguridad ni checkpoints
propios por analogía. La matriz de migración identifica alcance, riesgo y decisión.

## 3. Cambios propios

Se adaptó la procedencia de plantilla a `part.is_input()`, conservando la
tokenización literal de entrada y su redacción en diagnósticos. El primer build
detectó esa incompatibilidad real. Se añadió preview privado del borrador con
CAS, validación compartida de settings y resolución contra el manifiesto
candidato. Registry usa los mismos gates de identidad/calidad, sin calibrar
durante la consulta. No se escriben preferencias, planes, catálogo ni historial;
no se asignan pesos ni se descarga un modelo activo. Se mantiene15 recursos y
los modos independientes. Ver [contrato y QA manual](architecture/DRAFT_PREVIEW.md).

Desktop12 añade estimar borrador sin guardar, negocia la capacidad y conserva
la estimación guardada separada. Descarta respuestas si cambian borrador,
modelo o conexión; cambios de perfil/campo invalidan el texto de estimación.
No duplica reglas de planificación. Nuevos controles nativos no verificados,
calibración arbitraria de contexto/ocupación y objetivos inexistentes no se simulan.

Automatic Profile Selection conserva sus seis dimensiones medidas, restricciones
manuales, selección por tarea/presupuesto, Pareto y fallback. Preview permite
evaluar esa resolución sin activarla. **No se completó** la búsqueda conjunta de
colocación/FA ni una política Low Memory medida. Performance conserva su contrato
de GPU completa. FA activa sigue unknown y op_offload conserva defaulttrue.
El umbral de CUDA sigue estático por proceso. No se cambian defaults por el changelog.

Checkpoints conservan default0/cap256MiB, RAM volátil y aislamiento. No se implementó
activación adaptativa sin la evidencia de amortización requerida por el diseño.
No se promueve evidencia de ventanas116 como validación de ventanas117.

## 4. Evidencia nueva y fallos conservados

Final51c: `out/runtime117-caps-cpuqa.json` contiene14 grupos y
`out/runtime117-caps-gpuqa.json`10 grupos, todos exit0. Incluyen CTest15/15 por
backend, preview19 casos por backend, híbrido26, seguridad18, TLS36,
aislamiento administrativo, Auto21 con rollback, herramientas semánticas
Llama/Inkling, servicios C# de producción5 grupos, ciclo de streams y contratos
nativos. Registry116→117→116 usa la misma DB/clave temporal, conserva registros,
los invalida por identidad y recupera jobs interrumpidos; no restaura credenciales.
Checkpoints Qwen3.5 opt-in256MiB verifican restauración, edición y aislamiento;
sus tiempos son evidencia funcional, no una política adaptativa amortizada.

Las capacidades persistidas ahora se ligan al SHA del ejecutable, entorno,
pesos y plantilla y al digest del contenido. Snapshots antiguos, ajenos o
malformados no se anuncian como capacidades actuales. Se conserva historial
privado acotado a4; identidad, digest e historial no se exponen en el catálogo.
La inspección nueva sin pesos permite variantes de sintaxis verificadas por
plantilla cuando no hay snapshot nativo actual; no certifica inferencia.
Contrato final CPU y CUDA Qwen3.5/Inkling/GPT-OSS/Qwen4:12 casos por ejecución.
Ver `out/runtime117-capability-identity-cpu.json` y
`out/runtime117-capability-{qwen35,inkling,gptoss,qwen4}-cuda.json`.

Inferencia final51c: historia de razonamiento GPT-OSS SSE con ambos aliases,
OpenCode instalado1.19.6 con catálogo generado y variante low, y Hermes instalado
AIAgent con dos turnos pasan (`out/runtime117-final-{history,opencode,hermes}.json`).
Son inferencias reales en perfiles temporales. No certifican todas las variantes,
familias, tools/compaction/cancelación ni el CLI/gateway completo de Hermes.
Once contratos del generador OpenCode pasan. macOS2.5.1 conserva su pendiente;
[procedimiento preciso de refresco](CLIENT_SETUP_OPENCODE.md), sin borrar cachés
globales ni tocar el perfil habitual.

La [comparación medida](architecture/RUNTIME_BENCHMARK_117.md) separa Auto de
controles Manual. **Qwen4 híbrido tiene regresión real de decode cercana al27%**
con pesos, entradas y longitud generada iguales. El cambio de colocación Auto
no basta para explicarla. No se entrega como reemplazo universalmente más rápido.
Inkling mejora8,84% en el punto32K medido; GPT-OSS cambia mucho en Auto y3,61%
en el control Manual. Los cambios son específicos, sin atribución causal a un kernel.
RAM/VRAM se reportan por buffers nativos; no hay reducción física universal probada.

Qwen3.5 en98304/Q8 K/V/ubatch64 alcanza ocupación94,973%, cinco medidas más
calentamiento y held-out, calidad correcta. Llama code8K e instrucciones32K
pasan sus bancos. Son fixtures sintéticas; no certifican todas las tareas ni128K.
El A/B Qwen3.5 corto inicial tiene cinco medidas correctas pero ERROR al construir
el held-out por resolución de ocupación; se conserva incompleto y no se declara PASS.
La repetición32K pasa cinco medidas+held-out en ambos motores (-3,84% decode).
El final51c pasa además una sonda held-out independiente96K, sin transferir las
cinco repeticiones de la compilación2f.

Se preservan también: incompatibilidad inicial de plantilla corregida, dos fallos
CTest por lectura JSON nula corregidos antes del15/15, identidades preliminares,
fallos de ocupación antes de inferir y el primer payload que exigía conteo nativo
sin cargar después de restart. El banco corregido carga antes del conteo; no se
relajó calidad. Los resultados fallidos permanecen separados de sus repeticiones.

## 5. QA visual

Desktop WinUI12 compila, y ClientContract compila con0 errores/advertencias.
Computer Use42035 identifica erróneamente la ruta instalada del proceso propio
del build y vuelve a rechazar la propiedad del HWND, incluso después de refrescar
ventanas. Se intentó captura y una recuperación:0 capturas,0 inputs. Se cerró
solo el PID propio después de comprobar su ruta. **BLOCKED**, sin validación
visual de DPI, tamaños, controles, errores, persistencia o permisos. Procedimiento
manual reproducible en DRAFT_PREVIEW.md; contratos de servicios no sustituyen UI.

## 6. Revisión de18 fases

La evidencia histórica se conserva en el plan y los informes enlazados. Ninguna
fase se cierra cambiando su aceptación; cada celda se limita al criterio medido.

| Fase | Criterios y evidencia nueva | Pendientes/bloqueos; estado |
|---|---|---|
|1 Auditoría/baseline|Pins oficiales, clon aislado, hashes y copias116; auditoría935|Auditorías/preservación cerradas como criterios independientes; no certifica todo el plan; PARTIAL|
|2 Model Manager|CTest manager y junction finalCPU; originales sin cambios|Descarga/reanudación, presión física y matriz completa de arquitecturas; PARTIAL|
|3 Compatibilidad|Adaptación de procedencia, plantillas y contratosCPU|Certificación siete arquitecturas/runtime y cuantizaciones; PARTIAL|
|4 Estabilidad/ciclo|Restart de bancos, cancelación y rollback temporal|Liberación física bajo presión y estabilidad prolongada diferida; PARTIAL|
|5 Calibration Registry|Stale por identidad y rollback116→117→116 finalCPU, job interrumpido|Más arquitecturas/tareas/ocupaciones y cinco réplicas; PARTIAL|
|6 Automatic Profile Selection|Resolución del candidato privada compartida con activación|FA/colocación/LowMemory medidos y búsqueda conjunta completa; PARTIAL|
|7 Contexto/plan|Preview no_alloc privado,15 recursos y CAS sin persistencia|96K sintético medido;128K y presión física pendientes; PARTIAL|
|8 Prefijos/checkpoints|Default0/cap256 preservados; contratos nativos preliminaresCPU|Qwen3.5 funcional nuevo; amortización, presión y adaptación pendientes; PARTIAL|
|9 Razonamiento|Alias Hermes conservado y transporte estático|GPT-OSS SSE/aliases nuevo; matriz completa por familia pendiente; PARTIAL|
|10 Memoria/rendimiento|Auditoría kernels y contabilidad propia conservada|Qwen4 -27% controlado; causa y profiling dirigido pendientes; PARTIAL|
|11 DiagnósticosServer|Identidad exacta y scope draft; FA unknown honesto|Profiling kernels/transferencias y todas las condiciones de recursos; PARTIAL|
|12 CatálogoDesktop|Preview negociado y5 grupos de servicios reales|QAvisual, ocupación/búsqueda/calibración avanzada; PARTIAL|
|13 DiagnósticosDesktop|Estimación guardada vs borrador y obsolescencia|QAvisual/DPI y comprobación de todos los estados; BLOCKED visual/PARTIAL fase|
|14 Keys/seguridad|18 permisos,36TLS y cuotas/SSE finalCPU|Matriz restante y segundo host; PARTIAL|
|15 Acceso privado|TLS local temporal; sin alterar certificados/red usuales|Segundo host/macOS físico; PARTIAL|
|16 Benchmarks|Bancos preservados, comparador estricto de artefactos públicos|A/B2f separado de51c, corpus amplio y métricas físicas pendientes; PARTIAL|
|17 Estabilidad/interoperabilidad|OpenCode CLI y Hermes AIAgent reales en51c, perfiles temporales|Clientes completos, compaction, cancelación, macOS; PARTIAL|
|18 Documentación/cierre|Auditorías, OpenAPI, contrato de preview y rollback|Entrega con hashes y payload; restantes criterios convencionales explícitos; PARTIAL|

El criterio independiente de preview API/servicios se satisface en CPU final;
su aceptación visual sigue BLOCKED. La invalidación de capacidades por identidad
y privacidad del historial tiene contratos finales CPU/CUDA propios. La auditoría de pins y preservación de
baseline tiene evidencia propia. Esto permite reconocer avances concretos sin
declarar completas fases con criterios restantes.

## 7. Entrega y límites

Instaladores de prueba Server1.0.17 CPU/CUDA sm120a y Desktop1.0.12,
manifiestos, hashes y verificación del payload se enumeran en
[la evidencia de entrega](architecture/evidence/release117-delivery.json).
Se conservan los16/11 y los preliminares117. No se ejecuta ningún setup.
La identidad compilada se distingue del commit documental de empaquetado.

| Paquete de prueba | Instalador local |
|---|---|
|Server17 CPU|[Alfred-Server-v1.0.17-win-x64-cpu-setup.exe](H:/Projects/Alfreds/alfred-server/out/installers/20261217-102805-164452/Alfred-Server-v1.0.17-win-x64-cpu-setup.exe)|
|Server17 CUDA13.5 sm120a|[Alfred-Server-v1.0.17-win-x64-cuda-sm120a-setup.exe](H:/Projects/Alfreds/alfred-server/out/installers/20261217-102811-b060e6/Alfred-Server-v1.0.17-win-x64-cuda-sm120a-setup.exe)|
|Desktop12|[Alfred-Desktop-v1.0.12-win-x64-setup.exe](H:/Projects/Alfreds/alfred-desktop/out/installers/20261217-102824-03f81e/Alfred-Desktop-v1.0.12-win-x64-setup.exe)|

Los SHA-256 completos y los manifiestos están en la evidencia de entrega. La
verificación compara bytes y SHA de41/46/595 archivos y el ejecutable con el
build probado. CUDA contiene170 cubins sm_120a; se inventariaron dependencias
del ejecutable final. Las pruebas payload limitan PATH a payload+Windows,
usan datos temporales y validan inferencia y reinicio. CPU cubre Llama; CUDA
cubre Llama/Inkling/Qwen3.5/Qwen4/GPT-OSS/Gemma/Mistral, con esquema JSON de
campos libres (sin respuestas enumeradas) y GPT-OSS low. Esto certifica el
smoke descrito, no calidad general ni rendimiento de todas las familias.

Rollback: usar los binarios/instaladores preservados16/11, conservar el mismo
directorio de datos y credenciales, sin restaurar una DB antigua. El contrato
temporal116→117→116 comprueba aislamiento por identidad y recuperación. La
instalación habitual no se ha cambiado. La regresión Qwen4 debe considerarse
antes de escoger117 para ese modelo; su causa sigue pendiente.

Low Memory medido, búsqueda conjunta completa y checkpoints adaptativos siguen
pendientes; no se inventa una política sin medición. FA efectiva sigue unknown.
MTP, DFlash2, otras técnicas especulativas y8/24h son **DEFERRED_BY_USER**.
Segundo host/macOS, QA visual/DPI y cobertura integral de clientes siguen pendientes.
Estabilidad corta CUDA300 segundos: PASS. Nsight: **BLOCKED**,
`ERR_NVGPUCTRPERM` al acceder a contadores; no se cambia la configuración global.
La sonda de acceso no atribuye kernels de Qwen4.

## 8. Respuestas a los18 puntos solicitados

| Punto | Resultado y límite |
|---|---|
|1 Actualización efectiva|Sí: fuentes, build y runtime v1.2.0; CPU y CUDA aislados.|
|2 Commit exacto|7b923e60af99239b876f33c192b736623ab573cf, tag oficial comprobado.|
|3 Unsloth935|Tag0.1.935-beta; planificación Qwen4/microlote/PCIe, contexto/catálogo, razonamiento y BOS auditados; sin copiar AGPL.|
|4 Capacidades aprovechables|Kernels nativos Inkling/MoE/Blackwell según grafo; no se anuncian servicios de llama-server como API de Alfred.|
|5 Implementado|Pin validado, adaptación de plantilla, preview privado/CAS, aislamiento total del placement cache, snapshots ligados al runtime, variantes frescas y Desktop12.|
|6 Simplificaciones|Validación/aplicación de configuración y calibración compartidas; no se elimina scheduler/seguridad/Registry/checkpoints sin equivalencia probada.|
|7 RAM/VRAM|Buffers por caso en el benchmark; Auto mueve pesos en Qwen4/GPT-OSS; no hay ahorro físico universal demostrado.|
|8 Rendimiento|Inkling +8,84% en su punto; Qwen4 -26,96% controlado; restantes resultados y comparabilidad en el benchmark.|
|9 Contexto largo|Qwen3.5 96K/94,973% sintético cinco medidas+held-out; no certifica128K ni tareas generales.|
|10 Regresiones|Sí, Qwen4 híbrido; diagnóstico causal pendiente y baseline preservada. Calidad de las fixtures pasa; no implica ausencia global de errores.|
|11 Automatic|Preview comparte resolución, aislamiento de caché y capacidades por identidad; seis dimensiones existentes conservadas; búsqueda conjunta completa pendiente.|
|12 Low Memory|Sin nueva política medida/promovida; pendiente explícito.|
|13 Checkpoints adaptativos|Pruebas funcionales Qwen3.5 y costes; default0/cap256MiB, adaptación no implementada sin amortización medida.|
|14 OpenCode/Hermes|Catálogo no reutiliza capacidades antiguas; fallback solo con inspección fresca; refresco preciso documentado; CLI OpenCode y AIAgent Hermes reales pasan en alcance limitado. MacV2 pendiente.|
|15 Desktop|Estimar borrador sin guardar, separado del guardado, negociación y rechazo de respuestas obsoletas; QA visual bloqueado.|
|16 Criterios cerrados|Preservación baseline, pin efectivo, preview API/servicios y aislamiento/privacidad de snapshots tienen evidencia independiente. Ninguna fase entera se cierra artificialmente.|
|17 Pendientes|Causa/regresión Qwen4, búsqueda conjunta, Low Memory, adaptación, presión física, visual, segundo host y cobertura amplia; especulación/8–24h diferidos.|
|18 Instaladores|Server17 CPU/CUDA y Desktop12, rutas y SHA-256 en release117-delivery.json; sin instalar ni publicar.|
