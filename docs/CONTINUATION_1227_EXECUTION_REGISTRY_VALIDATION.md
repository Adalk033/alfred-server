# 27 diciembre · Registry: ejecución medida y recuperación

**PARTIAL.** Continuación de [selección conjunta](CONTINUATION_1222_JOINT_AUTOMATIC_OPTIMIZATION.md).
Las18 fases conservan criterios y negativos; ninguna se cierra con estos bancos.

## Resultado consolidado vigente

**Native compilado:** fc3b27611abb3df37008b6c32bdacc2242fa0d10cc893a34557aa627f3d379e4.
**Exportador y bancos posteriores:**4406987afb00b8571fb0537701f730b92a05a79e356cb004616732e591098021.
El segundo commit no es la fuente compilada del ejecutable. El exportador Python
no forma parte de estos payloads; su hash se registra en las pruebas del cliente.
Pin llama.cpp1.2.0 completo7b923e60af99239b876f33c192b736623ab573cf, sin cambios.

| Alcance | Resultado nuevo real |
|---|---|
|CPU/CUDA |CTest17/17 cada uno; manifiestos41/46 archivos PASS |
|Payloads finales |JSON/inferencia/reinicio PASS; OpenMP app-local, cuBLAS/cuBLAS Lt app-local en CUDA |
|Registry Qwen |4 calibraciones, cinco muestras con prefijo frío y held-out cada una; presión512MiB/1GiB,6 respuestas dirigidas adicionales PASS |
|Fallback y caché |256→64→256 bajo1GiB, contexto8192/F16 conservados; hash del documento persistido idéntico bajo fallback |
|Muse8192 |low SSE y medium/high/xhigh convencional,24 generaciones PASS; aliases/historial, herramientas sintéticas y Schema |
|Muse32768 |5 cargas/JSON/descargas PASS, sin elevación; sin crear calibraciones; no alta ocupación |
|Registry herramientas |Auto con microbatch opt-in:5 muestras+held-out, argumentos y continuación exactos, selección y recarga tras reinicio PASS |
|OpenCode instalado |Control A/B estático demuestra temperatura omitida sin capability; exportador corregido, inferencia real low/medium/high a temperatura0 PASS y SSE DONE observado |
|Hermes instalado |CLI/gateway real,2 turnos/reanudación/aliases PASS a32768; fuente3158e0779add50282a6fa69e16e4eb2a26a9a623 limpia; gateway39s; Windows elevado=false |
|Desktop14 |9 contratos HTTP reales PASS; QA visual BLOCKED, no se sustituye por contratos |
|Upgrade/rollback |19→20→19→20 CPU, misma base/key temporales, registros preservados, objetivo reconocido reutilizado y trabajo interrumpido recuperado PASS |
|LiteRT |Prototipo de negociación/mailbox aislado,11 contratos simulados PASS; sin biblioteca/modelo real/backend producción |

[Entrega, hashes, pruebas y negativos](architecture/evidence/release120-delivery-1227.json),
[Muse](architecture/evidence/muse-functional120-1227.json),
[herramientas Registry](architecture/evidence/registry-tool-roundtrip120-1227.json),
[clientes reales](architecture/evidence/client-integration120-1227.json),
[presión512](architecture/evidence/registry-execution120r2-pressure512-1227.json) y
[presión1024](architecture/evidence/registry-execution120r2-pressure1024-1227.json).
Los raw y logs quedan en out con hashes públicos, sin publicar claves, perfiles,
razonamiento ni snapshots KV.

### Medición nueva: candidatas Qwen fc3b276

Mismos shards, contexto8192, F16, b512, hilos8/8, tarea/fixture/presupuesto512.
Cinco muestras y held-out por candidata. Cambia también la colocación Auto;
estas cifras comparan configuraciones conjuntas, no una causa aislada.

|Microbatch|Prefill mediano t/s|Decode mediano t/s|Latencia mediana ms|Pesos device lógicos bytes|
|---:|---:|---:|---:|---:|
|64|535,02|64,27|5475,51|9164145536|
|128|740,90|63,10|4121,64|8976515968|
|256|1138,33|63,75|2857,71|8976515968|

Prompt throughput selecciona256 entre estas tres candidatas, no un óptimo global.
Bajo1GiB propio aplica64 configurado: pesos device8976515968→8084251520 bytes,
host13922488320→14814752768, restaurándose ambos al liberar. KV device275873792
bytes se conserva; cómputo284115328→115031168 cambia con microbatch. No es una
medida de RAM residente/pico físico ni suma de capacidades intercambiables.
NVML global42,57–59,69°C, SM277–2730MHz, memoria14001MHz. No clocks fijados,
porcentajes exclusivos de decode, tráfico PCIe ni FA activa demostrada.

