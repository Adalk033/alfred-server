# Pruebas del servidor

`physical_vram_pressure_contract.py` es un banco opt-in de presión física CUDA:
verifica todos los hashes GGUF antes de reservar, limita su reserva propia
a256/512/1024MiB, toca el buffer y sincroniza, y exige dejar3GiB libres tras
la reserva. Compara base/presión/recuperación con procesos nativos
nuevos, contexto8192/F16 constantes, calentamiento+5 frías+held-out. Libera
la reserva y cierra sus hijos/monitor en finally. Usa un cudart local existente;
no cambia clocks, controlador, reservas de Alfred ni perfiles habituales.
Los picos OS son de la vida del proceso de cada cohorte, incluidos carga y
solicitudes; no son picos por solicitud ni bytes lógicos de buffers. El objetivo
low_memory se guarda solo en el modelo temporal mediante Selection API y CAS
if_revision. Con Registry vacío y parámetros explícitos mide Auto/fallback;
no demuestra una política Low Memory calibrada ni una optimización global.
`long_context_consolidation.py --optimization-objective <objetivo>` negocia esa
preferencia antes de la primera asignación y conserva los demás recursos.
La opción se rechaza con `Experiment.start(plan_only=True)` antes de cualquier
escritura: un preview privado no configura preferencias por PATCH.

`physical_pressure_evidence.py --bank-dir <banco> --rejected-bank-dir <rechazado>
--output <nuevo>` reconcilia identidades, muestras, entradas y liberación física;
el segundo banco es opcional. Conserva unknown si no hay pico OS, distingue un
pico de proceso de cinco muestras de inferencia y mantiene negativos previos a
inferencia sin inventar fallos de calidad. Sus seis contratos sintéticos rechazan
mezclas de shards/fuente/entradas/KV/batch, prefijos calientes, truncamiento y
reservas sin liberación/confirmación. Ninguno ejecuta GPU ni simula mediciones.

`reasoning_history_contract.py --reasoning-effort <valor> --history-alias both
--require-reasoning-history` exige esfuerzo nativo verificado, razonamiento real
en memoria y respuestas exactas43/53. Comprueba aliases, rechazos sin filtrar
contenido privado, una llamada sintética (nunca ejecutada), historial14:00,
JSON Schema entero43 y terminación normal. `--sse` aplica al ciclo de historial
y herramientas; Schema se prueba convencionalmente porque el contrato prohíbe
combinarlo con streaming. Guarda hashes del banco/transporte y un veredicto
atómico explícito; una excepción sin mensaje sigue siendo FAIL.

Los bancos `opencode_transport_contract.py` y `hermes_transport_contract.py`
registran hashes de pesos/cliente o entrada del agente, además del ejecutable
Server y del banco. Su modo real es opt-in con `--server/--gguf`, perfiles
temporales y modelos existentes. Un fallo del banco se conserva como FAIL.
Hermes prueba el componente AIAgent, no el CLI/gateway completo. OpenCode
descarta variables OPENCODE heredadas para que no cambien el perfil temporal.

`hermes_cli_gateway_contract.py` comprueba el CLI instalado y un gateway propio
en primer plano, solo sesiones. Usa un HERMES_HOME temporal, dos puertos loopback,
safe-mode, toolsets vacíos y bloqueo adicional de solicitudes con herramientas.
Dos invocaciones CLI deben producir un único resultado exacto READY y reanudar
la misma sesión. Conserva la ruta real del lanzador para que el re-exec de Hermes
mantenga el guard de red. En Windows cierra el árbol de su Popen propio, incluidos
los intérpretes hijos del venv; nunca descubre ni detiene un gateway habitual.
Los metadatos públicos excluyen tickets, claves, sesión y razonamiento. Registra
elevación y errores de arranque por separado de las inferencias.

`openmp_ab_validation.py` ejecuta el control Windows de disponibilidad OpenMP con
fuente/pin idénticos, orden ON/OFF/OFF/ON y referencias separadas16/final. Requiere
las mismas DLLs locales para todos los ejecutables y verifica módulos cargados,
buffers, configuración completa, tokens, cinco credenciales frías y held-out
con/sin esquema. No promueve Registry. `windows_runtime_inspection.py` examina
solo módulos del hijo propio; `payload_runtime_contract.py` usa esa inspección
para rechazar un OpenMP/cuBLAS resuelto fuera del payload.

