# Continuación20dic · acceso, Muse y recuperación Qwen4

Estado general **PARTIAL**. Complementa el
[histórico consolidado](CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md)
sin copiarlo ni sustituir los criterios originales de18 fases. Un agente; sin
push, instalación automática, descarga de modelos ni cambios globales.

## Muse: ajuste autorizado en el perfil real

Tras autorización explícita, PATCH administrativo/CAS solo a Muse: revisión1→2,
`load_profile=auto`, `n_gpu_layers=-1`, `n_ctx=4096`. Se comprobó igualdad de los
demás valores configurados. Globales, otros modelos, claves y pesos intactos.
La credencial existente se utilizó en memoria, sin publicarla ni modificarla.

Carga real verificada a4096/microbatch256. La carga propia se liberó de memoria
durante las sondas Qwen4 y se recargó al terminar; Muse quedó disponible en el
Server habitual. Desktop conserva su selección de chat: pulsar «Usar como LLM»
para Muse. Evidencia: `out/muse-auto-applied-20261220-164518.json`.
Ver [soporte y límites](architecture/MUSE_GLIMMER_1_5_SUPPORT.md).

El fallo Desktop se reprodujo con Manual99 heredado y se resolvió con Auto sin
reducir contexto ni microbatch. No cambiar globalmente Manual ni ocultar
preferencias explícitas para evitar un rechazo de memoria.

## Nuevas mediciones de identidades finales Qwen4

Manual12 capas, contexto4096, batch512, microbatch64, KV F16, seed1234,
temperatura0, sin especulación ni prefijo compartido. Warmup y cinco medidas
frías por ejecutable; mismo harness/prompt,483 tokens de entrada y36 de salida,
calidad exacta/stop5 de5 por serie. Pesos y KV iguales por dispositivo; cómputo
CUDA difiere ligeramente entre runtimes.

| Ejecutable | OpenMP efectivo | Decode mediano tokens/s | Rango | Variación vs16 |
|---|---|---:|---|---:|
|Final16 `ecb32d35…`, llama1579|Sí|17,6146|17,5317–17,6979|Referencia|
|Final17 `bde33dfc…`, llama7b923|No|11,6403|10,3326–12,1617|−33,9169%|
|Instalado por usuario `ff48286f…`, llama7b923|Sí|16,4118|15,3778–17,3575|−6,8287%|

[Evidencia nueva](architecture/evidence/qwen4-recovery1220.json): SHA completos,
revisiones embebidas y comprobaciones. No transferir el−26,96% de la compilación
intermedia2f al final51c ni declarar recuperación completa. Falta un A/B de la
misma fuente cambiando solo OpenMP; el instalado difiere del final51c. Frecuencias,
temperatura y carga externa no se controlaron. Sin atribución causal a un kernel.

Shards existentes: primero
`a3279790ac5ed52479275f9d7877f473f98261620541184d51a46d4414e2cc3b`, segundo
`419b93856e79a6f2338160d98d3b6b75042c57786af92c3010405b7b808dc4b4`.
El banco recalcula el primer hash al terminar; se calculó también el segundo.

Negativos conservados: primer `long_context_consolidation` no generó muestras
por resolución de ocupación (`out/recovery1220-qwen4-final16.json`, ERROR);
la carga sí pasó. Se repitió el control histórico con otro banco sin relajar
criterios. El held-out independiente, orden17→16, obtuvo protocolo PASS/stop pero
**FAIL de formato JSON en ambos**. No promoción Registry ni calidad general.
Las sondas503 anteriores a la reparación siguen históricas; no se demuestra que
todos esos errores tuvieran la misma causa.

## Implementación y profiling

IMPLEMENTED: CMake rechaza fallback CPU serial silencioso en Windows/MSVC si se
solicitó OpenMP pero ggml lo deshabilitó. Serial explícito sigue permitido.
`installer.ps1` incorpora la comprobación sin comandos extra al usuario ni cambio
del pin. VALIDATED en árboles nuevos: pérdida simulada rechazada, OpenMP efectivo
aceptado y serial explícito aceptado. No se creó un binario nuevo por esta guardia
ni se certifica como optimización de decode.

Nsight Systems2026.5.2 obtuvo traza CUDA/NVTX real, con muestreo CPU y cambios de
contexto deshabilitados, **sin contadores privilegiados ni cambios de permisos**.
Se extrajeron resúmenes de API CUDA, kernels y tiempos de copias. Evidencia:
`out/qwen-nsys-1797807375334769200/trace.nsys-rep` y CSV. Incluye inicio, carga e
inferencia sintética corta; sus porcentajes globales no aíslan decode. No usar
utilización NVML como tráfico PCIe. El bloqueo histórico de contadores Nsight
Compute permanece separado.

## Auditorías y pruebas

[Unsloth939](architecture/UNSLOTH_0_1_939_REVIEW.md): SHA completo y diff935→939
inspeccionados en clon aislado, condiciones de keep-alive/QSA/microbatch/experts
separadas por fork/Studio/upstream. Variables ausentes del pin no se activan por
analogía; sin copia AGPL.

[LiteRT](architecture/LITERT_RUNTIME_FEASIBILITY.md): tag0.21.0 verificado,
separado del acelerador NVIDIA nightly. E2B/E4B no se descartan por la restricción
del26B/TensorRT RTX, pero no hay `.litertlm` local. PoC BLOCKED por recurso
compatible ausente bajo la prohibición de descargar pesos. No se anuncia backend.

CTest CUDA **16/16 PASS**, Release, fixtures registrados en
`cmake-build-server-cuda`. Su ejecutable coincide por SHA con el instalado
`ff48286f…`. La guardia CMake posterior se validó por configuración, no como
nuevo binario. CPU16/16 y regresión ACL original/corregida mantienen identidades
anteriores propias.

## Continuidad

Prioridades: A/B OpenMP aislado y reproducción nativa; traza por prefill/decode;
held-out; herramientas/SSE/niveles Muse; selección conjunta/Low Memory opt-in
medido; Registry; amortización/checkpoints y FA observada; clientes/Desktop y
criterios originales. No se declaran completas esas áreas. Checkpoints default0/
cap256MiB. MTP, DFlash2, especulación y8/24h **DEFERRED_BY_USER**. Sin nuevas
versiones, instaladores ni instalaciones en este bloque.