La recuperación del banco512 observa una planificación385,80ms con0 fits/1
measure y cache hit, frente a7085,38ms/2fits/2measures de la base y17993,97ms/
5fits/7measures del fallback. Son observaciones únicas por estado, no medianas
de carga ni mejora causal certificada. El banco de herramientas revalida la
ejecución después de reiniciar pero no logra cache hit: conserva
invalid_or_incompatible_metadata. Revisar invalidaciones/revisiones y costes;
persistencia de Registry correcta no cierra Plan Cache.

### Negativos conservados y límites

La secuencia inicial termina **COMPLETE_WITH_FAILURES:11 PASS/3 FAIL**. No se
reescribe como PASS después de los seguimientos. Hay cinco intentos negativos
versionados por hash en la entrega:

- Herramientas/performance:503 antes de warmup. Ese perfil solicita GPU completa;
  el seguimiento usa Auto híbrido a igual8192/F16 y presupuesto, sin atribuir una
  respuesta fallida al modelo ni fingir validación de performance.
- Herramientas/Auto r2:calibración aceptada, banco exige evidencia aplicada con
  todos los campos fijados y falla. R3 opta explícitamente microbatch Auto y pasa.
- OpenCode legacy:high correcto, low no muestra respuesta visible exacta aunque
  upstream200/exit0/sin eventos error. No se guardó texto; causa no aislada.
  El fixture exact-v2 y temperatura0 son otra cohorte, no prueba de reparar ese
  fallo por sí solos. La capacidad de temperatura sí se comprueba A/B en wire.
- Hermes inicial:503 al cargar32768 antes de gateway/inferencia. Sonda posterior,
  CLI posterior y5 recargas pasan; causa inicial no aislada, no se borra.
- Hermes r2:deadline90s del gateway,0 llamadas al modelo. R3, con stdout sin
  buffering y diagnóstico acotado de frames, llega en39s y completa ambos turnos.
  No demuestra que la instrumentación corrija el arranque ni estabilidad general.

No se modificó Hermes/Unsloth ni configuraciones habituales. No procesos de
fixtures vivos, no pausas Wallpaper propias. Sin descargas/push/instalación.
Los instaladores se generaron mediante installer.ps1 sin argumentos en clones
aislados; el flujo habitual del usuario sigue siendo **installer.ps1 sin flags**.

**Distribución:**estos dos builds aislados tienen ALFRED_TLS_ROOT vacío y TLS
nativo no habilitado; cifrado Windows con BCrypt. Solo certifican HTTP loopback.
No recomendar como reemplazo de una instalación HTTPS sin habilitar y validar
su distribución TLS. No se tocaron certificados, firewall o confianza del host.
CPU setup SHA066864cb3f29573ebb3e905b4b8cf9353bf7d58d74052a7da56fa63f493a8453;
CUDA setup SHA220eb1c9c10e86c11dd3e54528e518a9cfe0f2dadf097ad8fd8d967a60d82844.

Instaladores de validación, generados sin ejecutarlos:
[CPU](../out/registry120r2-source/out/installers/20261227-203957-c9768d/Alfred-Server-v1.0.20-win-x64-cpu-setup.exe) y
[CUDA sm120a](../out/registry120r2-source/out/installers/20261227-210545-720a15/Alfred-Server-v1.0.20-win-x64-cuda-sm120a-setup.exe).

## Estado de las18 fases y siguiente prioridad

|Fase|Estado|Criterio que sigue abierto|
|---|---|---|
|1 Auditoría|PARTIAL|Mantener identidades/condiciones y auditorías independientes al cambiar componentes |
|2 Split GGUF|PARTIAL|Más importación/gestión de shards y casos de recuperación |
|3 Compatibilidad|PARTIAL|Otras arquitecturas/variantes; no visión/video sin validación |
|4 Ciclo de vida|PARTIAL|503 inicial no aislado; presión/cambios de modelo más amplios |
|5 Registry|PARTIAL|Más tareas/ocupaciones/recursos; no generalizar fixtures dirigidos |
|6 Selección|PARTIAL|Selección conjunta de contexto/FA/offload/colocación y dimensiones restantes |
|7 Contexto|PARTIAL|Alta ocupación96/128K de este ejecutable; datos19 no se transfieren |
|8 Prefix caching|PARTIAL|Compactación, prompts compartidos, amortización y aislamiento ampliado |
|9 Razonamiento|PARTIAL|Más modelos/clientes y variantes; V1xhigh continúa deshabilitado |
|10 Memoria|PARTIAL|Low Memory global y residencia/picos físicos CPU/GPU reproducibles |
|11 Diagnóstico|PARTIAL|FA efectiva y trazas por fase, sin extrapolar diagnósticos históricos |
|12 Catálogo Desktop|PARTIAL|QA visual/gestión de modelos real pendiente |
|13 Diagnostics Desktop|PARTIAL|Validación visual bloqueada por helper de ventana |
|14 Permisos|PARTIAL|Más usuarios/hosts; pruebas nuevas sin elevación no certifican todos los ACL |
|15 Acceso privado|PARTIAL|Distribución HTTPS nativa del candidato y segundo host |
|16 Benchmarks|PARTIAL|Más tareas y contextos; clocks/carga externa y Pareto más amplios |
|17 Estabilidad/interoperabilidad|PARTIAL|Arranque Hermes variable, herramientas de clientes, macOS/V2;8/24h aplazadas |
|18 Entrega|PARTIAL|Candidatos loopback verificados; no cierre global ni instalación automática |