`resource_candidate_sweep.py` compara microbatch/batch, hilos, KV o colocación
con pesos locales, cinco muestras frías y held-out, más repetición final de la
base. Las puertas de reposo CPU/GPU rechazan mediciones con actividad externa;
no cierra aplicaciones ni cambia controladores/perfiles. Auto puede variar
colocación por memoria: los buffers efectivos se conservan y no se atribuye una
diferencia solo al microbatch si también cambia la distribución. Los candidatos
rechazados y fallos de reposo se conservan. Ningún ganador se aplica al usuario.

`context_capacity_progression.py` requiere tuning completo y ambas bases
aprobadas. Compara ventanas32768/65536/98304/131072 con entrada fija16384,
cinco muestras y held-out. Añade un held-out al50% de cada ventana mayor; detiene
la progresión ante cualquier fallo. Conserva F16, contexto solicitado, presupuesto
y controles. Esto distingue capacidad asignada, calidad acotada y rendimiento;
no certifica toda la ventana ni calidad general.

`capacity_evidence_summary.py --bank <json> [--bank <json> ...] --output <nuevo.json>`
reconcilia bancos inmutables tras interrupciones. Requiere cinco muestras frías
del mismo banco, calentamiento y held-out completo; acepta una sonda held-out
reanudada sin mezclar sus tiempos. Conserva fallos y asignaciones por origen,
rechaza cambios de identidad/controles/prompt y no promueve Registry. Señala
si el held-out reanudado cambió la colocación Auto; su calidad en ese contexto
no certifica la configuración original para Registry. Sus siete
contratos se ejecutan con unittest y no necesitan GPU ni pesos.

`test_installer_runtime.ps1` comprueba CRT/OpenMP de versión/arquitectura iguales
y rechazo si falta el redistribuible correspondiente. `package_manifest_contract.py`
verifica manifests/hashes de paquetes generados sin ejecutar el setup ni instalar.

`build_cache_contract.ps1` configura con compilador real sobre un directorio
nuevo en `out/`, con dependencias locales referenciadas desde otra caché.
Siembra OpenMP OFF, flags inválidos, trace ON y tests OFF; verifica que el helper
usado por `installer.ps1` renueva las sondas y solicita ON/OFF/ON respectivamente.
Es configuración solamente, sin afirmar build/CTest ni tocar cachés habituales.
Las pruebas internas no añaden comandos al flujo habitual del usuario.

`ui_session.py --second-gguf <existente>` registra un segundo modelo en la sesión
temporal para comprobar el editor por modelo conservando el modelo del chat.
No carga pesos automáticamente ni modifica el perfil habitual.

CTest ejecuta contratos unitarios y fixtures pequeños sin descargar pesos:

En Windows, `data_directory_acl` verifica acceso a configuración y modelos con
un token sin Administrators habilitado, herencia privada y publicación de una
descarga sintética. Incluye el caso de propietario Administrators que fallaba
con OWNER RIGHTS. No requiere elevar Server ni tocar datos habituales. Consulte
[causa y recuperación](../docs/architecture/WINDOWS_DATA_ACCESS.md).

```powershell
ctest --test-dir <build> -C Release --output-on-failure
```

La inferencia real es opt-in. Use un binario CPU o CUDA adecuado y los GGUF existentes; no copie modelos al repositorio. Los harnesses heredados buscan primero `ALFRED_TEST_MODEL_DIR`, después `%LOCALAPPDATA%/AlfredServer/models` y finalmente la ubicación histórica de Roaming. Fuera de Windows, indique la variable explícitamente.

```powershell
$env:ALFRED_TEST_MODEL_DIR = 'D:\Models'
python tests/model_contract.py <alfred-server.exe> out/model-contract.json
python tests/security_contract.py <alfred-server.exe> out/security-contract.json
python tests/usage_contract.py <alfred-server.exe> out/usage-contract.json
python tests/sdk_contract.py <alfred-server.exe> out/sdk-contract.json
python tests/capability_contract.py --server <alfred-server.exe> --model-dir D:\Models --output out/capabilities.json
```

