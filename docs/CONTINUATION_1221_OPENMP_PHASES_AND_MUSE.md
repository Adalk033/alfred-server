# Continuación del 21 de diciembre · PARTIAL

Continúa [el acceso y recuperación anteriores](CONTINUATION_1220_ACCESS_MUSE_AND_QWEN_RECOVERY.md).
No cierra la iteración ni las18 fases. Las identidades de compilación se separan
del HEAD documental. Sin push, instalación automática, pesos nuevos o cambios
globales de CUDA/controlador. Preferencias habituales intactas después del Auto
de Muse previamente autorizado. MTP, DFlash2/especulación y estabilidad8/24h
siguen DEFERRED_BY_USER.

## OpenMP: aislamiento causal y candidato final

Fuente congelada `f54f014…`, pin oficial llama.cpp
`7b923e60af99239b876f33c192b736623ab573cf`, mismo compilador MSVC/CUDA y
arquitectura120a. Dos builds separados difieren únicamente en GGML_OPENMP ON/OFF;
ambos CTest16/16. La prueba comprueba el estado efectivo del motor, no solo CMake.
Todas las variantes usan copias byte a byte de las mismas DLLs redistribuibles;
se comprueba su carga desde el directorio de control. Los originales16/17 siguen
preservados. Orden ON/OFF/OFF/ON/16/18, una muestra de calentamiento y cinco
solicitudes con credenciales frías por bloque.

Constantes: Qwen4 IQ2_XXS y sus dos shards, contexto4096,12 capas GPU, batch512,
microbatch64,8 hilos efectivos de generación/lote, KV F16, op_offload true,
seed1234, temperatura0, presupuesto512, sin especulación. Los buffers de pesos
y KV, todos los campos efectivos y los denominadores483/36 coinciden.

| Variante | Muestras frías | Prefill mediano (tokens/s) | Decode mediano (tokens/s) |
|---|---:|---:|---:|
| Misma fuente/pin, OpenMP ON | 10 | 134,59 | 17,49 |
| Misma fuente/pin, OpenMP OFF | 10 | 111,79 | 12,34 |
| Server1.0.16 preservado | 5 | 130,17 | 17,60 |
| Candidato Server1.0.18 | 5 | 131,52 | 17,62 |

ON frente a OFF mejora decode41,72%. La pérdida al desactivarlo explica la
regresión en este control. ON frente a16 es−0,63%; candidato18 frente a16,
+0,14%, dentro de los rangos observados: **no se demuestra una pérdida adicional
en este fixture**, ni una mejora significativa frente a16. No generalizar a
otros contextos/modelos. Los48 resultados pasan protocolo/calidad, incluyendo
12 held-out cortos, con y sin JSON Schema de strings libres. Los negativos
históricos de otros fixtures permanecen vigentes. No hubo promoción Registry.

Puertas previas: CPU1,88–7,40%, GPU1–2%, temperatura46,36–48,97°C. Telemetría
continua conserva frecuencias, potencia y carga; no se fijaron relojes ni se
modificaron permisos. Es telemetría global de dispositivo, no de decode exclusivo.
Las frecuencias y temperaturas registradas son GPU; no hay medición validada
de frecuencia o temperatura CPU. Frío significa credencial nueva y prefijo
sin caché, con el modelo ya cargado; no se vacía la caché de archivos del sistema.
Evidencia versionada: [control OpenMP](architecture/evidence/openmp-ab-1221.json).
Detalle local: `out/openmp-ab-final1221.json` y su directorio de telemetría.

IMPLEMENTED: pista correcta para FindOpenMP CUDA/MSVC, manteniendo la detección
real y la guardia que rechaza ON solicitado pero deshabilitado. Configuración
limpia sin flags manuales detecta `-Xcompiler=-openmp`. Se detectó además una
dependencia ausente del paquete: VCOMP140.DLL, separada del CRT. Ahora se copia
el redistribuible OpenMP x64 de la misma versión que el CRT, con rechazo si falta;
contrato sintético y copia real PASS. No se usa System32 como solución de paquete.

## Nsight por fases

