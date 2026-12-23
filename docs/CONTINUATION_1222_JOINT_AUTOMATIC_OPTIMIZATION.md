# Continuación22dic · selección conjunta y CPU por fases · PARTIAL

Continúa el plan original de18 fases. Los criterios, resultados negativos y
OpenMP causal se conservan en [la continuación21](CONTINUATION_1221_OPENMP_PHASES_AND_MUSE.md).
No importar mediciones entre binarios. Estos candidatos no cierran la iteración.

## Identidades y estados

| Alcance | Estado | Identidad |
|---|---|---|
| Server1.0.19 funcional / paquetes CPU y CUDA | VALIDATED_SCOPED | fuente1879fc2b826ee94b1899a6cc99ad92684dfca9f5f4c61aced1328c377b29175e |
| Desktop1.0.14 / paquete final | VALIDATED_SCOPED; visual BLOCKED | fuenteaba78235ba25ed07c4b3e6aacb9e19408e690ed802b0b2d2620c3f330d6d4925 |
| Instrumentación CPU diagnóstica | VALIDATED_SCOPED; sin empaquetar | fuente limpia767df7250b1ebc02d67433efe6859c17ceee6147cff6742a6b0f66ef6e6918da |
| Selección de todas las dimensiones y18 fases | PARTIAL | no confundir candidatos medidos con óptimo global |

Pin llama.cpp7b923e60af99239b876f33c192b736623ab573cf, sin cambiarlo.
CPU funcional SHA bf7ac574a190f4383d5ccbf891a1c16656ab3ab110c9aec35759701cda3d27fe;
CUDA funcional897ab549d6c57d72fd55f71a2e930bc8f75639cd959228396d6dde6d9c3f7f09.
Diagnóstico f0de6e6feb51052cdbd4e3a74ca5769d92d50ef2582efdaf6470faaee5abe396.
Los HEAD documentales posteriores no son la fuente compilada de esos paquetes.
[Manifiestos, instaladores y pruebas](architecture/evidence/release119-delivery.json).

## Implementación funcional

IMPLEMENTED: siete objetivos opt-in entre calibraciones compatibles: equilibrado,
máximo contexto asignado medido, latencia, decode, prefill, menor memoria y calidad
conservadora. Esta última exige F16 solo para KV automática; KV explícita se
conserva. Elegir objetivo o conversar normalmente no dispara calibración.

El desempate equilibrado fija el intervalo5% respecto del candidato compatible
más rápido. Evita encadenar pares de latencias cada vez mayores; se comprueban
permutaciones del contraejemplo. Cambiar objetivo no cambia identidad de ejecución.
Registros sin held-out o fixture vigente no se seleccionan, aun de schema antiguo.

La búsqueda administrativa propone como máximo ocho combinaciones acopladas;
prioriza arquitectura GGUF, no nombre de archivo. Preview privado/no_alloc,
CAS y deduplicación evitan asignar o medir candidatos inviables/equivalentes.
Cada registro necesita warmup, cinco muestras frías de prefijo y held-out.
El cliente rechaza evidencia incompleta antes de activar. Un fallo de calidad de
referencia detiene la búsqueda. La activación explícita es la única que guarda.

El cliente hereda el objetivo guardado al omitir --objective (0832f28, nueve
unitarias PASS). Calidad conservadora puede partir de fallback cuantizado para
campos opt-in sin alterar KV Manual. Los bancos GPU anteriores conservan su
hash de cliente original; no se relabelan con esta revisión posterior.

Desktop negocia Selection API1, edita un borrador ligado a modelo/conexión y
permite Auto en campos heredados conservando todos los campos Manual. Preview
no guarda; Apply guarda sin calibrar. El control se oculta en servidores antiguos.
Reset hereda equilibrado. Nueve contratos C# reales contra CPU19 PASS.

Las seis dimensiones medidas siguen siendo batch, microbatch, KV K/V e hilos
normal/batch. Contexto y ubicación GPU mantienen el fitter nativo; FA y op_offload
siguen siendo restricciones. No se completa la selección de todas las dimensiones.
Contexto asignado no equivale a calidad validada a ventana completa.

## Mediciones conjuntas nuevas

Inkling cinco candidatos y Muse cuatro: cada uno warmup, cinco muestras frías y
un held-out, calidad exacta. Quince contratos reales por modelo PASS: preview
privado, CAS, aplicación, Manual, objetivos, conversación sin calibración y reinicio.
No se importaron registros18 ni se modificaron preferencias habituales.