SDK y capabilities requieren el SDK oficial de OpenAI instalado en el entorno de pruebas; no es una dependencia del servidor. Los contratos crean perfiles temporales y listeners loopback, y conservan sus resultados por separado del código. Capabilities comprueba controles del template, precedencia, estadísticas JSON/SSE, revisión del contexto, permisos y recuperación. Su presupuesto de razonamiento predeterminado es 512 tokens; `--reasoning-max-tokens` permite estudiar truncamientos sin confundirlos con éxito de calidad.

La prueba de Hugging Face es una descarga real explícita, acotada a un único archivo pequeño de una revisión inmutable, en `out/`. Verifica offline, catálogo, hash, registro, carga y generación CPU. Necesita acceso de red del proceso; un fallo de red se registra como fallo, no como descarga validada:

```powershell
python tests/hf_weights_contract.py --server <alfred-server-cpu.exe> --output out/hf-weights.json
```

Para comprobar el motor sin HTTP, `test_engine_contract <modelo.gguf> cpu|cuda` verifica semillas, aislamiento, exceso de contexto y cancelación. También registra coincidencias/descartes de prefijo, continuaciones, cambios de historial/system/razonamiento/sampling y cancelación controlada durante prefill con recuperación. `test_resource_planner <modelo.gguf> cpu|cuda` distingue estimaciones de asignaciones reales y verifica la descarga. No ejecute estas pruebas a la vez que una medición de rendimiento. Los reportes, logs y resultados de inferencia son artefactos locales; no deben incluirse en commits funcionales.

## Validación avanzada opt-in

`reasoning_history_contract.py <exe> <GGUF> <salida.json>` carga un único modelo aislado a 8192, reenvía el mensaje assistant completo con razonamiento, genera una llamada a `synthetic_clock`, adjunta resultados sintéticos y realiza otras dos vueltas. No ejecuta herramientas ni guarda razonamiento. `--sse` ensambla los deltas reales antes de reenviarlos; `--baseline` reproduce el rechazo con un binario previo. Conserva fallos semánticos por separado de aceptación de protocolo. `capture_contract.py` verifica la fragmentación de argumentos del simulador usando el SDK oficial; no acredita OpenCode real. Para la captura local opcional usar `python3 tests/client_capture.py --tool-cycle` con herramientas sintéticas: el servidor solo solicita `synthetic_clock`, nunca herramientas reales de un proyecto. Solo registra tipos/presencia en una lista cerrada, y el número de propiedades desconocidas.

`context_estimates.py <exe> <directorio-modelos> <salida.json> --pattern 'Inkling*' --contexts 65536 98304 --ubatches 32 128 256 --reuse-process` planifica sin asignar pesos. Para controlar el presupuesto del driver añadir `--planner <test_resource_planner.exe> --free-bytes <snapshot>`; la sonda usa SWA compacto. No es una prueba de presión física. La API y la sonda nativa deben usar el mismo runtime, caché y Flash Attention. `context_series.py` conserva además recursos tras cargar, generar y descargar; el pico OS es del proceso completo, no de una solicitud ni de VRAM.

```powershell
python -m unittest discover -s tests -p test_advanced_inference_validation.py -v
python tests/advanced_inference_validation.py --server <CUDAexe> --model-dir <pesos-existentes> --output out/context-f16.json --contexts 4096,8192 --occupancies .25,.5,.75,.925 --max-tokens 512 --repetitions 3
```

El harness crea perfiles aislados/offline en loopback, utiliza `/api/v1/tokenize` con template y reserva reales, y conserva hashes, planes, configuración, respuestas sintéticas públicas, fallos y warmups. Un archivo de salida existente se rechaza. Su criterio de calidad se declara antes de ejecutar: JSON exacto con tres identificadores al principio/centro/final y terminación `stop`. Recuperación de constantes de código, instrucciones distribuidas y resumen extractivo están disponibles con `--fixtures retrieval,code,instructions,summary,json`; no certifican calidad semántica general ni generación de programas.

