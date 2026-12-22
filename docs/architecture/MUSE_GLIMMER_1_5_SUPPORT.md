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

## Consolidación funcional del 21 de diciembre · PARTIAL

Se conserva el mismo GGUF y SHA-256. Con el binario instalado `ff48286f…`,
`reasoning_history_contract.py` pasa low por SSE reenviando ambos alias iguales,
y medium/high/xhigh por respuesta convencional. Verifica historial aritmético
multivuelta, rechazo de portadores conflictivos y una llamada `synthetic_clock`
con resultado sintético y continuación. No ejecuta herramientas externas ni
guarda razonamiento. Evidencias locales: `out/muse-next-history-low-sse.json`,
`out/muse-next-history-{medium,high,xhigh}.json`. Los niveles se corresponden con
los controles detectados de la plantilla; esto no demuestra una diferencia de
calidad entre niveles.

El banco de JSON Schema usa strings libres, sin enumerar las respuestas en el
esquema, e identificadores públicos distribuidos en el documento. Un held-out
incluye una corrección posterior que debe prevalecer sobre un dato obsoleto.

| Contexto solicitado y asignado | Entrada real | Calentamiento | Muestra fría | Held-out |
|---|---:|---|---|---|
| 4096 | 2048 | PASS | PASS | PASS |
| 8192 | 4096 | PASS | PASS | PASS |
| 16384 | 8192 | PASS | PASS | PASS |
| 32768 | 16384 | PASS | PASS | PASS |

Cada PASS exige JSON exacto y terminación `stop`, además de aritmética coherente
de contadores nativos. Evidencias `out/muse-schema-{4096,8192,16384,32768}-functional-1221.json`.
Son pruebas de calidad con una repetición fría, realizadas mientras compilaba
CUDA: **sus tiempos no son benchmarks**, no promueven el Registry ni certifican
toda la ventana. Continúan la progresión a65536 y superiores, las mediciones
sin carga externa, tuning y clientes reales. No se deduce soporte multimodal.

OpenCode1.19.6 real, overlay V1 generado, perfil temporal y herramientas denegadas:
low/medium/high devuelven `READY`, HTTP200, salida visible y esfuerzos correctos
en el wire. El banco solicitó además xhigh y falla su criterio de cobertura:
el generador V1 ya lo deshabilita porque este SDK omite ese valor. Se conserva
`out/muse-opencode-real-1221.json` y su log de fallo, sin convertir tres casos
correctos en validación de los cuatro. La API nativa xhigh PASS no certifica
xhigh desde ese cliente. V2/macOS no se probaron.

El payload CUDA candidato18, binario
`025d10e5f8a1da759c70dc6383a4c7a296a6e1f72a1c55729ae9a1a7a560a0a7`,
pasa JSON Schema low con Muse a4096 antes y después de reiniciar. PATH limitado
a payload/Windows; inspección del proceso propio comprueba OpenMP y cuBLAS desde
el directorio del paquete. Evidencia `out/final18-cuda-muse-payload-runtime-r2.json`.
Esto no transfiere automáticamente las ventanas de la tabla al candidato18.

## Recursos medidos del candidato18

Con el mismo ejecutable025d10e5…, pesos e47bd96a… y plantilla ea996e9c…,
los barridos a8192/entrada4096 completaron cinco muestras frías más held-out
por candidato. No cambiaron preferencias habituales ni promovieron Registry.
Ver [evidencia de recursos](evidence/muse-resource-1221.json).

- Microbatch128 frente64 conservó41 capas en la comparación inicial quieta:
  prefill439,79 frente253,00t/s, decode8,39 frente8,37 y HTTP18,36 frente25,30s.
  La base repetida cargó40 capas: no permite declarar un óptimo estable de Auto.
- En el siguiente barrido, todos con40 capas, doce hilos de decode midieron
  7,78t/s frente6,93 con ocho, base repetida7,02; batch threads permaneció8.
- F16/Q8/Q4 conservaron el fixture, pero cambiaron la colocación Auto.
  Los buffers KV GPU fueron416/225/121MiB para F16/F16, Q8/Q8 y Q4/Q4.
  No son la memoria total ni certifican equivalencia general de cuantización.
- Colocación Manual32/36/40 conservó el fixture. Sus buffers de pesos,
  contexto y cómputo quedan separados; host mapeado no equivale a RSS pico.

La progresión de capacidad usa F16 y no hereda las cuantizaciones o el perfil
Manual experimentales. Carga de ventana, entrada realmente usada, calidad y
velocidad se registran por separado. La progresión del mismo payload terminó
con cinco muestras frías de entrada16384 en ventanas32768/65536/98304/131072,
y held-out de32768/49152/65536 tokens en las tres mayores. Todos pasan JSON
exacto y `stop`; la reanudación98304 usó28 capas frente27 originales y no
certifica esa configuración exacta para Registry. Mayor entrada real validada
en este banco:65536, no131072. Ver [evidencia y asignaciones](evidence/muse-capacity-1222.json).