La reconciliación posterior comprueba configuración efectiva, buffers de pesos/
KV/cómputo y overrides de ubicación: coinciden al aplicar y tras reiniciar en ambas
cohortes. Es comprobación offline de observaciones reales, no solicitudes nuevas.
Rechaza controles negativos con GPU layers cambiadas o asignación no verificada.
El banco incorpora estas comprobaciones para futuras ejecuciones.
[Registros, rangos y límites](architecture/evidence/joint-optimization-1222.json).

![Medianas y dispersión de los candidatos](architecture/evidence/joint-optimization-1222.png)

u=microbatch; h=hilos/hilos de batch. Barras min–max de cinco repeticiones,
no intervalos de confianza. Paneles con escalas y tareas propias; no constituyen
una clasificación universal entre modelos.

Inkling: prefill855,87→1491,57t/s (+74,27% en esta cohorte). Prefill elige
u256/12/8; menor memoria u64/12/8. Entrada2243 tokens; salidas diferentes:
HTTP no aísla exclusivamente velocidad de recursos. No comparar con la cohorte18
que utilizó entrada4096 ni afirmar estabilidad estadística de diferencias pequeñas.

Muse: prefill246,64→727,28t/s, pero decode10,35→8,71t/s y HTTP7777→8059ms.
u256/8/8 desplaza aproximadamente143MiB adicionales de pesos a RAM al crecer el
buffer de cómputo. Prefill selecciona ese intercambio; menor memoria u64/8/8.
No es mejora universal ni comparación causal exclusiva de microbatch. Contexto8192,
F16, batch512, presupuesto512 constantes. El objetivo permite expresar ese coste.

Plan Cache persistente revalidado tras reinicio: Inkling481,36ms y Muse424,56ms.
Son observaciones individuales, sin optimización nueva ni A/B causal de caché.

## Build, entrega y rollback

CPU/CUDA funcionales CTest17/17; payloads, inferencia y reinicio PASS, VCOMP local.
Tres instaladores verificados sin ejecutarlos. Desktop post-UI595 archivos PASS.
El flujo del usuario permanece exclusivamente installer.ps1 sin parámetros.

Helper VS: antes, primer configure PASS y segundo FAILED en el mismo PowerShell.
La corrección ba8bcfd reutiliza solo el entorno de la misma instalación VS y
arquitectura x64. CPU/CUDA dos configuraciones consecutivas PASS desde caché
OpenMP OFF/trace ON/tests OFF/flags inválidos. Son configure-only; los paquetes
funcionales siguen siendo1879fc2. [Control VS](architecture/evidence/build-vs-reentry-1222.json).

Rollback CPU18→19→18→19 con low_memory guardado PASS.18 conserva registros y
preferencias pero rechaza mediciones stale, y genera JSON exacto.19 recupera
objetivo y calibración compatible. Misma clave/base temporales, sin restaurar
credenciales. Job interrumpido recuperado PASS. Contrato/evidencia7852270.

## Nsight y CPU observada

Instrumentación Windows diagnóstica añade cuatro payloads numéricos de nombres
fijos: usuario/kernel del proceso y del hilo lanzador. No incluyen texto privado.
Build limpio767df72, CUDA17/17 y captura real con elevated=false PASS. Cuatro
contadores observados en carga/prefill/decode, JSON exacto y stop. Analizador
schema3 pasa14 unitarias; las trazas antiguas sin marcas siguen unknown.

Decode: pared2184,878ms; CPU proceso16953,125ms sumada entre hilos; hilo
lanzador2062,500ms. El proceso incluye el hilo lanzador; no sumar esas columnas
ni sumarlas con GPU. Kernel mode es CPU del OS, no kernels CUDA. Resolución OS
no equivale a precisión100ns. No se deduce CPU ocupada de gaps fuera de CUDA.

Prefill registra49124 cudaMemcpyAsync; decode5263 sincronizaciones,3836 copias
y881 lanzamientos de grafo. CPU queda observada, pero funciones, stacks y causa
por operación siguen PARTIAL. No cambiar permisos del driver. Los tiempos
instrumentados no son benchmarks comparables ni una ganancia frente a otra traza.
[Contrato](architecture/INFERENCE_PHASE_TRACING.md) · [medidas](architecture/evidence/inference-cpu-accounting-1222.json).
El binario diagnóstico no se empaqueta; installer.ps1 mantiene trace OFF.

## Contextos: recuperación y ejecución vigente22:23

Sesiones96815/6620/43922 terminaron por interrupción. Estados out INTERRUPTED.
Wallpaper original26744 terminó; su nueva instancia9244 no se tocó en recuperación.