Prioridad siguiente:resolver configuración TLS dentro de installer.ps1 para una
entrega HTTPS verificable sin flags extra; medir invalidaciones/coste Plan Cache,
ampliar selección conjunta/alta ocupación y Low Memory sin relajar reservas ni
Manual. Seguir los restantes criterios históricos de MASTER_PROGRESS. Mantener
MTP/DFlash2/especulación y8/24h DEFERRED_BY_USER, checkpoints0/cap256MiB.

## Histórico: fuentes e implementación anteriores

Se conserva la [brecha19](architecture/evidence/registry-execution-gap119-1223.json):
los escalares iguales no demostraban igual colocación. Ya difería la recarga base;
no atribuir toda diferencia a presión. Fuente20 inicial
`6b5d6e469648750eae75617accc1e85fa11bd5b734c64ab2439ffd8a62369309`:
contrato estático completo, fingerprints en cinco frías y held-out, reproducción
acotada mediante no_alloc/reservas vigentes, fallback numérico solo en campos
automáticos y verificación posterior a asignar. Registros antiguos preservados
sin promoción esquema7. Manual, contexto, op_offload y reservas se mantienen.

CPU/CUDA17/17 y manifiestos PASS sobre6b5. CUDA iniciado el23 quedó interrumpido;
se reanudó el27 sobre la misma fuente limpia. Logs/estado anterior conservados.
Pin limpio llama.cpp1.2.0 `7b923e60af99239b876f33c192b736623ab573cf`.
CPU SHA `e966d7f44bc1f9342968e55cfa59e5530e56c1593e4e3e088d6434cb6b75ccee`;
CUDA SHA `95d012cb6757c76afdd3445e7cf0c62217a306e8fd895e3eec0e022a7808f6e9`.

Hallazgo posterior: last_run anunciaba esquema6 y registro final esquema7.
`fc3b27611abb3df37008b6c32bdacc2242fa0d10cc893a34557aa627f3d379e4` unifica
constante de trabajo/registro/elegibilidad; bancos comprueban igualdad.
**Las medidas6b5 no certifican ese segundo ejecutable.** Nuevo checkout
out/registry120r2-source, directorios CPU/CUDA nuevos; flujos literales installer.ps1
sin argumentos, defaults internos locales CPU/offline. No instalar.

## Primera fuente20: VALIDATED_SCOPED

Qwen4 existente, ambos shards verificados antes de CUDA. Perfil temporal,
contexto8192, F16/F16, b512, hilos8/8, presupuesto512. Calibración administrativa
explícita; conversaciones normales no calibran. Sin herramientas arbitrarias/KV
privado, sin cerrar cargas externas ni fijar frecuencias.

| Presión propia |Calibraciones5frías+held-out|Base|Presión|Recuperación|
|---|---:|---|---|---|
|512MiB|1|ejecución medida exacta|fallback identificado|ejecución medida exacta|
|1024MiB|3|microbatch256 medido|microbatch64 configurado realmente aplicado|256 medido|

Seis respuestas dirigidas adicionales PASS calidad/protocolo. Comparación Python
y execution_verification coinciden en los seis casos. Ningún drift se etiqueta
measured_calibration. Base reproduce placement medido; recuperación reutiliza la
entrada medida revalidada. Fallback no pisa su namespace persistente. Reservas
tocadas/sincronizadas y liberadas en finally, monitores propios cerrados.
[512MiB](architecture/evidence/registry-execution120-pressure512-1227.json),
[1024MiB](architecture/evidence/registry-execution120-pressure1024-1227.json).
Reproducible con tests/registry_execution_evidence.py; observador completo con
efectivos/buffers/patrones/split/checkpointbudget, tres contratos PASS.