Un fallo impide escalar ventanas; `--continue-on-quality-failure` permite terminar ocupaciones dentro de la misma ventana, conservando los fallos. `--cache q8_0|q4_0`, `--flash-attn -1|0|1`, `--batch`, `--ubatch`, `--threads`, `--thinking on|off` y `--reasoning-effort` permiten candidatos controlados. Compare cachés primero a igual ventana/prompt/control/presupuesto. No cambie varias variables para atribuir una aceleración. `--skip-error-recovery` separa comparaciones de throughput de overflow/cancelación. La cancelación HTTP registra la fase como desconocida cuando no puede observarla; el contrato directo del motor comprueba el prefill mediante checkpoints de batches.

`--suite scheduler` compara 1/2/4 clientes con credenciales distintas, presupuestos tokenizados antes de concurrencia y registros de uso aislados. Hay un único slot de inferencia, aunque existan varias conexiones. Esta prueba breve no sustituye un soak prolongado. Los tiempos HTTP del cliente se separan de los del servidor y los snapshots GPU son de dispositivo, sin atribución por solicitud ni afirmación de pico real. El SDK de pruebas puede instalarse en un directorio aislado de `out/` y añadirse a `PYTHONPATH`, sin dependencia de producción.

`curl_contract.py --server <CUDAexe> --model-dir <pesos-existentes> --output out/curl.json` ejecuta curl real con Bearer por stdin, catálogo restringido, errores de autorización y JSON/SSE de ambos GGUF. No usa credenciales en argumentos ni archivos; visibilidad/terminación y protocolo se evalúan por separado de calidad semántica general.

### Generación sostenida y MTP experimental

Desde la raíz de Server, con un GGUF ya disponible y una ruta de salida nueva por prueba, ejecutar de forma serial:

```powershell
$server = 'cmake-build-server-cuda/Release/alfred-server.exe'
$models = Join-Path $env:LOCALAPPDATA 'AlfredServer/models'
$q4 = (Get-ChildItem $models -Recurse -Filter 'Qwen4*00001*.gguf').FullName
New-Item -ItemType Directory -Force out | Out-Null
foreach ($depth in 0,3) {
    python tests/sustained_decode.py --server $server --gguf $q4 --mtp-draft-tokens $depth --output "out/q4-sustained-$depth.json"
}
```

La prueba usa una clave distinta por petición. Exige JSON exacto, fin normal, al menos 128 tokens de salida, cero tokens de prefijo en caché y tres repeticiones por defecto tras el calentamiento. Con MTP exige además que se hayan propuesto candidatos, que el recuento cuadre con los aceptados y no utilizados y que el modo asignado sea MTP. Los no utilizados incluyen propuestas descartadas al terminar. Un resultado sin mediana no demuestra una mejora. El fixture es deliberadamente repetitivo.

El parámetro `--layers 12` fija el perfil manual. Sin ese parámetro se estima la colocación automáticamente. Para probar capacidad de recuperación usar `advanced_inference_validation.py` con `--mtp-draft-tokens 3` y sin `--skip-error-recovery`. El objetivo de compilación opcional `alfred_spec_probe` ejecuta el ejemplo de llama.cpp mediante `tests/mtp_probe.py`. Es una medida independiente, sin el contrato de Server. Consultar [resultados y limitaciones](../docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md).

`cancelled_context_contract.py --server <CUDAexe> --model-dir <pesos-existentes> --output out/cancelled-context.json` prueba por defecto Qwen a contexto128000: siembra estado previo, construye un prompt largo con conteo nativo, desconecta SSE y exige cero retenido/capacidad completa tanto en contabilidad como en el snapshot vivo. Espera la liberación del lease después del settlement y comprueba recuperación. No genera el prompt largo completo ni certifica su calidad; verifica invalidación. Admite `--model inkling --context 16384 --cache q8_0` para el segundo GGUF. Conserva el fallo y sigue probando recuperación cuando el snapshot no coincide. Las salidas deben ser nuevas.

### Selección conjunta y objetivos (Server1.0.19)

