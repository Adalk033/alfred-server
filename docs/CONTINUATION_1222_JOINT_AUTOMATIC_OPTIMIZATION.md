# Continuación22dic · selección conjunta y CPU por fases · PARTIAL

Continuación de ejecución vigente: [27 diciembre, Registry y recuperación real](CONTINUATION_1227_EXECUTION_REGISTRY_VALIDATION.md).
Identidades y medidas22/23 conservadas debajo; no certifican los binarios20 nuevos.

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

## Cierre de la sonda Muse131072 ·23 diciembre05:51 UTC

Las cuatro ocupaciones50/75/90/95% PASS: entradas nativas65536/98304/117964/124518,
JSON exacto, stop y prefijo cacheado0. Mismo binario897ab549/source1879fc2,
GGUF e47bd96a, b512/u256, hilos8/8, F16 y29 GPU layers Auto. Presupuesto512,
esfuerzo low nativo, timeout1200. El toggle thinking no está verificado
independientemente: el control enviado es reasoning_effort=low.

Son cuatro held-out dirigidos, sin cinco repeticiones ni promoción Registry.
Prefill345,34→286,75t/s y decode2,09→1,30t/s entre las entradas extremas;
la longitud cambia y esos valores no constituyen A/B de una optimización.
FA efectiva permanece unknown. Wrapper cerrado exit0, restore_required=false,
sin Wallpaper al inicio. [Evidencia curada](architecture/evidence/muse-context131119-1222.json).

Banco funcional19 low: primer intento conservado FAIL por combinar Schema con
SSE, combinación que el contrato rechaza400. Se corrigió el banco para usar
Schema convencional, manteniendo el ciclo historial/tools en SSE. Reintento PASS:
43→53, aliases equivalentes/conflicto rechazado, herramienta sintética sin ejecutar,
historial14:00, Schema entero43 y liberación VRAM observada. No se modificó el
contrato del servidor para admitir una combinación no soportada. Medium/high/xhigh
en ejecución en serie en ese momento; resultados posteriores debajo.

## Consolidación23 diciembre13:30 · funcional y clientes reales

Muse8192/19 pasa low SSE y medium/high/xhigh convencionales:24 generaciones
con las comprobaciones descritas, esfuerzo nativo efectivo verificado por plantilla,
razonamiento real en memoria e historial mediante ambos alias. Schema se prueba
sin streaming en los cuatro ciclos. Banco endurecido contra falsos PASS por
excepciones sin mensaje o finish=length. Identidades y casos completos en
[muse-functional119-1223.json](architecture/evidence/muse-functional119-1223.json).
No son mediciones frías de rendimiento ni calidad general de razonamiento.

OpenCode instalado1.19.6 V1: high/low/medium reales PASS, una petición200 SSE
por variante y evento visible exacto READY. Overlay del generador de producción,
perfiles XDG temporales; se descartan variables OPENCODE heredadas. El cliente
envió max_tokens8192; no atribuirle el presupuesto512 del helper de arranque.
xhigh permanece deshabilitado enV1; macOS/V2/herramientas siguen pendientes.

Hermes source3158e077 limpio: componente AIAgent dos turnos PASS con completed=true,
failed/partial/interrupted=false, READY exacto y aliases iguales. Prueba completa
nueva de CLI/gateway también PASS:32768, low enviado, dos resultados CLI exit0,
misma sesión reanudada, historial con ambos alias iguales y cero herramientas.
CLI omite max_tokens: usa default Server; no es benchmark de presupuesto512.
Dos sondeos auxiliares /api/show devolvieron404; las dos inferencias devolvieron200.

Gateway temporal en primer plano/sessions-only, perfil privado y puertos loopback
acotados. Lanzador conserva su ruta real para el re-exec nativo; no se cambia
Hermes instalado ni se copia código AGPL. windows_elevated=false, cierre del
árbol Popen propio exit0 y comprobación posterior de cero procesos del banco.
Esto valida texto multivuelta en el CLI/gateway Windows instalado, no todos los
workflows, herramientas ni configuraciones. [Clientes y límites](architecture/evidence/client-integration119-1223.json).

Se conservan negativos: import local sha256 del primer banco componente;
intentos CLI con argv0 ficticio (incluidos authorization y FileNotFoundError,
sin inferencia Alfred); y r5 con RuntimeError previo a identidad/inferencia cuya
causa no quedó establecida. No convertirlos en regresiones del modelo ni borrar
el fallo r5 porque r6 pasó. r6 conserva hashes propios y metadatos de controles.

QA visual r5 con skill26.1218.51550 sigue BLOCKED: selección Sky window2 nueva,
captura falla y refresh/retry único repite owner mismatch con rutas idénticas.
0 capturas/inputs; contrato cerrar Desktop sin apagar Server PASS y después
ambos procesos temporales cerrados,
payload original595 archivos PASS después. No se instala ni elude el guard.
La [guía actualizada](C:/Users/adal_/.codex/plugins/cache/openai-bundled/computer-use/26.1218.51550/skills/computer-use/SKILL.md)
remite a recuperación: “Refresh the app/window selection and retry once; report
the exact error if recovery fails.” [Estado visual](architecture/evidence/visual-desktop114-1222.json).

No hubo cambios nativos funcionales nuevos después de1879fc2 ni Desktop después
deaba7823. Se conservan los instaladores19/14, sus hashes y CTest CPU/CUDA17/17;
esta ampliación de bancos no justifica inventar otra versión o trasladar resultados
a un ejecutable distinto. Flujo del usuario permanece exclusivamente installer.ps1.

