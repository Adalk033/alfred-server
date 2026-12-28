## 27 diciembre · Consolidación actual Native20 · PARTIAL

Fuente compilada fc3b276:CPU/CUDA17/17, paquetes/payloads/JSON/reinicio PASS.
Registryejecución bajo512MiB/1GiB PASS, documento persistente conservado,
5frías+held por candidata. HerramientasRegistry Auto/opt-in ypostrestart PASS.
Muse24generaciones/4esfuerzos8192 y5 ciclosJSON/carga/descarga32768 PASS sinadmin.
OpenCodeV1:temperaturadiscovery corregida,13unit+A/Bwire+3variantesreal PASS.
HermesfullCLI/gateway2turnos32768 PASS,39sarranque, fuente3158e077limpia.
DesktopHTTP9 yrollbackCPU19→20→19→20 PASS. Negativos iniciales preservados;
503carga/timeoutHermes ylegacyvisiblemismatch no tienen causa aislada.
LiteRT11contratossimuladosaislados PASS, no .litertlm local/inferencia real.
QAvisualBLOCKED; nativeHTTPSno configurado enestosbuilds. NO INSTALAR/PUSH.
Sinprocesosfixtures vivos niWallpaperpausado.18fasesPARTIAL ytabla completa,
identidades/mediciones/pendientes en [continuidad27](docs/CONTINUATION_1227_EXECUTION_REGISTRY_VALIDATION.md).

## Histórico · 27 diciembre · Registry20 y fallback real · PARTIAL

6b5d6e4 CPU/CUDA17/17 y manifiestos PASS;4 registros5frías+held-out,6 respuestas
dirigidas Qwen PASS.512MiB/1GiB: ejecución exacta base/recuperación, fallback bajo
presión;1GiB prueba256→64→256 real a8192/F16/b512/8/8. Muse low SSE PASS6b5.
Job.schema6/record.schema7 corregido en fc3b276, builds nuevos en curso: no transferir
medidas. [Continuidad27](docs/CONTINUATION_1227_EXECUTION_REGISTRY_VALIDATION.md).
QA visual BLOCKED también cua_repl; fixture cerrado,0capturas/inputs.18fases
PARTIAL con criterios/negativos conservados. Sin pausas Wallpaper propias.

## Histórico · 23 diciembre · Muse131072 y Qwen19 · PARTIAL

Presión física Qwen: banco0716d47 valida base/512MiB propios/recuperación,
21 respuestas exactas, contexto8192/F16 fijo. Auto mueve384,9375MiB de pesos
a host y restaura layout al liberar; todos42 layers. Picos OS separados de
bytes lógicos, un proceso por estado, sin afirmación de ahorro RAM reproducible.
Reserva liberada y driver vuelve a memoria inicial. Goal temporal sin ranking
Registry activo; Low Memory continúa PARTIAL. [Evidencia](docs/architecture/evidence/physical-vram-qwen119-1223.json).
Reconciliación6 y aceptación/transporte15 contratos PASS. Revisión siguiente:
Registry debe distinguir inputs iguales de ejecución efectiva con otro layout.

Muse19 funcional8192: low SSE y medium/high/xhigh convencional PASS,24 generaciones
con respuestas exactas, herramientas sintéticas sin ejecutar, historial/aliases,
JSON Schema y stop. [Evidencia funcional](docs/architecture/evidence/muse-functional119-1223.json).
OpenCode1.19.6 V1 low/medium/high real PASS. Hermes AIAgent dos turnos completos
PASS y CLI/gateway real dos turnos/reanudación PASS, contexto32768, elevado=false,
sin herramientas y con aliases iguales. Gateway propio cerrado y cero hijos
del banco tras la prueba. [Clientes](docs/architecture/evidence/client-integration119-1223.json).
No certifica workflows arbitrarios, macOS, herramientas de clientes ni todas sus
variantes. Desktop14 QA visual sigue BLOCKED con Computer Use actualizado;
0 capturas/inputs, sesión cerrada y manifiesto595 archivos PASS después.

Muse131072 pasa50/75/90/95%, con entradas65536/98304/117964/124518, JSON exacto,
stop/cache0; cuatro held-out dirigidos, sin promoción Registry. Auto29 capas,
u256/8/8, F16. [Evidencia](docs/architecture/evidence/muse-context131119-1222.json).
Qwen19 completa sus diez sondas32/64/96/128K y17 contratos reales de selección
conjunta; preservar cambios de patrones y pesos CPU al comparar candidatos.
No certifica toda tarea/contexto ni completa las18 fases. Pruebas18 conservan
su identidad histórica y no se transfieren a19.

## 22 diciembre22:19 · Contabilidad CPU real y rollback de objetivo

Diagnóstico767df72: build CUDA limpio y17/17, captura Nsight sin elevación,
cuatro contadores CPU por fase observados y JSON exacto. Decode: pared2184,878ms,
CPU proceso16953,125ms sumada entre hilos, hilo lanzador2062,500ms. No sumar
esas magnitudes ni inferir funciones o porcentajes exclusivos. [Evidencia](docs/architecture/evidence/inference-cpu-accounting-1222.json).
Rollback con low_memory guardado18→19→18→19 PASS; fallback stale sin promoción,
JSON correcto, objetivo/calibración recuperados e interrupción de job resuelta.
Desktop14 manifiesto post-UI PASS. Muse98304 PASS a49152/73728/88473 tokens;
95% interrumpido se reanuda como cohorte independiente por cambio Auto27→31 capas.
La iteración y18 fases siguen PARTIAL. Binarios de entrega permanecen1879fc2.

## 22 diciembre2026 · Selección automática19/14 · PARTIAL

[Continuación vigente](docs/CONTINUATION_1222_JOINT_AUTOMATIC_OPTIMIZATION.md).
Siete objetivos, desempate equilibrado determinista, búsqueda acotada con preview
privado y preset Desktop Auto que conserva Manual. Fuente nativa1879fc2,
Desktopaba7823. CPU/CUDA17/17, nueve contratos C#, payloads/reinicio/rollback PASS;
instaladores verificados, sin instalar. [Entrega](docs/architecture/evidence/release119-delivery.json).
Inkling5/Muse4 registros nuevos con5 frías+held-out,15 contratos reales por modelo
PASS. Auto aplica selección y la conserva tras reinicio. Muse prefill mejora pero
decode empeora y cambia colocación: objetivo explícito, sin mejora universal.
[Evidencia](docs/architecture/evidence/joint-optimization-1222.json).
Ocupaciones altas en ejecución; QA visual BLOCKED por helper de propiedad con dos
APIs. No cierra las18 fases ni transfiere mediciones de18 a19. Continúan pendientes
multidimensionales, Low Memory físico, clientes completos y checkpoints.

## 22 diciembre 2026 · Capacidad Muse y análisis temporal · PARTIAL

Mismo candidato CUDA025d10e5…: ventanas32768/65536/98304/131072,
cinco muestras frías con entrada fija16384 y held-out por ventana. Entradas
held-out adicionales32768/49152/65536 PASS; mayor entrada real65536, no131072.
31 solicitudes completadas, interrupción original conservada. Auto cambia
capas y la reanudación98304 no coincide en colocación con la cohorte original:
no promoción Registry. [Evidencia](docs/architecture/evidence/muse-capacity-1222.json).
Reconciliador nuevo y siete contratos PASS. Nsight schema2 mide uniones de
intervalos sin doble conteo; nueve contratos PASS, commit6a7e0ea. No convierte
tiempo fuera de CUDA en CPU ocupada. Paquetes CPU/CUDA18 y Desktop13 r2:
verificación completa PASS. Continúan QA visual y criterios de las18 fases.

Muse cuatro esfuerzos nativos, low SSE y medium/high/xhigh convencionales,
historial y herramientas sintéticas PASS sobre025d10e5…; también4096/16384
con una muestra fría y held-out. Inkling IQ1_S:35 respuestas exactas, pesos/KV
sin cambios; u256 frenteu64 mejora prefill65,67% y reduce HTTP29%, decode~98t/s.
Se conserva el mayor buffer de cómputo y no se promueven preferencias.
Helper de instalador endurecido contra caché OpenMP/trace/tests obsoleta:
contrato real configure-only CPU/CUDA PASS. Binarios verificados siguen414882fb.
QA visual repetida con dos modelos: helper vuelve a fallar propiedad de ventana,
cero capturas/inputs; sesión cerrada y payload595 archivos verificado después.
[Entrega y límites](docs/architecture/evidence/release118-delivery.json).

## 21 diciembre 2026 · OpenMP causal / candidatos18 y13 · PARTIAL

