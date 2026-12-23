# Trazado por fases · 21 de diciembre de 2026

Estado VALIDATED para captura y correlación; PARTIAL para investigación de CPU.
El build diagnóstico habilita `ALFRED_INFERENCE_TRACE`; el build normal lo deja
desactivado. Los rangos usan `alfred.model_load`, `alfred.prefill` y
`alfred.decode`. La extensión diagnóstica Windows agrega cuatro marcas CPU
numéricas con nombres fijos (sección inferior). Ninguna contiene prompts, tokens,
rutas, claves ni identificadores.

`tests/inference_trace_capture.py` usa un perfil temporal, pesos existentes,
entrada sintética y cierre explícito del servidor. Captura CUDA/NVTX sin sampling
ni context switches privilegiados. Su modo predeterminado `node` recoge los
nodos internos de los grafos CUDA. El modo `graph` omite esos nodos; sus tiempos
de grafo no se pueden sumar a los de kernels que ya los incluyen.

`scripts/analyze-inference-trace.py` lee el SQLite exportado sin modificarlo.
Asigna APIs al rango del mismo hilo y actividades GPU mediante correlación de
lanzamiento y proceso. Una actividad asíncrona que termina en otra fase conserva
la fase donde se lanzó. Lo no correlacionado queda explícitamente sin atribuir.
Nueve contratos verifican cruce asíncrono, aislamiento de proceso, rechazo de
trazas sin rangos, grafos separados, Flash Attention observada o unknown,
intervalos solapados, clipping host, unión de nodos y sincronización como subconjunto.

## Qwen4 híbrido medido

Binario diagnóstico SHA-256
`004ff3162930e79fbe3b484edfa2d71377bc72a3753a853a029a9030defc1b3e`.
Configurado sobre HEAD `f54f014…` con cambios aún sin commit; estos se conservaron
en `5bd49f4…`. **No es un build limpio de ese commit ni el candidato final18**.
Pin llama.cpp `7b923e60af99239b876f33c192b736623ab573cf`. Qwen4 IQ2_XXS local,
contexto4096,12 capasGPU, batch512/microbatch64,8 hilos efectivos, KV F16,
op_offload conservado y especulación desactivada. Entrada483 tokens, salida36;
JSON exacto y `stop`, protocolo PASS.

| Fase real | Rango CPU (ms) | Kernels correlacionados | Suma de duración GPU de kernels (ms) |
|---|---:|---:|---:|
| Carga | 5813,46 | 0 | 0 |
| Prefill | 7076,03 | 24808 | 272,475 |
| Decode | 2308,91 | 21360 | 99,702 |

Transferencias registradas por fase: carga3 382 393 088 bytes HtoD;
prefill29 627 984 932 HtoD y819 027 168 DtoH;
decode28 851 584 HtoD y49 324 032 DtoH, además de copias DtoD.
No se interpreta el tamaño de las transferencias como ancho de banda PCIe.

En prefill destacan kernels `mul_mat_q` y49 124 llamadas host a
`cudaMemcpyAsync` (5135,45ms acumulados). En decode destacan `mul_mat_vec_q`;
se registran5263 `cudaStreamSynchronize` (140,71ms host acumulados),
3836 `cudaMemcpyAsync` y881 `cudaGraphLaunch`. Los rangos no proporcionan
por sí solos un perfil de funciones CPU. No restar tiempos GPU del rango CPU
para inventar tiempo CPU exclusivo; colas y ejecuciones asíncronas se solapan.

Se observaron kernels Flash Attention ejecutados en prefill y decode de esta
configuración. Esto no convierte el estado público unknown en true para otras
solicitudes, modelos, KV o binarios. Cero actividades sin correlacionar en esta
captura. Los contadores de nodos y APIs incluyen el trabajo de esta solicitud,
no un porcentaje global de toda la vida del proceso.

Evidencia local: `out/qwen-phase-trace-nodes-1221/{report.json,trace.nsys-rep,trace.sqlite,phases.json}`.
Captura inicial graph: `out/qwen-phase-trace-1221/`; conserva su propio desglose
de grafos y no se usa para contar todos los kernels de decode. Había compilación
CPU activa: estas duraciones tienen además sobrecoste de profiling y **no son
benchmarks comparables ni evidencia causal de una ganancia**. El A/B sin profiling
se ejecuta después de terminar compilaciones y otros trabajos de inferencia.

No se cambiaron permisos del driver ni configuración global. El help local de
Nsight indica que context switches process-tree/system-wide requieren admin;
esa captura no se solicitó. El análisis de stacks CPU y estabilidad prolongada
no queda certificado por estas trazas.

## Reanálisis de intervalos · 22 de diciembre

El analizador schema2 conserva la captura original y genera `phases-r2.json`.
Registra SHA-256 tanto del SQLite como del analizador. Las uniones cuentan cada
intervalo una sola vez aunque se solapen kernels/copias; nunca añaden encima
el rango agregado del grafo. La cobertura de APIs host se recorta al rango
NVTX; la actividad GPU mantiene su atribución por lanzamiento asíncrono.

| Fase | Unión APIs CUDA host (ms) | De ella, APIs de sincronización (ms) | Resto del rango host (ms) | Unión GPU kernels o copias (ms) |
|---|---:|---:|---:|---:|
| Carga | 1087,482 | 32,841 | 4725,974 | 1000,669 |
| Prefill | 6215,055 | 445,031 | 860,971 | 2507,564 |
| Decode | 304,390 | 140,711 | 2004,518 | 95,634 |