Tres rangos fijos NVTX, sin contenido privado. Dos capturas reales separan carga,
prefill y decode; la segunda usa nodos para no omitir kernels internos de grafos.
Cinco pruebas del analizador PASS. Flash Attention observada solo en esa traza
Qwen/configuración/binario; el estado público unknown se conserva.
Ver [metodología, medidas y límites](architecture/INFERENCE_PHASE_TRACING.md).
No se presentan porcentajes de una traza global como decode. Sampling/stacks CPU
no están certificados; no se solicitaron permisos globales ni contadores GPU.

Reanálisis22: schema2 del analizador añade uniones de intervalos y SHA del
SQLite/código; nueve contratos PASS. Decode tiene304,390ms de cobertura host
en APIs CUDA,140,711ms de ella en sincronización y2004,518ms fuera de APIs.
Ese resto no es CPU ocupada/exclusiva. Unión GPU de kernels/copias95,634ms,
sin sumar grafos ni convertirla en porcentaje global. Ver
[evidencia nueva](architecture/evidence/inference-phases-1222.json).

## Muse, Desktop y clientes

Mismo GGUF e47bd96a…; sin descarga ni modificación. SSE low con ambos alias,
medium/high/xhigh convencionales, historial multivuelta y herramienta sintética
PASS. JSON Schema y held-out con ocupación50% pasan a4096/8192/16384/32768 en el
instalado17. Sus tiempos bajo compilación no son benchmarks del candidato18.
Ver [alcance Muse](architecture/MUSE_GLIMMER_1_5_SUPPORT.md).

Payload CUDA18: Muse4096 low/JSON Schema, inferencia y reinicio PASS, PATH
payload/Windows e inspección de OpenMP/cuBLAS locales. Hermes AIAgent real sobre
ese payload: dos vueltas low, historial con alias iguales, respuestas READY PASS;
un probe inicial404 precede el fallback a Chat Completions200. No certifica CLI
completo, gateway ni herramientas reales. OpenCode1.19.6 V1: low/medium/high PASS;
la cobertura solicitada falla por xhigh deshabilitado en ese SDK. No ocultar esa
limitación ni anunciar xhigh efectivo en V1.

Desktop13 permite configurar recursos de cada modelo sin cambiar el chat, liga
el borrador a modelo/conexión y descarta respuestas obsoletas. Los guards de
guardado evitan fallback al chat si el editor explícito no tiene borrador.
WinUI Release y contrato C#7/7 contra payload CPU18 PASS. QA visual sigue BLOCKED
por error de propiedad de ventana del helper; cero capturas/inputs. Véase
[preview y comprobaciones](architecture/DRAFT_PREVIEW.md).

Repetición22 sobre el mismo payload18: low SSE y medium/high/xhigh
convencionales pasan historial multivuelta, ambos alias, rechazo de conflictos,
llamada sintética y dos continuaciones. Cada esfuerzo se observa como
`template_render_verified`; no demuestra un ranking de calidad ni presupuestos
independientes. [Evidencia funcional](architecture/evidence/muse-functional-final18-1222.json).
Las ventanas inferiores4096/16384 también pasan warmup, una muestra fría y
held-out JSON Schema, con entradas2048/8192 respectivamente. Son comprobaciones
funcionales, no cohortes de cinco muestras ni promoción:
[ventanas inferiores](architecture/evidence/muse-lower-windows-1222.json).

El barrido Muse de microbatch tuvo dos candidatos con calidad aprobada pero se
detuvo por carga externa antes del tercero. Contadores Windows identificaron
webwallpaper64 y DWM, sin Alfred activo. Se conservó el ERROR y se inició otra
cohorte quieta; pausa temporal de reproducción, sin editar perfiles, y restauración
en finally. La interrupción entre turnos encontró un PID Wallpaper distinto: se
marcó terminada la sesión antigua, sin enviarle una restauración a otro proceso.
No seleccionar un ganador ni trasladar tiempos entre cohortes. Continúan tuning,
ventanas65536/98304/131072 y ocupación elevada cuando quepan.

La cohorte quieta posterior completó5 candidatos, cada uno con5 muestras frías
y held-out PASS. A41 capas, microbatch64 mide253,00prefill/8,37decode y25,30s;
microbatch128 conserva41 capas, mide439,79/8,39 y18,36s. A256, Auto carga39
capas y pierde decode aunque aumenta prefill. La base final carga40 capas:
hay deriva de disponibilidad/colocación, por lo que no se mezclan ambas bases
ni se promueve una recomendación estable. Se usa u128 como entrada experimental
de la siguiente fase, no como óptimo general. Evidencia:
`out/muse-microbatch-final18-quiet1221/summary.json`.

