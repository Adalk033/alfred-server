# Baseline y protocolo de comparación

## Baseline 2026-12-03 (antes de cambios de inferencia)

Fuente cruda: `evidence/baseline-inference.json`; harness `scripts/architecture-baseline.mjs`; fixtures y configuración quedan serializados en el resultado. 3 repeticiones de 6 casos por GGUF, contexto 4096, salida máxima 128, seed 1234, temperatura .2, GPU layers 99, batch 512 / microbatch 256. SHA-256 de ambos GGUF en `evidence/model-hashes.json`; no comparar IQ1_S con IQ1_M histórico.

| Modelo | HTTP/SSE completo | Terminación stop | Límite length |
|---|---:|---:|---:|
| Inkling IQ1_S | 18/18 | 14/18 | 4/18 |
| Qwen 9B Q5_K_M | 18/18 | 18/18 | 0/18 |

Inkling agotó presupuesto en contexto largo (3/3) y código (1/3). No es error del transporte ni evidencia de mejora/regresión: es el resultado bajo reserva 128, compartida con razonamiento. Su nivel mínimo de razonamiento no lo desactiva completamente. Las salidas están preservadas, incluyendo fallos.

Estas corridas utilizan el adaptador legacy con prompt de cliente implícito. No compararlas como A/B de rendimiento contra la ruta neutral, cuyo prompt es distinto. El primer request incluye costes iniciales de kernels; siguientes son candidatos a reutilización KV, cuyos tokens reales se registran en `metrics.tokens_reused`. No se presenta esta clasificación aproximada como benchmark puro de caché fría/caliente. Queda pendiente un grupo dirigido con prompt/estado controlado para RNG/KV.

## Criterios fijados antes de la comparativa final

Corrección y seguridad son gates: cero mezcla de credenciales, límites explícitos, cero herramientas ejecutadas por Server, cancelación y protocolo válido. Una regresión reproducible de latencia/throughput mayor de 20% en condiciones equivalentes exige investigación; es umbral de ingeniería, no promesa de mejora. Usar al menos 3 repeticiones, mediana/rango, denominadores iguales y separar carga, tokenización, prefill, decode y HTTP TTFT al primer contenido. Los cambios de protocolo/prompts se reportan como grupos distintos.

Medición RAM mediante API OS de Node: i5-14400F, 16 hilos lógicos, 34112798720 bytes RAM. GPU y driver confirmados con `nvidia-smi`; CIM no disponible en sandbox. Muestreo periódico de picos RAM/VRAM y A/B previo a optimizaciones todavía pendientes; no se inventan picos ni significancia estadística.