Muse19/98304: entradas49152,73728 y88473 PASS, JSON exacto y fin normal.95%
original quedó sin respuesta: INTERRUPTED_NOT_EVALUATED, no FAIL ni PASS.
Una sonda fría por ocupación, sin promoción Registry. Ubicación original27 capas.
[Evidencia preservada](architecture/evidence/muse-context119-1222.json).

Primer wrapper de reanudar se detuvo antes de inferir por LASTEXITCODE de exe GUI.
Su posible pausa se restauró mediante Start-Process -Wait -PassThru, exit0.
Wrapper nuevo guarda intención antes de pausar y verifica PID/fecha/código de salida.

Ahora solo sesión10418: out/resume_auto119_muse98304_95_r2.ps1; resultado
out/auto119-resume-muse98304-95-r2.json.95% con entrada93388, F16, b512/u64,
hilos8/8, low, presupuesto512. GGUF e47 verificado. Auto eligió31 capas, frente
a27 previamente: cohorte independiente, sin fusionar latencias. Comprobar resultado
y restore_required=false antes de terminar; no hay otros bancos encadenados.
Siguen Qwen32/64/96/128K y Muse131072 con ocupaciones altas progresivas.

## Bloqueos y pendientes

QA visual Desktop14 BLOCKED: Sky con selección nueva y un reintento; alternativa
CUA devuelve igual error de propietario aunque ambas rutas informadas coincidan.
Cero capturas/inputs, sesión temporal cerrada. [Evidencia](architecture/evidence/visual-desktop114-1222.json).
La guía de [computer-use SKILL.md](C:/Users/adal_/.codex/plugins/cache/openai-bundled/computer-use/26.1218.42203/skills/computer-use/SKILL.md)
indica: “Refresh the app/window selection and retry once; report the exact error if
recovery fails.” No se eludió esa comprobación. Contratos C# no certifican visual.

Hermes: log leído de forma acotada sin contenido privado;26 códigos
invalid_request_error no establecen causa ni validan CLI/gateway.
Interoperabilidad completa, cliente Unsloth, Low Memory físico, checkpoints
adaptativos, selección multidimensional, Model Manager y seguridad/segundo host
siguen PARTIAL. Hallazgos compatibles Unsloth939 se convierten en búsqueda medida;
no código AGPL, heurísticas globales, keep-alive ni política global del driver.

LiteRT conserva auditoría/API compile-only; prueba real BLOCKED sin modelo local
compatible. No descargar pesos ni habilitar backend de producción. MTP/DFlash2,
especulación y estabilidad8/24h DEFERRED_BY_USER. Checkpoints default0/cap256MiB;
op_offload y reservas conservados. No instalar, push ni modificar perfiles habituales.

## Actualización23:28 · Qwen y Muse

Qwen19: seis candidatos medidos con5 frías+held-out,17 contratos reales PASS.
u256/12/8 elige prefill y menor VRAM; no significa menor RAM física. Entrada2654
y salida33 constantes. Prefill702,27→1429,21t/s, HTTP4267,90→2344,44ms. Todos
informan42 GPU layers, pero u256 cambia patrones y mueve176,93MiB de pesos a
CPU. Buffers GPU totales bajan15,68MiB y host sube185,23MiB. No es un A/B
exclusivo de microbatch; host mapeado no equivale a RAM residente ni pico.
[Evidencia](architecture/evidence/joint-qwen4-1222.json).

Progresión Qwen32/64/96/128K PASS:32/64 al50% (u64/8/8),96/128 al50/75/90/95
(u256/12/8). Diez sondas exactas, stop/cache0, entrada máxima124518. Validación
nueva a cada ventana; no se transfieren scores de8K ni se promueve Registry con
una sonda. [Resultados](architecture/evidence/qwen-context119-1222.json).

Muse98304:95% reanudado PASS,93388 tokens,31 capas. Wallpaper propio terminó;
no se actuó sobre otro. Actual131072: sesión23607, b512/u256, hilos8/8, F16,
low y presupuesto512; Auto29 capas.50% PASS,75% activo. No otros bancos vivos.
Schema2 guarda hashes del banco/transporte y distingue timeout del cliente de
calidad;14 unitarias PASS. Los bancos Qwen schema1 se conservan sin relabelar.

Visual r3 tras reinicio sigue BLOCKED con owner instalado frente a proceso real
del payload. Copia idéntica con apphost renombrado r4 terminó sin ventana:
INVALID_FIXTURE, no fallo producto. Cero capturas/inputs, sesiones cerradas y
manifiesto original595 archivos PASS. No se cambió instalación ni helper.

Tras Muse131 siguen sus bancos funcionales sobre19 y clientes reales; las pruebas
funcionales18 no se convierten en certificación19. La iteración conserva PARTIAL.
