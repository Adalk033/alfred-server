# Unsloth 935 → 939 · auditoría dirigida

20 diciembre 2026. Estado **PARTIAL**. Se examina el diff de fuentes, no solo las
notas de release. No se copia código AGPL de Studio a Alfred.

## Identidad y entorno

- Base935: `d199f17f0726e43e6d13a9ca5d0a3f5a09fa619c`.
- Tag939: `f1476d3006c1bb3caec020d714f5791ddf34e58b`, comprobado con
  `git ls-remote` contra GitHub y fetch explícito del tag oficial.
- Clon aislado: `out/dependencies/unsloth-0.1.935`; su HEAD sigue en935. El remoto
  `origin` de ese clon apunta al checkout habitual, por lo que un primer fetch
  por origin no encontró939. Se obtuvo desde la URL oficial sin cambiar el
  checkout habitual ni el HEAD del clon experimental.
- La conexión GitHub funciona desde la ejecución fuera del sandbox. El rechazo
  DNS dentro del sandbox no demuestra una caída de GitHub ni un defecto de Alfred.

## Hallazgos concretos

| Commit / componente | Comportamiento observado en el diff | Aplicabilidad |
|---|---|---|
|`7372911e25bb994de56fb32a221ae834cffd67d6`, Studio|Habilita keep-alive CUDA en Windows solo para una GPU y pesos totalmente offloaded; respeta variable del usuario y lo desactiva si amplía el conjunto de GPU. Añade un opt-in separado para desactivar EcoQoS del proceso hijo.|Depende del fork y de `GGML_CUDA_KEEPALIVE`; no existe ese consumidor en el pin7b923e6. La API Windows de potencia es de proceso, pero no se activa ni se atribuye causalidad sin A/B. No equivale a fijar frecuencias o potencia del driver.|
|`776b5784588aec5b5192b429161bf12f1b1e112c`, Studio|Detecta marcadores de compactación QSA, reducción MoE y causalidad Inkling en libllama. El resultado final del commit conserva ubatch512 en Qwen4: sus pruebas rechazaron el aumento por pérdidas de decode. No activa los pins de Qwen4 cuando los pesos derraman a host.|Los marcadores `LLAMA_QSA_COMPACT_ALLFIT`, `GGML_CUDA_MOE_REDUCE_INPLACE` y `LLAMA_INKLING_BANDED_CAUSAL_SEQS` no están en las fuentes del pin. No elevar globalmente microbatch ni prometer recuperación del Qwen4 híbrido de este host.|
|`5a11b01be082b406fddf352446c5817c07028ee1`, Studio|Revierte el caché fijo de expertos de2048MiB a opt-in: una política observada en un host con poca RAM había perjudicado otros equipos.|Alfred no usa ese caché de llama-server. Es una evidencia negativa contra adoptar un Low Memory universal sin pruebas propias, no una explicación demostrada de la regresión Alfred.|
|`cad8e29d4e2b487739ded7a90c5a67e1d05e220e`, Studio|Excepción para ubatch1024 en Qwen4 UD-Q4_K_XL derramado, GPU10GB/PCIe3.|Pesos y hardware distintos de nuestro IQ2_XXS/RTX5070; solo candidato experimental, sin transferencia de cifras.|
|`284b1227a4688323135ef4288702d7f9e50e4246` y `ddace6e7d03d5b625900d546cc35cc27f028a111`, Studio|Contabiliza consumo del escritorio en Windows y conserva contexto/F16 cuando no alcanza el presupuesto del caché de expertos.|Conservar reservas y preferencias explícitas; no importar heurísticas de un fork como contrato nativo de Alfred.|

El diff de `studio/backend/core/inference/llama_cpp.py` contiene5771 líneas
añadidas/395 eliminadas; no todas son inferencia relevante para este backend.
Las rutas de drafter/MTP/DFlash2 permanecen **DEFERRED_BY_USER**. No se confunden
con mejoras de generación convencional.

## Separación upstream/fork/Studio

La PR del fork [keep-alive610](https://github.com/unslothai/llama.cpp/pull/610) y
la [compactación QSA684](https://github.com/unslothai/llama.cpp/pull/684) son
referencias diferentes del pin de producción. El estado y el comportamiento de
una PR pueden cambiar; el consumidor Studio939 se identifica por SHA arriba.
No se ha compilado/promovido el fork ni se ha cambiado el pin de Alfred.

En upstream1579→7b923e6 se identifican cambios Qwen4 concretos: row lists QSA
`d521ac526c4ab4e6669b1ef66a8903282e026e21`, colocación de la norma HC
`60322a5cc` y convolución PLE `d820375bd`. Son candidatos para aislamiento nativo,
no causas demostradas por inspección. A/B final16/final17 se registra por separado.

## Pendientes

Medir frecuencias y huecos de envío correlacionados con prefill/decode; no usar
utilización NVML como tráfico PCIe. Reproducción nativa, aislamiento dirigido y
corrección causal siguen pendientes. No se añade un keep-alive ni se cambia el
microbatch de producción por analogía con Studio.

Fuentes: [release939](https://github.com/unslothai/unsloth/releases/tag/v0.1.939-beta),
[diff oficial](https://github.com/unslothai/unsloth/compare/v0.1.935-beta...v0.1.939-beta)
y commits inspeccionados en el clon aislado. La documentación935 sigue vigente
para el alcance anterior; esta revisión no la sustituye íntegramente.

## Conversión funcional de hallazgos · 22 diciembre

Server19 incorpora la hipótesis de microbatch como prioridad de búsqueda opt-in,
no como valor universal: arquitectura Inkling2_loop prioriza256, las otras128.
No copia implementación Studio ni habilita marcadores ausentes del pin. El
preview privado deduplica colocaciones efectivas y mantiene reservas; el Registry
exige cinco muestras frías y held-out por candidato. Un objetivo explícito separa
prefill, decode, latencia y memoria en vez de adoptar una configuración por nombre.

En el nuevo binario1879fc2/897ab549…, Inkling produce cinco registros de calidad
exacta y selecciona256/12/8 para prefill:855,87→1491,57t/s dentro de su cohorte.
Muse evidencia el caso negativo:256 mejora prefill pero pierde decode y mueve
pesos a RAM. Menor memoria selecciona64. Es evidencia propia y acotada de Alfred,
no una transferencia de porcentajes ni de heurísticas del fork.
[Resultados, identidades y límites](evidence/joint-optimization-1222.json).

La telemetría disponible corresponde a toda la ejecución, incluidas carga y
planificación. No atribuye frecuencias o utilización exclusivamente a decode ni
permite afirmar que un keep-alive mejore Qwen4 híbrido. No se modificaron políticas
globales del controlador; keep-alive, EcoQoS y caché de expertos siguen sin promover.