| Banco/objetivo |Prefill mediano t/s|Decode mediano t/s|Latencia mediana ms|
|---|---:|---:|---:|
|512MiB/low_memory|785,12|51,29|4015,71|
|1024MiB/prompt_throughput|758,32|51,93|4154,77|

Son observaciones de calibración **antes** de reservar presión. Cambian objetivo
y candidatos; no comparación causal entre filas ni con19. Segundo banco: pesos
lógicos device7279920000→6238757760→7279920000 bytes, host15619084288→16660246528
→15619084288. Cambia también cómputo con microbatch. No son picos físicos WDDM
ni RAM residente; no sumar dominios. FA activa unknown. NVML global1587 muestras,
41,8–60,55°C, SM285–2730MHz, memoria14001MHz; no decode exclusivo.

Muse existente e47bd96abd79f277b86a73869b8cdcd29236b8a3a292940aff608cf5ea921339:
6b5 pasa low SSE, ambos aliases, razonamiento nativo no vacío, herramientas
sintéticas sin ejecutar, continuación, JSON Schema convencional y logs privados.
Los24 casos Muse19, contextos hasta124518 entradas y clientes reales19 conservan
sus identidades; no se transfieren a20.

## Desktop y bloqueo externo

Desktop14 QA visual sigue BLOCKED. También cua_repl/listWindows/getApp falla en
window328982 con rutas de propietario anunciado/actual idénticas. Refresco y un
reintento: mismo error.0 capturas/inputs, ninguna validación visual. Sesión aislada
out/registry120-visual114-cua.json cerrada; cerrar Desktop dejó Server sano antes
de detenerlo. Backend CPU sin inferencias, sin tocar perfil habitual.

Se siguió [Computer Use](C:/Users/adal_/.codex/plugins/cache/openai-bundled/computer-use/26.1218.51550/skills/computer-use/SKILL.md)
y guidance: “Refresh the app/window selection and retry once; report the exact
error if recovery fails.” Es un fallo de enlace de ventana, sin solicitud de
permisos ni cambio de seguridad global; no se usa un helper propio para eludirlo.

Se probó después la variante documentada Sky get_window({id}), sin app opcional.
La selección de la ventana525586 **sí funciona**. get_window_state vuelve a
rechazar propietario con rutas idénticas, incluso tras refrescar/reseleccionar.
Esto localiza el bloqueo restante en observación/validación, no en la selección
por ID.0 capturas/inputs; sesión cerrada y ninguna ventana Alfred residual.
[Evidencia ID-only](architecture/evidence/visual-desktop114-idonly-1227.json).

## Histórico de actualización21:15 y pendientes de ese momento

Actualización21:15: segunda fuente fc3b276 CPU/CUDA17/17, manifiestos y payloads
CPU/Llama y CUDA/Muse con JSON/reinicio PASS. CPU SHA80ce16055ac79afe6ce22ccf1e5abb2764bd833719c0282278b7214c59861134;
CUDA SHA63063c2b304cd510b3f104d50e392f01f1095d6998cf76ab421efddf39eddf22.
Presión512 completa PASS con job/record7 y hash del documento persistido idéntico
bajo fallback. [Segunda fuente512](architecture/evidence/registry-execution120r2-pressure512-1227.json).
Los demás bancos siguen en la secuencia serial; no atribuirles resultados antes
de terminar. Las compilaciones aisladas llevan ALFRED_TLS_ROOT vacío: TLS nativo
no está habilitado; cifrado Windows usa BCrypt. Estos payloads solo validan HTTP
loopback, no sustituyen una entrega HTTPS certificada ni la prueba del segundo host.

- Finalizar CPU/CUDA fc3b276: CTest, manifiestos, DLL app-local, inferencia/reinicio.
- Repetir presión512/1024 con igualdad job/record, Muse4 esfuerzos, clientes,
  rollback y Registry tool_roundtrip cinco frías+held-out. Conservar rechazos.
- Plan Cache medido, selección de dimensiones restantes, contextos ocupados del
  ejecutable final, Low Memory global, prefix caching, checkpoints adaptativos y
  FA observada PARTIAL. No óptimo global ni promoción de resultados históricos.
- Desktop visual, segundo host y variantes de clientes pendientes. Model Manager,
  seguridad/TLS y todos los criterios históricos siguen en MASTER_PROGRESS.
- LiteRT conserva auditoría/prototipo aislado; sin .litertlm compatible local,
  inferencia real BLOCKED, sin backend producción ni descargas.

MTP/DFlash2/especulación y estabilidad8/24h DEFERRED_BY_USER. Checkpoints0/cap256MiB.
Sin push, instalaciones, descargas, cambios globales CUDA/controlador/red/firewall,
credenciales ni certificados habituales. Ninguna pausa propia Wallpaper a restaurar.
