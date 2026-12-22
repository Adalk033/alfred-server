# Trazado por fases · 21 de diciembre de 2026

Estado VALIDATED para captura y correlación; PARTIAL para investigación de CPU.
El build diagnóstico habilita `ALFRED_INFERENCE_TRACE`; el build normal lo deja
desactivado. Los únicos labels NVTX son `alfred.model_load`, `alfred.prefill` y
`alfred.decode`. No contienen prompts, tokens, rutas, claves ni identificadores.

`tests/inference_trace_capture.py` usa un perfil temporal, pesos existentes,
entrada sintética y cierre explícito del servidor. Captura CUDA/NVTX sin sampling
ni context switches privilegiados. Su modo predeterminado `node` recoge los
nodos internos de los grafos CUDA. El modo `graph` omite esos nodos; sus tiempos
de grafo no se pueden sumar a los de kernels que ya los incluyen.

`scripts/analyze-inference-trace.py` lee el SQLite exportado sin modificarlo.
Asigna APIs al rango del mismo hilo y actividades GPU mediante correlación de
lanzamiento y proceso. Una actividad asíncrona que termina en otra fase conserva
la fase donde se lanzó. Lo no correlacionado queda explícitamente sin atribuir.
Cinco contratos verifican cruce asíncrono, aislamiento de proceso, rechazo de
trazas sin rangos, grafos separados y Flash Attention observada o unknown.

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
