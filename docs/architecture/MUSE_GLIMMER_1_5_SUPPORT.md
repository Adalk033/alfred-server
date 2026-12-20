# Muse Glimmer 1.5 · validación inicial de texto

20 diciembre 2026. Estado **PARTIAL**. Archivo existente
`Muse-Glimmer-1.5-30B-UD-IQ2_XXS.gguf`, 10.740.580.128 bytes,
SHA-256 `e47bd96abd79f277b86a73869b8cdcd29236b8a3a292940aff608cf5ea921339`.
No se descargaron pesos ni proyector durante esta comprobación.

Server CUDA instalado por el usuario, SHA-256
`ff48286fc1ff61dbb25b21a7ed3ffbc4edf295f6fd20562d743d16579dca7efe`.
La prueba usa ese ejecutable con base/configuración temporal y puerto loopback;
no modifica el perfil habitual. Token administrativo deshabilitado confirmado.

## VALIDATED en esta sonda

- Archivo legible y hash calculado; registro por Alfred con arquitectura
  `muse-glimmer` y plantilla utilizable.
- Carga CUDA/Auto, contexto solicitado y asignado 8192, asignación verificada.
- Inferencia real con `reasoning_effort=low`: recuperación del resultado de
  17 + 25 en JSON exactamente `{"answer":42}`, fin `stop`, razonamiento presente
  en su canal separado. 174 tokens de entrada y 67 de salida, sin prefijo cacheado.
- Descarga del modelo por API y cierre del proceso temporal.

Una única muestra: prefill 124,51 tokens/s; decode 9,57 tokens/s; primer token
1,399 s, primer contenido visible 7,890 s. Son tiempos de este smoke y esta
colocación, no un benchmark repetido, un óptimo ni evidencia promocionable al
Registry. No compararlos con otros modelos/binarios sin controles equivalentes.

## Límites

La inspección de plantilla detecta low/medium/high/xhigh; esta prueba solo genera
con low. No hay interruptor independiente de thinking detectado: no anunciar
razonamiento off. Herramientas, SSE, historial, cancelación, reinicio, restantes
niveles, contextos mayores y ocupación alta siguen pendientes. No se anuncian
visión, vídeo, soporte integral ni recuperación de rendimiento de Qwen4.

Evidencia local con hashes, planes y tiempos:
`out/muse-check-1797806232961872200/report.json`. Los logs son exploratorios
locales y no se publican indiscriminadamente.

## Acceso Windows

El usuario informa haber aplicado la reparación de ACL a 29 objetos, con backup
`out/data-acl-20261220-162502.json`, e instalado un nuevo Server generado con
`installer.ps1`. La sonda actual demuestra acceso y generación de Muse sin token
administrativo en un perfil aislado. No inspecciona ni altera la base habitual.

## Fallo desde Desktop: configuración heredada, reproducción controlada

Tras el smoke, el usuario reporta HTTP503 al cargar desde Desktop. Lectura
limitada de configuración y preferencias: `server.json` tiene contexto4096,
GPU layers99, microbatch256 y no declara `load_profile`. `overlay_file` preserva
ese formato antiguo como Manual. Muse no tiene overrides (`resources={}`), por
lo que hereda ese perfil. Desktop envía el POST `/load` sin cambiar los recursos.

Reproducción con el mismo Server instalado, pesos, contexto4096, batch512,
microbatch256, KV F16 y perfiles temporales, ejecutados en serie:

- Manual/GPU99: HTTP503 `model_load_failed`. El plan devuelve `does_not_fit`:
  supera la memoria disponible o la reserva. No es un fallo nuevo de permisos.
- Auto/GPU automático: carga PASS; asigna38 capas y mantiene contexto4096 y
  microbatch256. Generación low JSON exacto `{"answer":42}` y fin `stop` PASS.

La evidencia está en
`out/muse-desktop-compare-1797806444056261300/report.json`, con ambos resultados.
38 capas es la asignación de esa ejecución y recursos libres, no una recomendación
fija. En esa reproducción no se cambiaron preferencias habituales ni se redujo contexto o calidad.
La solución de configuración propuesta es habilitar Auto y colocación automática
solo para Muse, conservando las demás preferencias; requiere una edición explícita
del usuario. No cambiar globalmente el contrato Manual para ocultar el rechazo.

Posteriormente el usuario autorizó el ajuste solo a Muse: API/CAS revisión1→2,
Auto/capas−1/contexto4096. Los demás valores configurados no cambiaron; carga
real verificada con microbatch256 intacto. Muse quedó recargado al terminar
las sondas Qwen4. Evidencia: `out/muse-auto-applied-20261220-164518.json`.
Sin cambios a la selección de chat Desktop ni a los recursos globales.