Estado global PARTIAL. Selección conjunta acotada implementada/medida; todavía
pendientes búsqueda de todas las dimensiones soportadas, Low Memory físico,
checkpoints adaptativos/amortización, FA observable pública, Model Manager y
seguridad/segundo host. LiteRT real BLOCKED sin pesos compatibles locales; API
compile-only preservada. MTP/DFlash2/especulación y estabilidad8/24h DEFERRED_BY_USER.

## Presión física Qwen ·23 diciembre · IMPLEMENTED/VALIDATED acotado

Banco0716d47, mismo runtime funcional1879fc2/binario897ab549 y ambos shards
verificados antes de reservar. Base/presión/recuperación usan un proceso nativo
nuevo por cohorte, contexto8192, F16, b512/u256, hilos8/8, input4096, seed1234,
temperatura0 y presupuesto512. Qwen envía enable_thinking=true; low es solicitado,
no un esfuerzo nativo verificado. Objetivo low_memory guardado solo en registros
temporales, pero sin automatic_parameters/calibraciones compatibles: prueba
planificación Auto, no efectividad de ranking Registry ni política Low Memory nueva.

Reserva CUDA propia536870912 bytes, tocada y sincronizada, con delta driver
exacto536870912. No se cambia la reserva de Alfred ni el controlador. Veintiuna
respuestas PASS: warmup+5 frías+held-out por estado; stop/cache0/JSON exactos.
Los cinco outputs medidos son76 tokens en cada estado; held-out108. Al terminar
el driver vuelve a11571036160 bytes libres, igual que antes de la reserva, y
reservation_released_finally=true. Ninguna pausa Wallpaper propia.

| Estado | Pesos device lógicos MiB | Pesos host lógicos MiB | Pico working set OS MiB |
|---|---:|---:|---:|
| Base |8477,61|13360,58|11460,19|
| Presión512MiB |8092,67|13745,52|11433,28|
| Recuperación |8477,61|13360,58|11459,52|

Todos reportan42 GPU layers; los patrones cambian y384,9375MiB de pesos pasan
a CPU bajo presión, recuperándose el layout original después. No deducir RAM
residente de bytes host. Solo hay un pico OS por proceso/cohorte, incluyendo
carga y las siete solicitudes; cinco inferencias frías no son cinco picos de
procesos independientes. No se demuestra una reducción reproducible de RAM.
Residencia WDDM continua y pico físico GPU por proceso siguen sin observar.

Prefill mediano1137,77/1065,24/1181,13t/s; decode70,13/66,84/71,79t/s;
HTTP4714,44/5004,48/4559,82ms. Observaciones de estas cohortes, no mejora causal.
NVML1190 muestras globales41,77–60,52°C, SM322–2730MHz, memoria14001MHz.
No clocks fijados ni porcentajes exclusivos de decode. Buffers KV/cómputo y
recursos fijos se conservan. FA efectiva unknown; sin promoción Registry.

Primer banco rechazado400 antes de inferir, por expected_revision donde
preferencias exige if_revision; no se reservó presión. Reconciliador conserva
ese negativo como NOT_EVALUATED, sin llamarlo fallo del modelo. Seis contratos
del reconciliador y quince del transporte/aceptación PASS, incluido preview
sin escritura. [Evidencia reproducible](architecture/evidence/physical-vram-qwen119-1223.json).

Low Memory global sigue PARTIAL. La variación de colocación con mismos42 layers
motiva revisar la identidad de ejecución del Registry: comparar buffers/patrones
y no solo escalares effective durante promoción y uso. No se presupone el
resultado de esa revisión ni se transfieren estas mediciones a otro binario.

## Registry: observación19 y candidato20 aún sin validar

La observación [f24109b](architecture/evidence/registry-execution-gap119-1223.json)
conserva la brecha real: candidato con5 frías+held-out válido, escalares iguales,
pero buffers/patrones distintos en recarga base, presión y recuperación mientras
selection_source sigue measured_calibration. Ya difiere la base: no se establece
la presión como causa única. El raw r2 sigue FAIL porque el banco exigía igualdad
base/recuperación al cerrar; tres observaciones completas y calidad PASS prueban
la brecha de procedencia. Primer intento KeyError del contenedor de configuración
preservado por separado. No hay inferencia fallida atribuida al modelo.

Código candidato1.0.20 añade contrato estático v1 y measurement_schema7: efectivos,
buffers con nombres/dominios, patrones ordenados, split y presupuesto checkpoints.
Fingerprint igual en5 medidas y held-out; registros antiguos preservados sin
convertirlos en nuevas mediciones. Planner revalida/reproduce el candidato exacto
con no_alloc y reservas vigentes. Si no sirve, restaura solo dimensiones opt-in,
una vez, antes de asignar pesos. Respaldo privado no pisa la caché del registro
seleccionado. Getters/buffers reales se comprueban de nuevo; mismatch posterior
retira recomendación medida y conserva valores efectivos, sin segunda carga.

Execution API1 es adicional a Selection API1/Calibration API3. OpenAPI y contrato
conjunto actualizados. Unidad C++ pura calibration_policy compilada con MSVC y
PASS; esto no equivale a CTest ni validación del motor. CPU/CUDA, reproducción
corregida, calidad, payloads e instaladores20 siguen PENDING. No instalar.
Las medidas19 anteriores solo certifican sus binarios1879fc2/897ab549.