Los barridos de hilos, KV y colocación Manual terminaron con cinco muestras
frías y held-out por candidato. Evidencia compacta y límites:
[recursos Muse](architecture/evidence/muse-resource-1221.json). A8192, u128 y
F16, doce hilos de decode y ocho de batch midieron7,78t/s frente6,93 con ocho;
la base repetida midió7,02. Todos conservaron40 capas y la calidad del fixture.
Es una selección experimental por latencia de esa tarea, sin modificar perfiles.

El barrido KV mantuvo controles, pero Auto movió más pesos a GPU: F16 usó
416MiB de buffers de contexto GPU, Q8/Q8 unos225MiB y Q4/Q4 unos121MiB.
Estos son buffers KV, no ahorro total de VRAM; no demuestran equivalencia de
calidad general ni habilitan Low Memory por defecto. Colocación Manual32/36/40
capas también pasó el fixture y conserva el intercambio de tensores RAM/VRAM.

La suite `out/muse-consolidation-suite1221-r2.json` se interrumpió después de
aprobar32768 y65536 completos y cinco muestras frías de98304. El held-out de
98304 quedó RUNNING: no se considera aprobado en ese banco. La reanudación es
del22 de diciembre y conserva los nombres de evidencia de la serie original.
El proceso Wallpaper original
terminó; la sesión antigua registra ORIGINAL_PROCESS_ENDED. La reanudación
`out/muse-capacity-resume1221.json` completó la progresión y registró
RESTORED_PLAYBACK/restore_required=false para su propio PID.
No ejecutar otros bancos o compilaciones a la vez. La comparación usa16384 tokens
de entrada fijos,5 muestras frías y held-out, más un held-out al50% de las
ventanas mayores. Una asignación131072 no se declara certificación de131072
tokens usados ni se salta un fallo de calidad para continuar.

La reanudación terminó con JSON exacto, corrección independiente y `stop`
también en una entrada real de65536 tokens con ventana131072 asignada.
Evidencia reconciliada: [capacidad Muse](architecture/evidence/muse-capacity-1222.json).

| Ventana asignada | Entrada fija | Capas GPU en muestras | Prefill mediano (t/s) | Decode mediano (t/s) | Entrada held-out adicional |
|---|---:|---:|---:|---:|---:|
| 32768 | 16384 | 35 | 317,43 | 5,37 | 16384 |
| 65536 | 16384 | 31 | 271,86 | 4,48 | 32768 |
| 98304 | 16384 | 27 | 234,03 | 3,68 | 49152 |
| 131072 | 16384 | 25 | 221,90 | 3,47 | 65536 |

Cinco muestras frías y held-out fijo por ventana;31 solicitudes completadas
contando calentamientos y held-out de ocupación, más una solicitud interrumpida
conservada. Las salidas medidas son73 tokens salvo81 en131072: tasas derivadas
de sus contadores nativos, sin igualar latencias brutas. Auto cambia la colocación
al crecer KV, por lo que la diferencia no se atribuye exclusivamente al contexto.
Calidad limitada al fixture distribuido; no certifica131072 tokens de entrada.

`tests/capacity_evidence_summary.py` reúne bancos inmutables y sondas reanudadas:
rechaza cambios de ejecutable/runtime/pesos/plantilla/controles, cohortes frías
parciales, entradas distintas y caché reutilizada. Conserva cualquier fallo y
no mezcla los tiempos de la sonda nueva con los originales. Señala por separado
si el held-out conserva la configuración efectiva de las cinco muestras frías.
En98304, las muestras originales usan27 capas y las sondas reanudadas28: calidad
del contexto con Auto, sin validación promocionable de la configuración original.
Siete contratos
negativos y de reanudación PASS. Esto no promueve registros de calibración.

## Inkling: hallazgo de microbatch convertido en comparación real

Mismo payload025d10e5…, GGUF existente IQ1_S17a7ff34…, contexto8192,
entrada4096, F16, hilos8/8, seed1234, temperatura0 y presupuesto512.
Manual usa `n_gpu_layers=99` como entrada de colocación, no como número de
capas residentes. Los bytes de pesos GPU/host y KV son iguales en todos los
candidatos; solo crece el buffer de cómputo con microbatch.35 solicitudes PASS,
incluyendo cinco frías y held-out por candidato; base repetida estable.