`joint_optimization_contract.py --help` describe el banco opt-in con un GGUF
existente y perfil temporal. Requiere capacidad Selection API1, contexto8192,
F16, batch512, presupuesto512 y especulación desactivada. La búsqueda privada
solo varía microbatch/hilos y registra warmup, cinco muestras frías y held-out
por candidato antes de activar mediante CAS. Comprueba que se aplican las
mediciones, precedencia Manual, reutilización al cambiar objetivo, conversación
sin calibración y aplicación después de reiniciar. No ejecutar junto con otro
banco GPU o compilaciones. No certifica ventana completa ni óptimo global;
Auto puede cambiar colocación al variar el buffer de cómputo. Los artefactos
crudos permanecen en out; publicar solo identidades y métricas permitidas.

El contrato `build_cache_contract.ps1` configura dos veces en el mismo proceso
para detectar la reinicialización de VS que invalidaba las sondas OpenMP.
Es configure-only: no sustituye CTest ni certifica un ejecutable nuevo.

### Identidad de ejecución y presión física (Server1.0.20 candidato)

`registry_pressure_contract.py --help` exige hashes de todos los shards y del
modelo nativo antes de reservar VRAM. Usa únicamente pesos existentes, contexto
8192, F16, batch512 e hilos8/8. Crea registros temporales con cinco muestras frías
y held-out; después compara base, presión propia y recuperación. La reserva CUDA
se toca y sincroniza, y se libera incluso si falla la prueba. Ejecutar de forma
serial, sin otro banco GPU ni compilación.

`--expect safe --pressure-mib 512 --candidates 1` exige que la selección medida
se ejerza al menos una vez y que nunca se etiquete como medida una ejecución
distinta. No exige un fallback si la distribución medida todavía cabe.
`--expect safe --pressure-mib 1024 --candidates 3 --require-fallback` exige además
un microbatch calibrado diferente del valor configurado y la aplicación real de
ese valor de respaldo bajo presión. Si no se produce esa condición, el banco
falla: no certifica el fallback por haber recibido una respuesta correcta.

La comparación Python independiente incluye efectivos, buffers por nombre y
dominio, patrones ordenados, tensor split y presupuesto de checkpoints. No usa
memoria libre ni tiempos como identidad estática. Contrato de regresión:
`python -m unittest discover -s tests -p test_measured_execution_identity.py -v`.
Esto verifica el observador, no sustituye una ejecución real del banco ni
certifica memoria residente WDDM, Flash Attention activa o calidad general.

`calibration_workloads_contract.py` permite seleccionar `--workloads` y `--budget`
para probar una tarea sin repetir todas las anteriores. Negocia Execution API1,
verifica esquema7 coherente entre trabajo/registro y selección aplicada exacta.
Para tool_roundtrip exige argumentos semánticos, continuación exacta, presupuesto
total y tools_executed=false en las cinco muestras y held-out. Ninguna herramienta
externa se ejecuta. Un rechazo semántico se conserva, sin promover el registro;
reinicio se comprueba con una tarea aceptada explícita, sin borrar los rechazos.

`test_litert_adapter_contract.py` prueba únicamente el prototipo aislado de
negociación/mailbox de experiments; sus11 casos usan observaciones simuladas,
sin biblioteca o modelo LiteRT. No certifica inferencia ni backend disponible.

`native_reload_contract.py` realiza3 o5 cargas/JSON/descargas acotadas en un
perfil temporal. La ejecución Muse usa reasoning low, F16, b512/u256 y contexto
32768 fijo; exige liberación observada de VRAM, preferencias intactas y Registry
vacío después de conversaciones normales. Es estabilidad corta dirigida, sin
promoción Registry, alta ocupación ni certificación8/24h.

`opencode_transport_contract.py` distingue respuesta estática de inferencia real.
`--temperature` configura solo el agente temporal; `--temperature-cap omitted`
es un control negativo deliberado de transporte. El modo generado conserva
capacidades reales, comprueba temperatura/esfuerzo y el terminal SSE DONE. La
respuesta visible completa concatena todos sus eventos de texto, sin guardar
razonamiento. `--exact-ready` identifica un fixture nuevo inequívoco: no mezclar
sus resultados con la solicitud legacy "Reply READY." y muestreo omitido.
