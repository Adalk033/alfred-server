# Checkpoints adaptativos: diseño pendiente de validación

Este documento propone una política; **no está activada ni implementada como
selección automática** en 1.0.16. El presupuesto predeterminado sigue en 0 MiB y
el máximo en 256 MiB. No se guarda KV ni historial privado en disco.

En 1.0.17 se mantienen esos límites y la política explícita. El banco final51c
Qwen3.5 CUDA (`out/runtime117-caps-checkpoint-cuda.json`) vuelve a verificar
captura/restauración, edición, compactación, instrucciones, herramientas y
cambio de credencial/configuración, con costes registrados. No constituye una
comparación completa de amortización ni de presión física: la activación
adaptativa conserva los criterios pendientes de este documento.

La evidencia anterior mide captura, restauración y algunos pares con/sin
checkpoint, pero no demuestra amortización general, resistencia a presión de
memoria ni equivalencia bit a bit. No justifica activar una política global.

## Decisión propuesta

1. Con presupuesto cero, permanecer deshabilitado. Con presupuesto explícito,
   observar costes y reutilizaciones dentro del mismo ámbito de
   credencial/modelo/configuración. Nunca compartir muestras entre ámbitos.
2. Obtener pares comparables de inferencia real, con y sin captura, y calidad
   equivalente. Medir latencia completa además de captura/restauración, coste
   de invalidación y prefill evitado. Un número de tokens coincidentes no basta.
3. Estimar el beneficio acumulado observado: suma de ahorro de latencia en
   reutilizaciones menos capturas, restauraciones y descartes. Mantener por
   separado una incertidumbre derivada de repeticiones; una única mejora no
   autoriza la selección automática. No extrapolar calidad de una fixture corta.
4. Activar únicamente con beneficio positivo reproducible y margen de RAM/VRAM
   verificado bajo las reservas vigentes. La política selecciona dentro del
   presupuesto del usuario; no lo aumenta. Si no hay evidencia suficiente,
   conservar la política explícita actual y declarar el motivo.
5. Suspender y liberar el estado al perder beneficio, bajo presión de memoria,
   cambio de identidad o fallo de restauración. Conservar la recuperación actual
   por prefill completo; nunca realizar reintentos ilimitados.

Los estados propuestos son observación, candidato, activo y suspendido. La
telemetría necesaria contiene costes, contadores, bytes y motivos, sin tokens,
prompts, razonamiento, claves ni identificadores privados del ámbito. No se
persistirían snapshots, secuencias ni punteros. El coste histórico de restaurar
no debe presentarse como una restauración realizada en la petición actual.

## Criterios pendientes antes de implementar la activación

Comparar de forma independiente edición, extensión, compactación, instrucciones,
herramientas, cambios de modelo/credencial/configuración, cancelación, timeout y
presión física de RAM/VRAM. Medir frecuencia de reutilización y amortización con
repeticiones suficientes, incluyendo casos negativos. Revalidar la calidad y el
fallback tras fallos de captura/restauración. Separar equivalencia funcional de
igualdad de logits o tokens, que sigue sin demostrarse de manera general.

Mantener los bancos de coste y estabilidad existentes; 8/24 horas permanecen
`DEFERRED_BY_USER`. Ningún criterio de estabilidad prolongada se cierra con
estas pruebas cortas.
