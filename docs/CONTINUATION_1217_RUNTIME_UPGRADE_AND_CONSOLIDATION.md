# Runtime117 y consolidación · 16–17 diciembre2026

Estado **PARTIAL**. Server1.0.17 y Desktop1.0.12 de pruebas. Continúa íntegro el
plan original de18 fases, el [informe116](CONTINUATION_1216_HYBRID_CONFIGURATION_AND_INFERENCE.md)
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
