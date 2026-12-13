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
