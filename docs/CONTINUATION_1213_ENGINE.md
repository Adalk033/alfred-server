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
