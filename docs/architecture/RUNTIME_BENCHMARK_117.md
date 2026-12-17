# A/B del runtime · evidencia de la compilación2fdfd3a

Compara Server1.0.16/llama1579 con la primera compilación117/llama7b923e6. La fuente final de capacidades51c43e9 tiene sus propias regresiones; estos tiempos permanecen vinculados a2fdfd3a. No se importan al Registry ni se declaran mediciones del binario final.

Cinco medidas frías por modelo, calentamiento y held-out. Mismos GGUF, seeds, entradas y parámetros solicitados por pareja. RAM/VRAM disponibles, relojes y estado térmico pueden variar; no se bloquearon relojes ni se alteró CUDA global. Los buffers nativos se separan de RSS/picos físicos.

| Modelo | Contexto / ocupación objetivo | Prefill mediano antes→después (tok/s) | Decode mediano antes→después (tok/s) | Pesos por dispositivo | Comparabilidad |
|---|---|---|---|---|---|
|llama|4096 / 50%|6619.53→6506.61|181.91→178.66|iguales|mismos denominadores|
|qwen35|32768 / 12.5%|3021.88→2968.09|80.30→77.22|iguales; cómputo distinto|mismos denominadores|
|gptoss|4096 / 50%|443.56→464.89|61.37→43.47|distintos|different completion_tokens|
|inkling|32768 / 12.5%|848.68→879.46|87.63→95.38|iguales|mismos denominadores|
|qwen4|32768 / 12.5%|481.88→510.40|62.88→45.11|distintos|mismos denominadores|
|gemma|32768 / 12.5%|6347.82→6328.33|118.56→114.73|iguales|mismos denominadores|
|mistral|32768 / 12.5%|3377.69→3368.40|103.58→105.59|iguales|mismos denominadores|

Los cambios de colocación en Auto se clasifican como configuraciones completas. En Qwen4 cambió la fracción de expertos residente; en GPT-OSS cambió también la longitud generada. La memoria libre inicial difiere entre procesos. No se atribuye la diferencia a un único kernel, parámetro o a Alfred.

## Control Manual

Colocación explícita para eliminar el ajuste automático: cinco solicitudes frías por pareja más calentamiento. Es otra fixture corta, sin held-out de ese punto; no es una recomendación de número de capas. Se verifica calidad exacta y terminación normal.

| Modelo | Capas GPU explícitas | Decode antes→después (tok/s) | Cambio | Pesos iguales |
|---|---|---|---|---|
|gptoss|16|42.82→41.28|-3.61%|True|
|qwen4|12|17.66→12.90|-26.96%|True|

**Regresión observada en Qwen4 híbrido:** la caída permanece con la misma distribución de pesos, entradas, recursos y36 tokens generados. Los cambios de Auto no explican toda la diferencia. El modelo conserva calidad en esta fixture; no se declara equivalencia de rendimiento. Se conservan baseline16 e instaladores, y se requiere investigación de scheduling, CPU/GPU y cambios QSA/conv/norm del runtime. No se cambia silenciosamente un default para ocultarlo.

GPT-OSS Manual usa75 tokens en todas las muestras, cero prefijo y los mismos buffers. La caída aproximada3,6% es menor que en Auto y no certifica rendimiento universal. Inkling Auto32K mejora8,84% decode con pesos iguales y un pequeño cambio de cómputo; Llama/Qwen3.5/Mistral/Gemma muestran diferencias menores y específicas. Qwen3.5 en la repetición32K cambia -3,84% decode; los rangos se solapan.

## Contexto largo y tareas

Qwen3.5 asignó98304 con Q8 K/V y microbatch64: calentamiento, cinco medidas y held-out correcto; ocupación medida94,973%, reserva512 y cero prefijo. Medianas2035,96tok/s prefill,56,82tok/s decode y45896,26ms TTFT. Buffers GPU: pesos5867603968, contexto/estado1766195200, cómputo424676224bytes; host699269120 y16780576bytes de cómputo. Son buffers, no RSS ni picos de VRAM atribuibles a la solicitud.

Llama code8192/75% e instrucciones32768/25% pasan cinco medidas y held-out. Son extracción/análisis sintéticos; no certifican programación o razonamiento general ni la calidad de todas las tareas en96K. La fixture larga de recuperación no certifica por sí sola toda una ventana. No se promueven estas sondas al Registry.

Los intentos cortos iniciales de Inkling/Qwen4/Gemma/Mistral e instrucciones no alcanzaron la resolución de ocupación del generador antes de inferir. Se conservan ERROR separados y se repiten con ventana32768, sin bajar calidad ni tolerancia. El punto Qwen3.5 inicial4K tiene cinco medidas correctas pero ERROR de resolución al construir su held-out; no se considera completo. La repetición32K conserva la tolerancia y pasa. Los siete modelos pasan las parejas elegidas y sus held-out.

El ejecutable final51c pasa además un held-out independiente96K (`out/runtime117-final-qwen35-96k-heldout.json`). Es una sola sonda nueva; no convierte las cinco repeticiones2f en mediciones del binario final.

## Carga y planificación

Los artefactos `out/runtime117-load-{llama,inkling,qwen4}-{old,new}.json` separan el GET frío no_alloc del POST de carga con plan revalidado y registran recursos después de descargar. No se presenta un hit caliente como planificación fría ni se afirma liberar toda la VRAM global del dispositivo. El SO mantiene caché de archivos; no se certifica disco frío.

Detalle y rangos: [resumen JSON](evidence/runtime117-benchmark-summary.json). Los artefactos de out conservan identidades, hashes, distribuciones, entradas sintéticas por hash, cinco muestras, errores y held-out.