| Candidato | Prefill mediano (t/s) | Decode mediano (t/s) | HTTP mediano (ms) | Tokens de salida |
|---|---:|---:|---:|---:|
| b512/u64 | 865,96 | 98,25 | 6370,36 | 158 |
| b512/u128 | 1033,95 | 98,46 | 5539,76 | 154 |
| b512/u256 | 1434,64 | 97,65 | 4523,24 | 158 |
| b1024/u256 | 1461,45 | 97,79 | 4510,60 | 158 |
| Base repetida | 868,70 | 98,40 | 6334,93 | 158 |

u256 frenteu64: prefill+65,67%, HTTP−29,00%, salida158 en ambos; decode
permanece alrededor98t/s. Cómputo GPU crece de103266816 a413067264 bytes.
u128 cambia longitud de salida, por lo que su latencia no se atribuye solo a
velocidad. Evidencia y límites: [Inkling](architecture/evidence/inkling-microbatch-1222.json).
No se modifica el perfil habitual ni se copia código Studio/AGPL; tampoco se
fijan frecuencias del controlador ni se promueve Registry.

## Entrega y criterios pendientes

Fuente nativa candidata limpia414882fb…: CPU/CUDA CTest17/17, instaladores por
installer.ps1, sin ejecutarlos. Binarios CPU2bee51eb… y CUDA025d10e5…;
Desktop candidato771d272…. Paquetes iniciales sin OpenMP se descartan como entrega;
se conservaron y regeneraron. Payload CPU: JSON e inferencia/reinicio PASS;
Registry16→18→16 preserva clave/base/preferencias/registros y recupera trabajo
interrumpido PASS. Ver artefactos locales `out/final18-*-r2*`,
`out/final18-registry-rollback-cpu.json`. Últimos tres paquetes verificados PASS:
46 archivos CUDA,41 CPU y595 Desktop; Desktop vuelve a pasar después de abrirlo
en la sesión temporal. [Identidades de entrega](architecture/evidence/release118-delivery.json).

IMPLEMENTED/VALIDATED_CONFIGURE_ONLY: el helper llamado por `installer.ps1`
fija OpenMP ON, trazas OFF y tests ON cuando se solicitan; renueva las sondas
OpenMP para evitar heredar flags obsoletos. Contrato con compilador real CPU y
CUDA parte de caché sintética OFF/traceON/testsOFF/flags inválidos: ambos PASS,
CUDA detecta `-Xcompiler=-openmp`. [Evidencia](architecture/evidence/installer-cache-1222.json).
Commit local1ab9cf8. Ese endurecimiento posterior es de la receta de compilación; los binarios
verificados siguen compilados desde414882fb, con código nativo idéntico al árbol
actual y OpenMP efectivo ya verificado. No se atribuyen mediciones a otro hash.

QA visual22 con skill26.1215.71434, dos modelos y perfil temporal: BLOCKED por
propiedad de ventana, dos intentos, cero capturas/inputs. Sesión cerrada; el
cierre de Desktop deja vivo al Server hasta su cierre explícito PASS. Ver
[evidencia del bloqueo](architecture/evidence/desktop-visual-1222.json).
Todos los wrappers de benchmarks nuevos registran restauración de Wallpaper
Engine y restore_required=false al terminar. No quedan bancos en ejecución.

La identidad de calibración incorpora controles allowlisted de OpenMP/grafos
CUDA con valores hash, capturados al arranque: contrato C++ PASS, sin variables
globales ni valores privados. No equivale a completar selección conjunta o Low
Memory. Continúan Registry/herramientas por tarea, checkpoints adaptativos
(default0/cap256MiB), Plan Cache, Model Manager, seguridad/TLS/segundo host,
interoperabilidad macOS y restantes criterios originales de18 fases.

LiteRT conserva la auditoría; contrato C compilable y ciclo de vida/cancelación
documentados, sin backend de producción. Inferencia BLOCKED por falta de modelo
`.litertlm` local. Unsloth939: auditoría conservada, sin copia AGPL ni checkout
habitual modificado; microbatch se convierte en experimento medido, sin asumir
soporte de keepalive u otras rutas exclusivas del fork.
