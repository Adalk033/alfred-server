# 27 diciembre · Registry: ejecución medida y recuperación

**PARTIAL.** Continuación de [selección conjunta](CONTINUATION_1222_JOINT_AUTOMATIC_OPTIMIZATION.md).
Las18 fases conservan criterios y negativos; ninguna se cierra con estos bancos.

## Fuentes e implementación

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

## Pendientes verificables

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