El resto host **no es CPU ocupada ni tiempo CPU exclusivo**: puede incluir
trabajo de Alfred/llama.cpp, otros waits y planificación del sistema. Del mismo
modo, la duración de una API de sincronización incluye ejecución host/driver y
espera; no mide únicamente espera GPU. Las uniones GPU pueden cruzar el fin
del rango host y no son utilización de dispositivo ni porcentajes de decode.
No se suman las columnas host/GPU para reconstruir latencia.

La separación muestra dónde seguir investigando: las APIs CUDA concentran gran
parte del rango host de prefill; decode deja2004,518ms fuera de ellas sin stacks
que permitan atribuir funciones CPU. Se conservan la compilación concurrente y
el overhead de la captura como limitaciones. Es información nueva extraída de
la misma traza, sin nueva ejecución de inferencia ni cambios de permisos.
Evidencia compacta: [fases y cobertura](evidence/inference-phases-1222.json).

## Contabilidad CPU por fase · 22 diciembre · VALIDATED_SCOPED diagnóstico

Fuente diagnóstica congelada767df72; build CUDA nuevo y17/17 CTest PASS.
Captura real Windows sin elevación PASS, cuatro contadores observados en cada
fase y JSON exacto. El analizador schema3 pasa14 contratos. Las cifras anteriores
conservan sus binarios y schema2 originales; no se comparan como ganancia.

[NVIDIA](https://docs.nvidia.com/nsight-systems/InstallationGuide/) documenta
que sampling CPU y context switches Windows requieren elevación. Las trazas
actuales no contienen tablas de muestras CPU ni OSRT. No se cambian permisos
ni políticas del controlador. La nueva ruta usa handles del propio proceso/hilo
con [GetProcessTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesstimes)
y [GetThreadTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadtimes).
No carga un profiler privilegiado ni obtiene stacks.

En builds ALFRED_INFERENCE_TRACE Windows, cada rango toma contadores acumulados
de usuario/kernel al iniciar y antes de terminar. Emite sus diferencias como
payload uint64, unidades100ns, en cuatro marcas de nombres fijos:
alfred.cpu.process.user_100ns, alfred.cpu.process.kernel_100ns,
alfred.cpu.thread.user_100ns y alfred.cpu.thread.kernel_100ns. Si falla una
consulta o retrocede el contador, no se inventa un cero. El destructor no repite
las marcas si finish ya cerró el rango. Builds normales no ejecutan estas llamadas.

El analizador convierte a ns y asocia marcas al rango más interno del mismo
hilo. Métricas ausentes permanecen null; duplicadas o inválidas se rechazan.
La contabilidad de proceso suma todos sus hilos, incluidos workers OpenMP y
trabajo concurrente del propio servidor; puede superar la duración de pared.
La del hilo lanzador omite los workers. Kernel mode significa CPU del sistema
operativo, nunca kernels CUDA. Las ventanas de contador difieren ligeramente
de los límites NVTX por las propias llamadas de medida y dependen de la
resolución del OS. No sumar contadores, APIs y GPU para obtener latencia ni
convertirlos en porcentaje de uso exclusivo de decode.

La captura opcional require-cpu-counters exige cuatro métricas observadas y
CPU de usuario positiva en cada una de las tres fases, más calidad exacta del
fixture. Registra si el proceso estaba elevado. La captura real posterior a la interrupción
está en out/trace119-cpuaccount-capture-r2 y su estado terminal en
out/trace119-cpuaccount-suite-r2.json. No se instala ni empaqueta este binario
instrumentado; los instaladores19 siguen correspondiendo a1879fc2.

### Resultado real de contabilidad CPU

Binario f0de6e6feb51052cdbd4e3a74ca5769d92d50ef2582efdaf6470faaee5abe396,
fuente limpia767df7250b1ebc02d67433efe6859c17ceee6147cff6742a6b0f66ef6e6918da.
Windows elevated=false; CPU accounting complete=true. Qwen existente, contexto4096,
Manual12 capas, F16, batch512/u64, hilos8/8,483 tokens de entrada y36 de salida.
Calidad JSON exacta y stop, protocolo PASS. Tres rangos, sin actividades GPU
sin correlacionar. FA observada solo en esa captura/configuración.

| Fase | Pared NVTX (ms) | CPU proceso, suma de hilos (ms) | CPU hilo lanzador (ms) |
|---|---:|---:|---:|
| Carga |2431,769|2156,250|2125,000|
| Prefill |7678,328|54531,250|5812,500|
| Decode |2184,878|16953,125|2062,500|

La columna de proceso incluye el hilo lanzador: no sumarlas. Tampoco sumarlas
con CUDA. Los contadores almacenan unidades100ns, pero los valores observados son múltiplos de15,625ms; no se afirma
una resolución universal ni precisión100ns.

En prefill se observaron49124 cudaMemcpyAsync,5669,428ms host acumulados; en
decode5263 cudaStreamSynchronize,141,100ms,3836 cudaMemcpyAsync y881 lanzamientos
de grafo. Cobertura GPU de kernels/copias en decode92,732ms; no sumar duración
de grafos ni convertirlo en porcentaje de uso. La actividad CPU queda observada;
no se identifican funciones ni se demuestra que page faults, copias o un operador
concreto expliquen todo el trabajo. Stacks y causalidad por operación siguen PARTIAL.

[Evidencia, contadores separados y límites](evidence/inference-cpu-accounting-1222.json).

La contabilidad incluye también trabajo de instrumentación Nsight/CUPTI dentro
del proceso y del hilo interceptado. No aísla coste CPU del modelo; no atribuir
todo el agregado a llama.cpp ni usarlo como medición sin profiler.