Ver [continuación21](docs/CONTINUATION_1221_OPENMP_PHASES_AND_MUSE.md).
Qwen4 A/B misma fuente/pin/DLLs: ON17,49/OFF12,34t/s; candidato18 17,62
frente a16 17,60.30 muestras frías y12 held-out PASS, sin promoción ni
extrapolación. Corrección de detección CUDA OpenMP y redistribución VCOMP140.
CPU/CUDA17/17, payloads/reinicio y rollback16→18→16 PASS. Nsight separa
carga/prefill/decode, captura nodos y observa FA solo en esa configuración.
Muse funcional hasta32768; ajuste medido y ventanas mayores en curso.
Desktop13 edita por modelo sin cambiar chat, WinUI/contratos7 PASS;
QA visual BLOCKED. Las18 fases y sus pendientes/diferimientos se conservan.

## 20 diciembre 2026 · Auto Muse / Qwen4 final · PARTIAL

Prevalece [la continuación nueva](docs/CONTINUATION_1220_ACCESS_MUSE_AND_QWEN_RECOVERY.md).
Autorizado y aplicado solo Muse: Auto/GPU automático/contexto4096, demás valores
intactos, carga verificada. Qwen4 cinco muestras: final16 17,61; final17 preservado
11,64; instalado16,41t/s; pesos/KV/prompt/denominadores iguales. OpenMP difiere:
causalidad no aislada. Held-out falla JSON en ambos finales, sin promoción.
Nsight Systems obtuvo traza CUDA sin contadores privilegiados. Guardia CMake
contra OpenMP solicitado/deshabilitado y3 configuraciones verificadas. CTestCUDA
del build instalado16/16. Auditoría939 por diff/SHA; LiteRT0.21 sin modelo local
BLOCKED. Se conservan18 fases, pendientes y diferimientos originales.

## 20 diciembre 2026 · Muse texto CUDA8192 · PARTIAL

Muse existente hash verificado: primera carga/inferencia CUDA en Server instalado
por usuario, perfil aislado sin token administrativo, JSON exacto y stop con low
PASS. Descarga por API y cierre propios. Una muestra; no promoción ni benchmark
comparativo. Tools, otros niveles y ventanas, SSE/historial/cancelación y
multimodal pendientes. Ver [evidencia y límites](docs/architecture/MUSE_GLIMMER_1_5_SUPPORT.md).

## 20 diciembre 2026 · Corrección de acceso Windows · PARTIAL

IMPLEMENTED: ACL privada con SID concreto del usuario y SYSTEM, en lugar de
OWNER RIGHTS; evita depender del propietario administrativo de cada archivo.
VALIDATED: regresión aislada falla con la fuente original y pasa corregida;
token sin privilegios administrativos crea/publica/reabre archivos sintéticos.
Build CPU nuevo CTest16/16 y Qwen3.5 real 8192, JSON exacto/stop, carga y descarga
sin token administrativo habilitado PASS; no certifica CUDA ni Muse.
Recuperación explícita con backup de ACL probada solo sobre fixtures. Perfil
habitual, instalación y pesos sin modificar. Ver
[diagnóstico y recuperación](docs/architecture/WINDOWS_DATA_ACCESS.md).
No transfiere validación a Muse ni a las demás líneas del plan de 18 fases.

## 20 diciembre 2026 · Continuación PARTIAL

Ver [actualización consolidada](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). No descargar modelos: instrucción del usuario; Glimmer IQ2_XXS ya descargado, ~10 GB declarados. Nuevas auditorías y pruebas incompletas; no transferir evidencia histórica al binario final.

# Alfred · ejecución del plan maestro y ampliación de Qwen 4

## 17 de diciembre de 2026 · Runtime117 / Desktop12 · PARTIAL

Prevalece la [continuación del runtime](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md)
para este bloque. Pin oficial llama.cpp v1.2.0 `7b923e60af99239b876f33c192b736623ab573cf`;
baseline1579b0254 y binarios/instaladores16/11 preservados con hashes. Auditoría
Unsloth del tag oficial0.1.935-beta en clon separado, sin copia AGPL ni cambios
al repositorio habitual. Fuente funcional Server51c43e9, Desktopaae9cb6.

Preview privado de borrador: CAS, validación compartida, selección Registry contra
el candidato, no_alloc y ninguna escritura de preferencias/catálogo/planes. No
descarga modelos activos. Desktop12 distingue guardado y borrador y descarta
respuestas obsoletas. CPU/CUDA finales CTest15/15, preview19 casos, servicios C#5 grupos,
seguridad18 y TLS36. Registry116→117→116 preserva datos/clave y recupera trabajos
interrumpidos. Los bancos preliminares mantienen su identidad propia.

QA visual vuelve a BLOCKED con helper42035, cero capturas/inputs. No se declara
completa la búsqueda de perfiles, LowMemory o checkpoints adaptativos; default0/
cap256MiB intactos. Las18 fases conservan criterios y pendientes, con aceptación
independiente de preview API/servicios y baseline reconocida. MTP/DFlash2/especulación
y8/24h DEFERRED_BY_USER. Sin push, instalación ni cambios en datos habituales.
Capacidades persistidas ligadas al runtime/digest, historial privado y fallback de
plantilla fresca verificados. OpenCode CLI y Hermes AIAgent reales pasan en51c.
**Qwen4 híbrido: regresión de decode~27% en control equivalente**; no recomendar
como mejora universal. Benchmark2f separado del final51c. Ver informe y entrega.
Instaladores17 CPU/CUDA y12 Desktop verificados (41/46/595 archivos); ocho
smokes payload de inferencia+reinicio pasan. Hashes y alcance en
[release117-delivery.json](docs/architecture/evidence/release117-delivery.json).
Estabilidad corta300s PASS; profiling BLOCKED por ERR_NVGPUCTRPERM.


## 16 de diciembre de 2026 · Server 1.0.16 / Desktop 1.0.11 · Entrega de prueba · PARTIAL

Prevalece el [informe híbrido](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md),
que conserva las 18 fases PARTIAL y los pendientes históricos. API de configuración 2:
quince recursos, Default/Automatic/Manual según soporte real, edición parcial, null
individual, CAS y preservación de overrides al cambiar perfil. Desktop añade editor
granular y candidatos privados de calibración. El preview corresponde a lo guardado;
preview del borrador y QA visual siguen pendientes/bloqueados.

Binarios previos del bloque, fuente `228456e`, pasan CTest 15/15 por backend, 26 casos
híbridos por backend, aislamiento, Auto/rollback, seguridad 18/18 y TLS 36/36 por
backend, stream con cambio de configuración en curso y estabilidad corta 31/31.
La fixture semántica de herramientas pasa cinco medidas y held-out CPU/CUDA sin
ejecutar herramientas. La sonda de código rechazada se conserva; no se rebaja calidad.
Estos resultados no certifican una identidad nativa posterior automáticamente.

La identidad final `ae546ce`, `out/interop116-final-{cpu,cuda}`, pasa CTest15/15
en ambos backends y los13 grupos finales de QA, incluidos HTTP/SSE, herramientas
semánticas, seguridad, streams activos, checkpoints y los clientes externos en sus
alcances acotados. Desktop compilado410eb51, sin cambios de código posteriores.

Inkling uniforme 96K/95%, Qwen4 96K/128K al 90/95% y Qwen3.5 64K/90%,
96K/95%,128K/95% pasaron sondas exploratorias warmup/una medida/held-out.
GPT-OSS64K libre/schema y96K schema también pasan. La pareja op_offload on/off
pasa calidad, pero sus pesos GPU no coinciden: no demuestra una mejora causal.
Son39 respuestas completadas en identidades separadas, sin promoción Registry ni
ganador universal.
Checkpoints adaptativos tienen diseño, sin activación y con default0/cap256 MiB.

La [ampliación de interoperabilidad](docs/architecture/CLIENT_INTEROPERABILITY.md)
documenta OpenCode instalado 1.19.6/V1 frente al plugin V2 y el alias de historial
de Hermes 1.0.4. CLI OpenCode y componente AIAgent Hermes pasan transporte sintético
e inferencia GPT-OSS low en servidores temporales; Hermes reproduce dos turnos con
carriers iguales y salida exacta. No certifica CLI/gateway Hermes, herramientas,
compaction/cancelación ni todas las familias. No cambia la configuración usual.
Instaladores16/11 generados sin instalar,43/595 archivos verificados y payload
Server con inferencia/reinicio reales y PATH limitado. Ver [manifiestos y hashes](docs/architecture/evidence/release116-delivery.json).
Los instaladores15/10 se conservan. QA visual continúa BLOCKED tras helper42035.

8/24h, MTP/DFlash2/especulación: `DEFERRED_BY_USER`. No bloquean instaladores de
prueba ni validan estabilidad prolongada. Un solo agente, sin push ni instalación;
CLI y Unsloth sin cambios, pin nativo intacto. Los apartados anteriores se mantienen.

## 15 de diciembre de 2026 · Server 1.0.15 / Desktop 1.0.10 · Consolidación · PARTIAL

Prevalece el [informe de consolidación](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Fuente compilada Server `25a3ccc388534a6ad2a539006fb1a7b24ed2dbabd32ea082294ae1b89d3f6842`, salidas `out/consolidation115-final-{cpu,cuda}`. Referencia de comparación `34339c2` conservada aparte; rollback 1.0.14 `out/joint114-release-*`. No confundir HEAD documental con fuente embebida.

Calibración API 3: candidatos privados sin PATCH/restauración de preferencias, gate de cola/inferencia, cancelación, desconexión, plazo y recuperación abrupta, CAS de revisión. Esquema 6 mide seis campos, incluidos hilos; dos variables nativas se vinculan por hash al proceso. Cuatro candidatos de hilos verificados en CPU/CUDA, selección efectiva 8/8 tras restart frente a fallback 3/3; coincide con el default nativo de este host y no demuestra un óptimo universal. FA activa desconocida y sin política automática nueva. Reservas, namespace y umbrales Plan Cache intactos.

Inferencia real: Inkling 98K al 50/75/90% y calentamiento/medición 95% correctos; el held-out original 95% acabó TIME_LIMIT a 1800.031 s y se completó por separado con el mismo SHA de entrada, sin mezclar tiempos/colocaciones. Qwen4 96K/128K al 75%, Qwen3.5 32K/75% y GPT-OSS libre/schema low 32K/75% pasaron. 36 respuestas completadas correctas y un intento sin evaluar por plazo. Una medición por punto más warmup/held-out: evidencia exploratoria, sin promoción Registry. Q8 mejora prefill en estos casos pero Qwen4 pierde decode frente a F16/u256; no hay ganador universal. Faltan cinco réplicas, más tareas y ocupaciones Qwen4 90/95%.

Checkpoints RAM opt-in default0/cap256 MiB: costes y restauración real en Inkling/Qwen3.5/Qwen4, equivalencia funcional y aislamiento con fixtures públicos. Sin política adaptativa ni equivalencia bit a bit general. CTest CPU/CUDA 15/15;21 grupos QA finales aprobados con un rechazo inicial de banco conservado, seguridad 18 y TLS 36 por backend. Upgrade/rollback 5→6→5 y job interrumpido recuperado por 1.0.14 con misma DB/clave, sin restaurar credenciales. Estabilidad corta 31/31 en 300.156 s; RSS +5.1 MiB se conserva para seguimiento, no prueba ausencia de fugas.

Desktop 1.0.10 fuente compilada `14e8930`: corrige gate API 1, reconoce mantenimiento, lectura/cancelación y alcance de ocupación/presupuesto/recursos/FA/costes. Mide chat corto 96 sin activar flags; WinUI0 errores/advertencias,  contrato local 7/7 y nativo CPU 3/3. Instaladores se describen en el informe y manifiestos; no se ejecutan. No hay QA visual nueva ni controles completos de seis campos/tarea/búsqueda.

Instaladores de prueba no instalados: Server `out/installers/20261215-151451-04c56a/Alfred-Server-v1.0.15-win-x64-cuda-sm120a-setup.exe` (SHA `682a809fd45c1daa5ca9181d9e5b1c5a61d23194c90a3f0d9901326d9377aab5`), Desktop `alfred-desktop/out/installers/20261215-150312-9c50aa/Alfred-Desktop-v1.0.10-win-x64-setup.exe` (SHA `2be633514743c238d97112426dc7d294df839e59adc7251973640d0b6c28bb61`). Manifiestos 43/599 archivos; payload Server con inferencia/restart real y PATH limitado, ejecutable idéntico al probado. [Identidades y entrega](docs/architecture/evidence/release115-delivery.json).

Todas las 18 fases siguen PARTIAL; se conserva íntegra la historia y sus criterios pendientes debajo. Prioridad siguiente: serie completa95% Inkling y réplicas, Qwen4 90/95% en ambas ventanas, más Qwen3.5/GPT-OSS, herramientas semánticas Registry, FA observable, Low Memory/colocación, perfiles/checkpoints adaptativos, UI/clientes/roles/segundo host. MTP/DFlash2/especulación y 8/24 h DEFERRED_BY_USER; bancos preservados, no bloqueantes y sin estabilidad prolongada validada. CLI/Unsloth sin cambios; pin nativo 1579b0254, sin copia AGPL, fuente 963971fd8 desconocida. Sin push, instalación ni modificación de pesos, claves, certificados, firewall o perfil habitual.

## 15 de diciembre de 2026 · Server 1.0.14 · Selección conjunta · PARTIAL

Prevalece el [informe de selección conjunta](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Fuente compilada `80e479c991cfaf7a77af3c670a19e76a233d6de36cb955f57273f804fb8c94e2`, binarios `out/joint114-release-{cpu,cuda}`. Opt-in explícito para batch, microbatch y KV, comparación Pareto entre tareas/fixtures/presupuestos compatibles, fallback numérico y precedencia Manual. Búsqueda administrativa acotada a cuatro candidatos; ninguna calibración durante conversaciones normales. Plan Cache mantiene namespace, reservas y umbrales, e incorpora los valores/huella seleccionados a su identidad.

Pasaron los diez bancos principales: selección real en Llama CPU/CUDA, Inkling y Qwen4 Auto/offload parcial; cuatro candidatos verificados por búsqueda; reinicio, invalidez y preferencias explícitas. Ocho tareas implementadas con fixtures efectivos; las de herramientas y ocupación progresiva siguen pendientes. Se conservan 27 calibraciones completas aceptadas y 11 intentos rechazados en estos bancos, sin reinterpretar los fallos como éxitos. Inkling structured_output valida 256/512 tras agotar 96/192; reasoning valida 512 tras agotar 256. Llama code sigue rechazado con 96/192/256/512. Las tareas nuevas tienen cobertura y límites por familia en el informe.

CTest CPU/CUDA **15/15** cada uno; diez bancos principales y dieciséis QA finales aprobados. Seguridad **18/18** y TLS **36/36** por backend. Estabilidad corta **31/31 en 300.406 s**, sin reutilización entre credenciales; se conserva la pequeña tendencia de memoria para seguimiento. Contratos nativos CPU/CUDA, aplicación medida después de restart y actualización/rollback con registros 1.0.13/esquema4 y 1.0.14/esquema5 en una misma base temporal aprobados, sin restaurar credenciales. Evidencia en el informe; un fallo inicial del banco diagnóstico fue corregido y queda registrado como intento fallido. Instalador CUDA sm120a generado y **no instalado**: `out/installers/20261215-113811-1c6518/Alfred-Server-v1.0.14-win-x64-cuda-sm120a-setup.exe`; SHA `d7aa8caf5362c93e5608758beb9176510a11d5c5ac0856f861366e1ea406a4b8`. Manifiesto de 43 archivos y ejecutable idéntico al probado; inferencia/restart desde payload con PATH limitado a paquete+Windows aprobados. Fuente compilada 80e479c, empaquetado d7fd47d (solo pruebas posteriores).

Desktop 1.0.9 y CLI intactos; Unsloth solo lectura, pin observado `c7e65d0455`. MTP/DFlash2/auxiliares y 8/24 h `DEFERRED_BY_USER`; no bloquean instaladores ni significan estabilidad prolongada validada. Conservar las 18 fases y los pendientes originales: hilos/FA/colocación conjunta, Low Memory, alta ocupación, Inkling/prefill, Qwen4 96K/128K, Qwen3.5/GPT-OSS largos, checkpoints adaptativos, UI y clientes restantes. Sin push, instalación ni cambios en datos habituales.


## 14 de diciembre de 2026 · Server 1.0.13 · Recursos automáticos · PARTIAL

Fuente de producción `8122a094c38749ac4c9ed709328c3eb304d76b34d139500ae144d479b85e5ac8`; salidas `out/automatic113-release-{cpu,cuda}`. Auto-contexto reutiliza colocaciones en memoria y tras reiniciar mediante metadatos/checksum `placement-candidates-v2`. Revalidación no_alloc y reservas intactas; reconsideración 900 s/crecimiento de recursos/cambio de identidad, sin buckets de memoria libre. Una asignación fallida invalida candidato. No hay conversaciones ni KV en disco, ni cambio de esquema SQLite. Rollback a 1.0.12 probado con estado temporal.

Bancos finales: Auto Llama GPU 19 casos, CPU 18; Inkling y Qwen4 con cinco recargas y restart. Todos pasaron. Planificación fría/repetida/restart (ms): Llama 1357/313/304; CPU 912/235/231; Inkling 2205/559/511; Qwen4 19839/424/437. Qwen4 tuvo dos refits legítimos en cinco recargas; conservar máximos/dispersiones, no prometer mejora universal. CTest CPU/CUDA 14/14. Calibration Registry esquema 4 valida cinco muestras frías y un held-out por tarea, con retención 64 y selección por objetivo/contexto compatible. Llama validó short_chat/document_retrieval/structured_output y rechazó code; Inkling validó short_chat/document_retrieval/code y rechazó structured_output; Qwen4 Auto validó las cuatro. No promocionar los rechazos. No hay afinado conjunto de KV/batch/hilos ni política global nueva para Inkling.

Prevalece [el informe automático](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Instalador generado (no instalado) en `out/installers/20261214-203522-f3ec5e`; manifiesto de 43 archivos verificado. SHA de instalador `637c2dea2180fda8214a37c44d7106e90fee674776ce967bf1f48505a134b44b`. HEAD de empaquetado 556152e, distinto de fuente compilada; solo cambió el banco. QA final 13/13 bancos, seguridad 18/18 y TLS 36/36 por backend, estabilidad CUDA 31/31 en 300.203 s. Contratos nativos CPU/CUDA y generación/restart desde el payload aprobados. Los dos fixtures rechazados se reprodujeron con token_limit de 96; no promocionarlos ni interpretarlos como defecto general del modelo.

Desktop 1.0.9 y CLI intactos; Unsloth observado `c7e65d0455`, solo lectura. Sin push/despliegue ni cambios en instalación, pesos, credenciales o red habituales. MTP/DFlash2/especulación y 8/24 h `DEFERRED_BY_USER`, no bloquean esta continuación ni equivalen a estabilidad prolongada. No repetir OpenCode xhigh real ya reportado salvo regresión concreta.


## 14 de diciembre de 2026 · Server 1.0.12 · Recursos · PARTIAL

Server 1.0.12 introduce candidatos de colocación reutilizables entre plan y carga real (8/60 s, contexto explícito, perfiles automáticos), con grafo no_alloc y memoria actual revalidados. Fuente de producción `f3dee7a`; salidas `out/resource112-final-{cpu,cuda}`. Installer CUDA `out/installers/20261214-142929-dc8d4b`, no instalado. CTest CPU/CUDA 14/14, matriz local y estabilidad corta aprobadas. Inkling 96/64 F16 experimental: decode mediano 60.22 tokens/s, TTFT 6.768 s, 6/6 correctas; no cambiar el default global. Planificación repetida real: mediana 404 ms tras calentamiento frente a estimación inicial 15.757 s, con misses conservados. Qwen4 98K y 128K al 50 % pasó 2/2 por ventana; Inkling 96/64 al 25 % pasó 2/2. Ver informe para ampliaciones posteriores, límites y evidencia. Desktop 1.0.9, CLI y Unsloth limpios. No push/despliegue.

Prevalece la política de esta intervención: las pruebas de estabilidad de 8 y 24 horas quedan `DEFERRED_BY_USER` hasta la consolidación final. Se conservan los bancos y comandos; no bloquean fases ni instaladores de prueba, y no constituyen estabilidad prolongada validada. Continúan las pruebas cortas, carga/descarga, liberación de recursos y regresiones CPU/CUDA.

El usuario reporta una sesión real de OpenCode en macOS con Qwen4 xhigh satisfactoria: descubrimiento, variantes, historial de razonamiento, lecturas/herramientas, compactación y continuación. La ruta original de `reasoning_content` se considera validada por ese reporte, no por una ejecución remota nuestra. No se verificaron independientemente los cambios del proyecto. Las tasas mostradas por el cliente no son métricas de decode del servidor. No repetir esta validación sin un cambio relevante. Véase [continuación de recursos](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md).


## 14 de diciembre · Server 1.0.11 · PARTIAL

[Continuación del motor, QA, comparación de memoria y estado de las 18 fases](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Se corrige el historial assistant con reasoning_content mediante las plantillas nativas, se prueban cinco familias con herramientas de varias vueltas y se añaden diagnósticos de rechazo sin contenido. Inkling reproduce una discontinuidad no monótona del cómputo; el experimento de presupuesto fijo identifica la contribución del offload de operaciones sobre pesos host. Las mediciones reales conservan el intercambio entre prefill, decode y TTFT; no se promociona una política automática por una estimación. Todas las fases siguen PARTIAL y los criterios especulativos DEFERRED_BY_USER. Desktop permanece en 1.0.9. Sin push, instalación ni cambios en pesos, credenciales o red habituales.

## 14 de diciembre · Server 1.0.10 · PARTIAL

[Informe, pruebas, configuración para Mac y rollback](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Código inicial 8451880 y corrección 829086a. CTest CPU y CUDA 14/14 por backend, historial de Auto restaurado e invalidado con los siete modelos. El nuevo instalador de prueba no se instaló. Desktop permanece en 1.0.9. Se corrigió el 503 de Qwen4 y GPT-OSS con techo 16384. Pasaron 14 cargas. Pendientes clientes remotos, revisión de Mistral y Gemma y continuación de Inkling. MTP y DFlash2 siguen aplazados.

## 13 de diciembre de 2026 · Server 1.0.9 · PARTIAL

[Continuación y evidencia](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) de 3f45b6a. CPU Release 14/14 y plugin 1.0.0 con siete modelos. Llama conserva 16384 como referencia tras descargar. Falta repetir con CUDA y capturar solicitudes sintéticas de clientes antes de avanzar a Inkling. Desktop sigue en 1.0.9. Sin despliegue.

## 13 de diciembre · Descubrimiento y planificación · Server 1.0.8 y Desktop 1.0.9

Estado PARTIAL. Prevalece el [informe de continuidad](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) sobre resultados anteriores para estos binarios. Server 86eae95 y Desktop 69083dd en main. Sin push, sin modificar instalación, modelos ni credenciales. Conservar las 18 fases. MTP y DFlash2 siguen DEFERRED_BY_USER.

Se actualizaron src/app/llm_engine.cpp, inference_request.cpp, chat_inference.cpp, src/server/{server_config,model_manager,inference_service,model_calibration}.cpp, include/alfred/response_schema.h y ModelsPage en Desktop. Ver tests/context_series.py, tests/discovery_contract.py y tests/structured_contract.py. Los binarios y pruebas vigentes están en out/final-local-cpu y out/final-server-cuda. El empaquetador ahora respeta el destino de CMake. No usar los ejecutables antiguos de Release.

Las regresiones y la matriz del SDK se documentan en el informe enlazado. Ver tests/capability_matrix.py y tests/context_series.py. GPT-OSS devolvió texto adicional antes del objeto al 75 % con topes de 192, 512 y 1024, incluso sin reutilizar prefijo. Preservar la respuesta completa en las pruebas de formato. Inkling F16 a 97536 con microlote 32 mejoró la generación a 58,6 tokens/s pero elevó el tiempo al primer token a 10,79 s.

El plugin 1.0.0 pasó cuatro estados en siete modelos. CTest 13/13, seguridad 18/18 y TLS 35/35 por backend. Qwen4 asignó 98304 y 131072 y extrajo correctamente tres constantes de código dos veces por ventana al 25 %. Estas mediciones no validan la ocupación máxima. Inkling llegó a 97536 pero su grafo de cómputo sigue limitando los pesos en GPU. Siguiente prueba prioritaria, escalar la ocupación de Qwen4 sin mezclar resultados de colocaciones distintas y conservar los fallos en frío.

## 13 de diciembre · Server 1.0.7 y Desktop 1.0.8

Estado PARTIAL. El [informe de inferencia y credenciales](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) actualiza las 18 fases y sustituye los estados anteriores cuando se solapan. Qwen4 y GPT-OSS pasaron una recuperación distribuida al 95 % en Auto F16 con 32768 tokens asignados. Con 65536 explícitos Qwen4 pasó las nueve repeticiones y los calentamientos hasta 62248 tokens. GPT-OSS falló en frío con 62247 y acertó tres veces con prefijo. Al 75 % pasó con presupuesto 512 pero falló con 192 en otra distribución. Siguiente acción en CUDA, fijar la distribución y aislar salida y caché con cargas nuevas de GPT-OSS. Las cuotas por familia y la migración al esquema 4 se documentan en [API Keys](docs/architecture/API_KEYS.md). Las 16 estimaciones hasta 131072 no certifican esas ventanas. Quedan pendientes más repeticiones y tareas, rendimiento por perfil, JSON estricto, pruebas físicas remotas y estabilidad de 8 y 24 horas.

Server incorpora edición por revisión, suspensión, recuperación local y auditoría de claves. Desktop separa API Keys del perfil de conexión. Ver [permisos, recuperación y rollback](docs/architecture/API_KEYS.md). MTP, DFlash2 y los criterios especulativos vinculados quedan DEFERRED_BY_USER. Se conservan evidencias históricas.

## Estado vigente del 13 de diciembre de 2026

PARTIAL. El [informe de motor](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) contiene el estado individual de las 18 fases y prevalece sobre anotaciones históricas. Motor c6c87bf, clientes b61db41 y prueba de presión 6c7c55d. Se verificaron los siete modelos con Auto F16 mediante extracción corta. Qwen3.5 recuperó información con 118393 y 121578 tokens de entrada en el binario final. Inkling Q8 pasó las cuatro ocupaciones. CPU final 168/168 durante una hora. Fase 15 PARTIAL por generación y SSE pendientes desde Studio en macOS. MTP experimental por diferencias en es/en y JSON fallido también en la referencia. DFlash2 y la proyección reducida siguen fuera de producción. Pendientes 8 y 24 horas.


## Ampliación de inferencia y TLS del 12 de diciembre de 2026

El [informe de mediciones y límites](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) actualiza las filas históricas. Estado global PARTIAL. Fase 15 PARTIAL por reporte del usuario para TLS 1.3 desde macOS, salud, catálogo autenticado y conexión de Unsloth Studio. Quedan por confirmar la generación y el streaming desde ese cliente. Ver la [guía reproducible](docs/private-network/README.md).

| Fases | Cambio y aceptación restante |
|---|---|
| 1, 4 | OpenSSL 3.5.10 estático y apagado de ambos listeners validados localmente. Pendiente rotación en vivo. |
| 2, 3 | Dos auxiliares verificados en out, sin publicarlos como modelos. Faltan gestión en catálogo y recuperación transaccional de descargas. |
| 5, 6 | 8982cfb amplía el historial y diferencia latencia de rendimiento. CPU local validada. Falta calibración de siete familias. |
| 7, 8 | Se conservan límites y aislamiento previos. Faltan ventanas largas y checkpoints especulativos equivalentes. |
| 9, 10 | 90adcd3 protege el rollback. Qwen4 HTTP 0–4 validado en una carga. DFlash2 sigue en sonda. Se corrigió y se volvió a medir el exceso de presupuesto. |
| 11, 12, 13 | 56e79cc muestra el estado y guarda cambios para reinicio. Pendientes validación visual, certificados en UI y coste de monitorización. |
| 14, 15 | 1cad1f7 permite TLS 1.3 optativo con lista de IPv4. Falta matriz completa de permisos y certificados. |
| 16, 17 | CPU y CUDA 12/12 CTest cada uno, HTTPS y SSE en loopback. Faltan LAN, pruebas prolongadas y regresión completa de clientes. |
| 18 | Evidencia y rollback documentados. No se ha desplegado ni cambiado la configuración instalada. |

## Continuación del 12 de diciembre de 2026

El [informe de ejecución](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) amplía el seguimiento de las 18 fases de abajo. Puntos de partida limpios en main, Server 1743394, Desktop fcd98cb, CLI 90ff163. Se mantiene llama.cpp 1579b02545274244eb159d204218d8dfab37baf0 de dc70bcf. Las mediciones de la revisión 74e7f446 son históricas.

| Fase | Avance comprobable y aceptación pendiente |
|---|---|
| 1 | Inventario SHA-256 actualizado. La instalación habitual permanece intacta. |
| 2 | Reserva agregada al admitir y reanudar, comprobaciones durante la escritura. Falta interrupción durante publicación entre volúmenes. |
| 3 | Harmony restringido por plantilla. Pendiente matriz de herramientas por familia. |
| 4 | Se conserva la prueba de apagado. Falta rotación prolongada de pesos. |
| 5 | Conservación por recursos efectivos, latencia y binario. Faltan objetivos adicionales al texto corto. |
| 6 | Revalidación del contexto medido y prioridad manual probadas. No se eligen automáticamente drafters. |
| 7 | No se adoptan límites de contexto de Studio. Falta validar ventanas largas. |
| 8 | No se modificó la retención de estados. Faltan ediciones multivuelta y equivalencia especulativa. |
| 9 | GPT-OSS CPU y CUDA 9/9 y 2 rechazos HTTP 400 en cada backend. Faltan presupuestos independientes y otras familias. |
| 10 | MTP opcional validado por HTTP en Qwen4 con offload parcial. Falta selección adaptativa y validación en otras arquitecturas. |
| 11 | SHA-256 de arranque protegido por system:read. Falta medir sobrecarga de monitorización. |
| 12 | Resolución de enlaces por el catálogo y precisión de sampling. Falta validar descargas reales con enlace dividido. |
| 13 | Intervalo manual o 5/10/30 segundos y hash del servidor remoto. Falta comprobación visual. |
| 14 | Denegación al lector y cancelación de calibración probadas. Falta matriz completa de permisos. |
| 15 | Sin cambios de TLS, certificados o red. Conectividad macOS confirmada por el usuario. |
| 16 | 42/42 en los siete GGUF a 4096 tanto antes como después de integrar MTP. Serie sostenida Qwen4 de 378 tokens con MTP y sin él en el mismo binario. |
| 17 | Contrato Desktop 7/7, administración con Server CPU 12/12. Pendientes Studio, CLI en la versión final y pruebas de 8 y 24 horas. |
| 18 | Evidencia y compilaciones locales. Despliegue habitual pendiente de autorización. |

## Línea base del 11 de diciembre de 2026

Server parte de `455f8c1`, Desktop de `9af4fda`, CLI de `90ff163` y la referencia de solo lectura de Studio de `85803859bc`. Las cuatro ramas eran main y estaban limpias. El binario instalado coincide byte por byte con el payload de prueba de la versión 1.0.2 (SHA-256 `445dd9744446ef19251a587550ebedcf74ad488af218b4363c6f4e98eb8155f6`). La configuración instalada tiene SHA-256 `70498100864147d7255e62034e1a7725d7bf6866d8c1b55ddd09da1f2e87e7af`. Escucha en 127.0.0.1:8080, usa CUDA y configura 4096 tokens. El controlador observado fue 621.01 en la RTX 5070. La compilación identificó CUDA 13.5, SM 120a, MSVC 19.52 y CMake 4.2.3.

La línea base de llama.cpp estaba fijada a `171527522610996f5f0acf12334e185156ca8f44`, tanto en CMake como en el checkout usado para compilar. Su registro de arquitecturas contiene qwen4exp. La prueba de CPU de línea base pasó 11 de 12 en el aislamiento. La restante, model_manager, pasó con el permiso requerido para crear la junction de su fixture. Las pruebas y medidas históricas de Inkling y Qwen 3.5 están en [el informe previo](docs/FINAL_REPORT.md).

## Recuperación e integridad

El trabajo dl_1a8dd58bf8994237 estaba en estado failed con invalid_request, parámetro path y mensaje “GGUF architecture is missing”. La revisión almacenada es 3260a77d6f04ad2a5b227b1915b6a1d148140fad del repositorio unsloth/Qwen4-35B-A3B-GGUF. La verificación independiente de los archivos dio los siguientes resultados.

| Fragmento | Bytes | SHA-256 | Tensores |
|---|---:|---|---:|
| 0.part | 11876524128 | a3279790ac5ed52479275f9d7877f473f98261620541184d51a46d4414e2cc3b | 911 |
| 1.part | 11520258240 | 419b93856e79a6f2338160d98d3b6b75042c57786af92c3010405b7b808dc4b4 | 1 |

Ambos hashes coinciden con el manifiesto. El segundo fragmento solo declara split.no, split.count y split.tensors.count. La cabecera principal declara qwen4exp, 256 expertos, 8 expertos activos y ventana nativa 1048576. La suma declarada y observada es 912 tensores. El cambio de Server permite heredar la arquitectura del primer archivo si falta en un fragmento secundario identificado. Comprueba conflictos de arquitectura y de recuento, y mantiene la comprobación individual de offsets y tamaños. La API de descarga expone la fase de trabajo durante verificación, publicación y registro.

La huella SHA-256 del tensor F32[128] blk.40.indexer.k_norm.weight del primer fragmento es 871dd0254ed1662b16a25c1c3db349da073d8f11723a8dd15480397c016ade0b. Coincide con el marcador del cabezal MTP del 7 de diciembre utilizado por Studio. La comprobación leyó los 512 bytes en su offset de datos. Para esta revisión ya está presente el cabezal actualizado.

## Familias e inventario

| Variante | Bytes en disco | SHA-256 de archivo (Qwen 4 en tabla anterior) | Evidencia previa de inferencia |
|---|---:|---|---|
| Inkling-2-Mini UD-IQ1_S | 7764293056 | 17a7ff34acb0e1fe878309962458e0633172c7f93ffe3b1c4f5f6b317dc317db | SUPPORTED_WITH_LIMITATIONS |
| Qwen3.5-9B Q5_K_M | 6577841376 | dc2a39aef291f91a9116ad214058da0d86eb648743a124bd8c333787c4b9c91c | SUPPORTED_WITH_LIMITATIONS |
| Llama 3.2 3B Instruct Q4_K_M | 2019377600 | 6c99cc00ae910f6a532a80022cb4bc1939094527a089c29294b841c0bd87f74d | SUPPORTED_WITH_LIMITATIONS |
| GPT-OSS 20B Q4_K_M | 11624759488 | c27536640e410032865dc68781d80a08b98f8db5e93575919af8ccc0568aeb4f | SUPPORTED_WITH_LIMITATIONS |
| Mistral 7B Instruct v0.3 Q4_K_M | 4372812000 | 1270d22c0fbb3d092fb725d4d96c457b7b687a5f5a715abe1e818da303e562b6 | SUPPORTED_WITH_LIMITATIONS |
| Gemma 4 E4B Q4_0 IT | 5154941280 | 676c35070db6dbe52f93e9c864ee0fba4eddea94b9c875d9cb10daff453fbaee | SUPPORTED_WITH_LIMITATIONS |
| Qwen4-35B-A3B UD-IQ2_XXS | 23396782368 | 2 archivos | SUPPORTED_WITH_LIMITATIONS |

## Unsloth

La consulta git ls-remote confirmó las etiquetas 931 (5a4b73c94894c01d5d80a7419a8ac5cc72b356c8) y 932 (6c8dd01a1ef6a22d9e4933263d478d32036b1a2c). El diff entre los commits está disponible en el repositorio local. studio/backend/core/inference/llama_cpp.py configura el proceso GGUF, comprueba el marcador MTP y utiliza el contexto planificado para proponer profundidad. La ruta nueva comprueba también la familia, el dispositivo y el derrame a RAM. Con los 21,79 GiB de este modelo sobre una GPU de 12 GiB no se debe extrapolar la política de residencia completa. El código de Studio tiene licencia AGPL y se consultó como referencia. Las rutas de MLX y Transformers son independientes del backend GGUF de Alfred.

Los anuncios de kernels fusionados, selección de vocabulario del drafter, prefill MoE y corrección de entradas de DFlash2 pertenecen a la publicación de Unsloth. Sigue pendiente aislar las contribuciones de runtime y medirlas bajo offload parcial en esta RTX. No se ha restringido el vocabulario del modelo principal. DFlash2, MLX y las tasas de aceptación especulativas carecen de medición local. [Publicación 932](https://github.com/unslothai/unsloth/releases/tag/v0.1.932-beta) · [Pesos auxiliares MTP](https://huggingface.co/unsloth/Qwen4-35B-A3B-GGUF/tree/main/MTP)

## Seguimiento de las 18 fases

| Fase | Estado | Evidencia o criterio pendiente |
|---|---|---|
| 1 · Auditoría | PARTIAL | Revisiones, hashes, GPU, datos persistentes y CTest base documentados. |
| 2 · Split GGUF | PARTIAL | Trabajo recuperado offline y registrado con dos fragmentos. Falta probar interrupciones en publicación. |
| 3 · Compatibilidad | PARTIAL | Siete familias generaron con 2048 y 4096. Quedan herramientas y controles específicos por variante. |
| 4 · Ciclo de vida | PARTIAL | Banco reproducible tests/lifecycle_cycles.py. Cinco apagados durante SSE activo terminaron con código 0. Faltan cargas heterogéneas y duración prolongada. |
| 5 · Calibration Registry | PARTIAL | Cinco muestras exactas con Llama 3.2, persistencia tras reinicio, invalidación por recursos y scopes verificados. |
| 6 · Selección | PARTIAL | El planner revalida el contexto medido y respeta el contexto explícito. Falta comparar más objetivos y familias. |
| 7 · Contexto | PARTIAL | Recuperación y extracción de constantes al 50 % en siete familias. Se ampliaron las pruebas hasta 8192 o 16 384 según variante. Faltan límites superiores. |
| 8 · Prefix caching | PARTIAL | Reutilización medida en cuatro familias. Tres requieren fallback. Restauración opcional medida en Qwen3.5, Inkling y Qwen4. |
| 9 · Razonamiento | PARTIAL | Inkling y Qwen3.5 tienen evidencia previa. Falta validar el resto. |
| 10 · Memoria | PARTIAL | Inventario y revisión de MTP. Faltan comparaciones controladas. |
| 11 · API de diagnóstico | PARTIAL | Status, resources, modelos, uso y plan existentes. Persistencia, exclusión, cancelación e invalidación de calibración verificadas. |
| 12 · Catálogo Desktop | PARTIAL | Cruce por public_id, nombre publicado, tamaño del grupo y estimación según permisos. |
| 13 · Diagnostics Desktop | PARTIAL | Se conserva el panel de administración. Vista de calibración y diagnósticos compilada en Release. Verificado el panel con permisos de lectura y las restricciones sin system:read. La vista autenticada mostró revisión del motor, cola, modelo y recursos. Cerrar Desktop dejó vivo al servidor. |
| 14 · Permisos | PARTIAL | Scopes y ACL previos. Permisos y concurrencia de calibración verificados. Falta completar la matriz por rol. |
| 15 · Acceso privado | PARTIAL | Usuario confirmó desde macOS TLS 1.3, SAN, /health 200, catálogo autenticado y conexión de Studio. Pendientes generación y SSE desde Studio. |
| 16 · Benchmarks | PARTIAL | Banco ampliado para aceptar la primera ruta de un grupo GGUF. |
| 17 · Estabilidad e interoperabilidad | PARTIAL | SDK 13/13, curl 12/12 y tres clientes sobre el mismo servidor. Prueba de una hora aprobada con 115 solicitudes. Quedan ocho y veinticuatro horas. |
| 18 · Cierre | PARTIAL | Seguimiento activo. La matriz completa y la validación visual siguen abiertas. |

## Ejecución de prueba y rollback

Usar el ejecutable Release del directorio de compilación por su ruta completa. Para pruebas, usar config init y serve con el mismo --data-dir absoluto nuevo, --offline y un puerto libre de loopback. La instalación habitual y los pesos originales se mantienen separados de las pruebas. Para volver al ejecutable instalado, detener el proceso de prueba con stop autenticado y ejecutar el binario de la instalación habitual. No borrar la carpeta models ni la base de datos.

Los cambios se guardaron en commits locales de Server y Desktop. CLI y Unsloth se consultaron en modo lectura.

## Resultados reproducibles de la intervención

La reanudación autenticada del trabajo original finalizó sin conexión. El catálogo registró una sola entrada local/qwen4-35b-a3b-ud-iq2-xxs de 23 396 782 368 bytes. El motor original rechazó el pretokenizador qwen4 en las cuatro solicitudes de 2048 tokens de contexto. El candidato aislado de llama.cpp es 74e7f44650e264c311e777cd894e24f9847dc050. [Cambio de vocabulario](https://github.com/ggml-org/llama.cpp/commit/74e7f44650e264c311e777cd894e24f9847dc050)

En el motor de referencia, el banco con contexto 2048, un calentamiento y tres repeticiones midió medianas de decode de 110,73 tokens/s para Mistral y 197,69 tokens/s para Llama 3.2. Los informes locales son out/master-family-Mistral.json y out/master-llama-baseline.json. Estas series cortas cubren generación convencional. La evidencia para contexto largo y herramientas sigue abierta.

En 100 ciclos de arranque y parada en reposo, los 100 procesos terminaron con código 0. Mediana de parada 81,345 ms, máximo 398,19 ms. Evidencia local en out/lifecycle-idle-baseline.json. En Desktop pasaron el contrato de cliente y la prueba de catálogo con dos GGUF reales, nombres, alias, estimaciones y tamaño. La compilación Release que incorpora la vista de calibración terminó sin avisos ni errores. Evidencia en el directorio out de Desktop, master-model-import.json.

El proxy TLS pasó ocho pruebas en loopback, incluidas confianza, SAN, restricciones de cliente, Bearer, autorización administrativa y streaming SSE con inferencia real. Evidencia en out/master-private-tls.json y procedimiento en docs/private-network/README.md. El usuario confirmó posteriormente la conexión desde macOS.

La rama de Unsloth tiene rutas optativas distintas. La poda del vocabulario actúa en el cabezal borrador y requiere comprobar fallback y aceptación en español y código. DFlash2 corrige las entradas del modelo auxiliar después de la mezcla de bloques. Los kernels de CUDA candidatos abarcan router, reducción de expertos y reutilización de K/V en atención agrupada. La presencia de estos cambios en el fork no demuestra que aceleren la inferencia con offload parcial en esta máquina. [Cabezal borrador](https://github.com/unslothai/llama.cpp/pull/538) · [DFlash2](https://github.com/unslothai/llama.cpp/pull/544) · [Router](https://github.com/unslothai/llama.cpp/pull/583) · [Reducción de expertos](https://github.com/unslothai/llama.cpp/pull/584) · [Atención agrupada](https://github.com/unslothai/llama.cpp/pull/586)

## Generación de referencia y pruebas de integración

Con contexto asignado de 2048 y tres repeticiones posteriores al calentamiento, las medianas de decode fueron 93,57 tokens/s en Gemma 4 E4B, 53,17 en GPT-OSS 20B, 47,88 en Inkling y 48,76 en Qwen3.5. Las últimas respuestas terminaron al alcanzar 48 tokens. Inkling consumió ese presupuesto sin texto visible en la última muestra. Estas mediciones acreditan ejecución del motor y dejan abierta la evaluación de calidad. Los archivos out/master-reference-*.json contienen respuestas y tiempos.

El contrato out/master-calibration-context.json confirma que el Server persiste cinco mediciones con contexto efectivo de 1024 tras reiniciar. Con contexto automático revalida ese candidato y registra calibration_registry como origen. Con contexto explícito de 2048 lo respeta y considera obsoleta la medición anterior. Un cambio de número de hilos también la invalida. La lectura y la ejecución tienen permisos separados.

Cinco apagados con Llama 3.2 y un stream abierto terminaron con código 0 entre 625,89 y 814,96 ms. El informe out/master-stream-final.json contiene los tiempos individuales. La comprobación visual del cliente WinUI se hizo con el catálogo sintético local y perfil aislado. En Modelos se vieron el estado en disco y la estimación no disponible. En Servidor apareció el requisito system:read y los controles administrativos quedaron deshabilitados. En el catálogo se detectó el redondeo a 0,00 GiB para archivos diminutos y se corrigió el formateo por unidad.

## Validación del 12 de diciembre

La revisión de llama.cpp que entiende el pretokenizador qwen4 quedó aislada en 1ad0baa. El primer intento CUDA consiguió cargar los pesos en 9673 ms. Las cuatro solicitudes fallaron por combinar enable_thinking=false con reasoning_effort=low. El cambio 1707ac5 comprueba el comportamiento de la plantilla y utiliza off cuando el modelo exige desactivar ambos controles. El perfil reconoce low, high y xhigh con razonamiento activo. Las combinaciones contradictorias reciben un error de entrada. La recuperación GGUF y el registro se guardaron en 4467b60. Desktop contiene los cambios de catálogo y diagnóstico en f165715.

Con el modelo recuperado, el candidato CUDA procesó cinco respuestas consecutivas en español después del calentamiento. Todas finalizaron con stop. Mediana de 37,40 tokens/s con intervalo observado de 35,89 a 38,04. La respuesta correcta, París, venía en un bloque Markdown y falla como JSON estricto. El motor anterior fallaba durante la carga. Esta comparación acredita compatibilidad y deja sin calcular una mejora porcentual de velocidad.

### Matriz de recuperación al 50 % y extracción de constantes

Cada celda agrupa tres repeticiones por tarea tras el calentamiento. Se exige que el objeto JSON coincida exactamente, que el conteo previo sea correcto y que la generación concluya con stop. La velocidad es la mediana de decode de las seis respuestas. La ocupación representa la entrada tokenizada e incluye la plantilla.

| GGUF | Aciertos a 2048 | Tokens/s | Aciertos a 4096 | Tokens/s | Máxima entrada aprobada a 4096 |
|---|---:|---:|---:|---:|---:|
| Llama 3.2 | 6/6 | 140,5 | 6/6 | 134,9 | 2047 |
| Mistral | 6/6 | 78,7 | 6/6 | 77,9 | 2045 |
| Gemma 4 | 6/6 | 91,4 | 6/6 | 89,6 | 2046 |
| GPT-OSS | 6/6 | 63,3 | 6/6 | 63,6 | 2040 |
| Qwen3.5 | 6/6 | 54,2 | 6/6 | 53,9 | 2048 |
| Qwen4 | 6/6 | 34,4 | 6/6 | 35,9 | 2027 |
| Inkling | 6/6 | 74,6 | 6/6 | 68,0 | 2027 |

Inkling se quedó en 3/6 a 2048 con un presupuesto de 192 tokens. La tabla recoge su repetición con 768 tokens. El resto utilizó 192. Se conservaron ambas series en [la evidencia de ejecución](docs/architecture/evidence/master-validation.json). Las pruebas cortas de referencia usaron otro prompt y un límite distinto, por lo que sus tasas no sirven de comparación directa con esta tabla.

En la repetición de la primera entrada a 2048 se reutilizaron 1006 tokens en Gemma, 1010 en GPT-OSS, 1008 en Llama y 1015 en Mistral. El runtime rechazó el retroceso de la secuencia en Inkling, Qwen3.5 y Qwen4. Alfred repitió el prefill completo y contabilizó cero tokens reutilizados en esos tres casos.

### Dependencias y alcance de las optimizaciones

El cambio 96a291c6cdc4adc2af38d5776369f676e8c5498c del fork de Unsloth propone seleccionar hasta 98 304 filas de 248 320 para el borrador. Prioriza controles, bytes y orden de fusiones BPE. Mantiene la verificación sobre el vocabulario completo. Los identificadores poco frecuentes, la puntuación de código y los acentos requieren mediciones de aceptación propias. La reserva propuesta es de 512 MiB tras copiar el subconjunto. La asignación observada de Qwen4 obliga a repartir los pesos entre RAM y GPU. El marcador del cabezal integrado está verificado, pero el motor de Alfred ejecuta decodificación convencional. [Diseño y condiciones del cabezal](https://github.com/unslothai/llama.cpp/pull/538)

DFlash2 usa un modelo auxiliar y requiere las filas mezcladas a la entrada del siguiente bloque tras PLE. La propuesta e8501d30d45a9d9531dc8b2e2f39046d815daac4 corrige la selección de esas filas. Las variantes auxiliares Q4_K_M y Q8_0 quedaron pendientes de autorización. Los kernels de router 6767ee85488769d75f61058f58fbe489b63ce720, reducción de expertos fc61564972370f8ce4966272788b1fb8abbbdbc8 y reutilización de K/V 705da3bf229b7bf871e6b9caa25d3aef01bf5182 requieren evaluación separada. La ruta Metal afecta el backend de GGUF en Apple Silicon. MLX y DFlash2 sobre MLX requieren un motor independiente. Ambas rutas quedan diferidas. [Corrección DFlash2](https://github.com/unslothai/llama.cpp/pull/544)

### Estabilidad y clientes

Pasaron las doce pruebas CTest en cada compilación Release y los once tests del banco avanzado. El SDK oficial 3.67.0 pasó 13/13, incluidos UTF-8, herramientas con continuación y recuperación tras desconexión. curl pasó 12/12. Se verificaron visualmente en WinUI la revisión de llama.cpp, actividad, cola, RAM, VRAM y modelo registrado con un servidor real aislado. El control de permisos se comprobó también con un perfil restringido. La prueba de CPU con Llama 3.2 alternó dos claves durante 91,58 segundos, obtuvo quince respuestas exactas y observó cero tokens reutilizados entre clientes. El proceso finalizó con código 0. No se infiere estabilidad de larga duración a partir de esta serie.

### Restauración de prefijos y límites de memoria

El cambio local 957e2cb incorpora una copia opcional en RAM para el contexto activo. El parámetro entero resources.prefix_checkpoint_mib acepta de 0 a 256 y vale 0 por omisión. Tras un rechazo del retroceso se guarda un límite de lote anterior al último, si cabe en el presupuesto y el sistema conserva el margen de RAM. El motor comprueba el prefijo de tokens, el tamaño restaurado y la posición. Ante incompatibilidad vuelve a procesar la entrada. El cierre del modelo, un cambio de ámbito, el fallo de generación o cinco minutos de inactividad descartan el estado. La aplicación no lo escribe en archivos. La política de inactividad se verificó por inspección del código.

| Modelo con contexto de 4096 | Bytes de la copia | Tokens reutilizados | Primer reprocesamiento con captura | Cuatro restauraciones posteriores |
|---|---:|---:|---:|---:|
| Qwen3.5 | 103 060 276 | 1536 | 447,8 ms | 85,5–88,3 ms |
| Inkling | 221 970 764 | 1536 | 1560,8 ms | 350,1–400,7 ms |

La tabla corresponde al primer ejercicio de recuperación, semilla 1234 y presupuesto de 256 MiB. Mide el procesamiento de la entrada repetida, sin incluir la generación. Con 128 MiB Inkling procesó la entrada completa. Ambos modelos acertaron las diez respuestas medidas a 4096 con 256 MiB. En ambos casos se verificaron cero tokens reutilizados y cero bytes de copia después de cambiar de clave y al volver a la original. Esta prueba no demuestra la misma mejora con conversaciones editadas ni equivalencia numérica de logits.

Qwen4 con F16 y Q8_0 a 8192 pasó seis de seis recuperaciones por formato y cuatro comprobaciones adicionales por formato. La entrada más larga fue de 6143 tokens. Las medianas de generación fueron 52,95 y 53,92 tokens/s respectivamente. Los intervalos observados se solapan. La primera prueba Q4_0 devolvió 503 sin muestras. En otro ensayo de Qwen4 a 4096 el planificador informó does_not_fit con 13 811 793 920 bytes disponibles, 12 921 818 400 requeridos para el host y 1 073 741 824 de reserva. Se conservó esa reserva.

### Cambios locales y reproducción

Server mantiene la autoridad sobre los permisos, la planificación, la cola, la inferencia y el registro persistente. Desktop consume las API de Server. Los commits locales de Server son 1ad0baa (motor), 4467b60 (GGUF dividido y calibración), 1707ac5 (plantilla Qwen4), c850b27 (familias), 02d9b63 (TLS), 3f715a3 (bancos de pruebas) y 957e2cb (estado de prefijo). Desktop incorpora f165715. La prueba conjunta de clientes pasó 10/10. Cuando ya hay un modelo cargado, la estimación de otro devuelve 409 engine_busy. Tras descargar el modelo de memoria, la estimación sin tokenizador no acredita una asignación real.

La calibración se consulta con models:read y system:read. Para ejecutarla se requieren calibration:manage, system:read, models:manage e inference:execute. Se verificaron la cancelación y la conservación de la medición anterior. La [guía de TLS](docs/private-network/README.md) describe la conexión desde la Mac, ya confirmada por el usuario. Los ocho casos locales no acreditan conectividad desde otro equipo.

Ejemplo para PowerShell desde la raíz de Server. Los nombres de salida deben estar libres. Los bancos usan un directorio aislado y escucha local. Los archivos de estado pueden contener credenciales de prueba y deben mantenerse fuera de Git.

```powershell
$models = Join-Path $env:LOCALAPPDATA 'AlfredServer/models'
$cuda = 'cmake-build-qwen4-cuda/Release/alfred-server.exe'
$cpu = 'cmake-build-qwen4-cpu/Release/alfred-server.exe'
$llama = Join-Path $models 'dl_580589d0990cdf1e/Llama-3.2-3B-Instruct-Q4_K_M.gguf'
$q4 = Join-Path $models 'dl_1a8dd58bf8994237/Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf'
python tests/advanced_inference_validation.py --server $cuda --model-dir $models --model qwen --contexts 8192,16384 --occupancies .25,.75,.925 --fixtures retrieval,code --suite all --repetitions 3 --max-tokens 192 --profile auto --gpu-layers -1 --prefix-checkpoint-mib 256 --output out/repeat-long-qwen.json
python tests/advanced_inference_validation.py --server $cuda --model-dir $models --gguf $q4 --contexts 8192 --occupancies .25,.75 --fixtures retrieval --repetitions 3 --max-tokens 192 --profile auto --gpu-layers -1 --cache q8_0 --output out/repeat-qwen4-q8.json
python tests/endurance.py --server $cpu --gguf $llama --seconds 3600 --interval 30 --output out/repeat-hour.json
```

Para Inkling cambiar el selector a inkling, el presupuesto a 768 y el archivo de salida. Para las siguientes pruebas de duración usar 28800 y 86400 segundos en ejecuciones independientes. Ambas quedan diferidas. Para desactivar la copia basta con omitir el parámetro o asignarle cero y reiniciar el servidor de prueba. Volver al motor anterior impide usar el pretokenizador de Qwen4. Conservar el registro y los dos GGUF recuperados.

### Contextos ampliados, concurrencia y razonamiento

Las siguientes series usan recuperación y extracción de constantes con ocupaciones objetivo del 25 %, 75 % y 92,5 %. Cada ventana tiene dieciocho respuestas medidas. La concurrencia incluye una, dos y cuatro credenciales con mensajes sintéticos. La cola recibe peticiones simultáneas y el motor las procesa en serie.

| Variante | Aciertos a 8192 | Entrada máxima a 8192 | Aciertos a 16 384 | Entrada máxima a 16 384 | Solicitudes de concurrencia correctas |
|---|---:|---:|---:|---:|---:|
| Llama | 18/18 | 7560 | pendiente | — | 21/21 |
| Mistral | 18/18 | 7577 | pendiente | — | 21/21 |
| Gemma | 18/18 | 7575 | pendiente | — | 21/21 |
| GPT-OSS | 18/18 | 7569 | pendiente | — | 12/13 con none |
| Inkling | 18/18 | 7411 | 18/18 | 15 136 | 42/42 |
| Qwen3.5 | 18/18 | 7548 | 18/18 | 15 142 | 42/42 |

GPT-OSS devolvió HTTP 500 chat_output_error al finalizar el mensaje PUBLIC-CLIENT-3 con reasoning_effort=none. El banco detuvo la progresión al primer fallo. Se reprodujo con 192 y 768 tokens en concurrencia y dos veces de forma serial con 768. Con low y medium pasaron los tres casos seriales por nivel. Con low pasaron las 21 solicitudes concurrentes. El commit 5127286 descarta el estado tras errores finales de entrega o análisis, y la siguiente respuesta válida usó cero tokens en caché. Persiste el error de formato con none. Para reproducirlo usar tests/serial_reasoning.py con los argumentos --server, --gguf y --output sobre GPT-OSS. El banco señala fallo si algún caso falla. No se cambió el nivel solicitado por el cliente.

### Estabilidad de una hora

La prueba de Llama 3.2 en CPU completó 3601,421 segundos con 115/115 respuestas exactas, dos claves alternas, cero tokens reutilizados y código de salida 0. La memoria privada pasó de 1 825 890 304 a 1 842 552 832 bytes. La serie mide un solo proceso con solicitudes espaciadas. No permite descartar fugas de largo plazo. Corresponde al binario anterior al cambio de checkpoints, identificado por su SHA-256 en la evidencia. Las pruebas CUDA simultáneas compartieron recursos del sistema.

### Repetición de Qwen4 sin la sesión de CPU

A 4096 con F16 y 256 MiB de presupuesto, Qwen4 acertó 10/10 y pasó 8/8 comprobaciones de cambio de clave, desbordamiento, cancelación y recuperación. La copia ocupó 105 555 084 bytes. En el primer ejercicio se restauraron 1536 tokens. El prefill que creó la copia tardó 1616,7 ms y los cuatro siguientes tardaron entre 404,7 y 943,8 ms. Para repetir usar el primer fragmento, --contexts 4096 --occupancies .5 --fixtures retrieval,code --repetitions 5 --max-tokens 192 --profile auto --gpu-layers -1 --prefix-checkpoint-mib 256.

Al repetir Q4_0 a 8192 se obtuvieron 6/6 respuestas exactas, 4/4 comprobaciones adicionales y 51,91 tokens/s de mediana. El máximo de entrada aprobado fue de 6143 tokens. La asignación de contexto en CUDA fue de 275 873 792 bytes con F16, 182 980 352 con Q8_0 y 130 550 272 con Q4_0. El último valor supone una reducción del 52,7 % del buffer de contexto respecto a F16. No representa la reducción del consumo total de VRAM. Q4_0 se repitió con un binario posterior y otra carga del sistema. El resultado no permite atribuir la diferencia de velocidad al formato. El registro inicial de 503 se conserva en la evidencia.

Quedan abiertas la validación de contextos superiores y conversaciones editadas, las herramientas y el razonamiento por familia, el despliegue habitual, la integración real con Studio, la matriz completa de permisos, las interrupciones de publicación de fragmentos y las pruebas prolongadas. El usuario confirmó la conectividad desde macOS. Faltan generación y SSE desde Studio. Los cambios se mantienen locales.

Tras 5127286 las compilaciones Release de CPU y CUDA pasaron 12/12 pruebas CTest cada una. El binario final de CPU completó una nueva comprobación de 61,046 segundos con 12/12 respuestas correctas, cero tokens reutilizados entre claves y salida 0.

## 12 de diciembre de 2026 · Contexto automático · PARTIAL

[Informe y reproducción](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) y [evidencia](docs/architecture/evidence/context-1212.json). Fases 5–7 y 11–13. Auto ya compara la memoria actual con la calibración corta. En Llama CPU la recomendación antes y después con calibración de 16 384 pasó de 16 384 a 131 072. No se identificó la sesión original. Estimaciones para siete familias y 12/12 recuperaciones exactas al 25 % en cuatro configuraciones manuales de Qwen3.5 e Inkling. Se mantienen abiertos los máximos validados, selección conjunta y estabilidad. El estado agregado permanece PARTIAL.

## Consolidación de inferencia del 12 de diciembre de 2026

Server 292eecc y Desktop e9a2869. Fase 7 PARTIAL. Qwen3.5 128000 F16 pasó recuperación distribuida en 15/15 repeticiones, cinco calentamientos y diez controles de error con el binario anterior a la migración de batches. Máximo observado 121578 tokens de entrada. Los binarios nuevos pasaron CTest con la unión aislada y el contrato TLS 28/28 en cada backend. Fase 15 PARTIAL, falta generación desde Studio en macOS. Ver AGENT_HANDOFF.md y docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md.

El 13 de diciembre, 6017114 incorporó la disponibilidad del controlador y reintentos de colocación ante déficit del grafo combinado. Evidencia de partida en [memoria](docs/architecture/evidence/placement-before-1213.json) y [contexto](docs/architecture/evidence/q35-128k-1213.json). Las fases 5 a 8 y 10 siguen PARTIAL.

La [matriz de MTP](docs/architecture/evidence/mtp-1213.json) con 22 capas y 4096 tokens ejecutó las profundidades 0 a 4. La prueba estricta de JSON falló en todas y cambiaron las respuestas es/en con MTP. La validación de ancla, posición, presupuesto y restauración de dos estados usa trazas sintéticas. Fases 8, 9 y 16 PARTIAL.

502241c y c6c87bf. El registro conserva dos ventanas distintas tras calibrar y se verificó una proyección parcial de la cabeza del auxiliar fuera del servidor. Auto F16 completó la extracción corta de las siete familias con 6017114. Persistía un fallo de carga de Inkling a ventana fija. Ver [informe del 13](docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md) para el reajuste y los binarios finales.
