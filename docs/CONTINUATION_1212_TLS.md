# Continuación técnica del 12 de diciembre de 2026

## Línea base y diferencias de Studio

Los cuatro árboles estaban limpios en main. Server 992e46d, Desktop 0264da9, CLI 90ff163 y Unsloth af56588cdc. El checkout reutilizado por ambos backends de Alfred fue 1579b02545274244eb159d204218d8dfab37baf0, llama.cpp 1.1.1. El ejecutable CUDA de q4-http-3-1212.json tiene un digest distinto del instalado en el árbol al inicio. No se han mezclado sus tasas con esta serie.

Se obtuvo v0.1.934-beta desde el origen oficial sin cambiar HEAD. El [diferencial 933 a 934](https://github.com/unslothai/unsloth/compare/v0.1.933-beta...v0.1.934-beta) hasta d42b2e35c3fa45c2b1017ecbe5898c3c81d46c8c comprende 445 archivos. Los cinco commits de studio/backend/core/inference/llama_cpp.py permiten separar las siguientes decisiones de los cambios de entrenamiento, exportación y UI.

| Commit | Hallazgo | Consecuencia para Alfred |
|---|---|---|
| 0def45e0e6 | Profundidad 2 en vez de 3 en Qwen4 con expertos descargados a RAM | El caso original usó otra cuantización y hardware. Medir las cinco opciones. |
| 9de53f3117 | El microbatch debe superar la cola recurrente de profundidad más uno | Reproducible por inspección de llama-memory-recurrent.cpp y llama-batch.cpp. Alfred rechaza los límites inseguros antes de inferir. |
| 88207573e5 | La recuperación de microbatch evita ocultar un fallo de capacidades | Conservar errores específicos y no desactivar Flash Attention por este motivo. |
| 3ceffd8354 | Cambio de reparto de caché MoE en PCIe 3 | No aplicar heurísticas de enlace ni de CPU sin medir transferencias. |
| 50db419654 | Ajuste de caché de prompts para copia de expertos ROCm | No acredita mejora CUDA. |

No se identificó una revisión única del fork instalada por todas las distribuciones de Studio. Las verificaciones de capacidades y etiquetas en su cargador no demuestran la presencia del arreglo en un binario concreto. No se importó Studio ni su código de entrenamiento.

## Mediciones HTTP de Qwen4

Los archivos mtp-native-0.json a mtp-native-4.json de architecture/evidence proceden del mismo ejecutable CUDA. Se ejecutó tests/sustained_decode.py con el primer fragmento de UD-IQ2_XXS, contexto 4096, KV F16, batch 512, microbatch 256, asignación automática, temperatura 0, semilla 1234 y pensamiento desactivado. Cada variante tuvo un calentamiento y tres mediciones de 378 tokens, sin prefijo reutilizado. Las medianas corresponden a una copia de secuencia JSON.

| Profundidad | Prefill t/s | Primer token ms | Decode t/s | HTTP ms |
|---:|---:|---:|---:|---:|
| 0 | 1652.78 | 250.51 | 85.52 | 4693.40 |
| 1 | 1162.11 | 355.73 | 109.28 | 3849.61 |
| 2 | 1152.50 | 359.00 | 126.21 | 3358.18 |
| 3 | 1182.59 | 349.71 | 133.64 | 3195.48 |
| 4 | 1132.48 | 364.92 | 150.27 | 2916.07 |

Las 15 respuestas medidas y cinco calentamientos pasaron la calidad exacta y el control de contadores. La profundidad 4 redujo la mediana total 37,9 % y aumentó el tiempo al primer token 45,7 %. El orden fue fijo. Esta carga es muy predecible y no mide equivalencia estocástica, conversación multivuelta ni rendimiento sostenido en prosa. El valor predeterminado sigue en cero.

## Contrato DFlash2

Los dos archivos proceden de [MTP en la revisión inmutable de Qwen4](https://huggingface.co/unsloth/Qwen4-35B-A3B-GGUF/tree/3260a77d6f04ad2a5b227b1915b6a1d148140fad/MTP). Se verificaron tamaño y SHA-256 antes de publicar los auxiliares bajo out/dflash2 junto con DFLASH_NOTICE y DFLASH_LICENSE. El aviso atribuye la conversión a RadixArk/Qwen4-35B-A3B-Dflash2, revisión 162f0a55c9d0649a91eaf7d4514df15f6c5c95c8 bajo Apache 2.0. El catálogo de conversación no se modificó.

La [corrección del fork para Qwen4](https://github.com/unslothai/llama.cpp/pull/544) importa para estos auxiliares. El grafo fijado entrega hc_stream_mean antes de build_ple. La sonda experimental mueve la captura de las capas solicitadas a attn_mix.cur después de PLE. El cambio se genera solo en la carpeta de compilación. La selección en llama-common usa los estados intermedios h_nextn, las posiciones del bloque y el límite entrenado. Hay que preservar los tokens de anclaje y el rollback del verificador. No es seguro compartir directamente el checkpoint convencional con el estado del auxiliar. Para integrar en producción falta comprobar las capas y la representación por pareja de modelos, dimensionar los buffers del segundo modelo, verificar cancelación y recuperación, medir aceptación en prosa y asegurar aislamiento del estado.

| Sonda CUDA, profundidad 2 | Aceptadas / propuestas | Decode t/s | Tokens solicitados / producidos |
|---|---:|---:|---:|
| Original Q4_K_M | 64 / 70 | 29.662 | 96 / 99 |
| Original Q8_0 | 65 / 68 | 30.554 | 96 / 99 |
| Después de PLE Q4_K_M | 66 / 66 | 30.887 | 96 / 99 |
| Después de PLE Q8_0 | 66 / 66 | 30.816 | 96 / 99 |

Una ejecución por combinación con 12 capas del objetivo en GPU, 99 solicitadas para el auxiliar y secuencia numérica en español. El ejemplo upstream speculative-simple comprueba el tope después de un bloque y usa una comparación estricta mayor que. Los cuatro resultados superan el presupuesto. La sonda mide contadores y marca within_output_budget como falso. Ninguno acredita conformidad de la API ni una mejora general. No comparar directamente con los tokens/s HTTP anteriores. Archivos dflash-*.json y mixed-*.json. Para reproducir compilar alfred_spec_probe y alfred_dflash_probe y pasar a tests/mtp_probe.py las opciones --binary, --gguf, --dflash2, --layers 12 --tokens 96 --depth 2 y --output bajo out. Los logs de esa herramienta contienen rutas y no deben publicarse.

## Calibración y calidad

El registro conserva hasta 64 mediciones por modelo y prioriza retirar identidades obsoletas. Auto compara latencia mediana del servidor en el ejercicio corto y desempata por decode. Performance conserva decode como objetivo. El resultado influye sobre el contexto automático, sin seleccionar drafters ni cambiar la configuración manual. calibration-latency.json verifica el ciclo en Llama 3.2 CPU. Quedan pendientes la comparación controlada de varios candidatos, perfiles por tarea y calibraciones de siete modelos.

mtp-functional-2.json cubre límites de uno y dos tokens, sampling, razonamiento, stop, cancelación y SSE Unicode posterior. Los campos grammar y response_format no se admiten en este endpoint y se rechazaron con HTTP 400. No equivalen a un ensayo de generación restringida. La validación previa de Harmony continúa vigente sin aislar la causa interna del antiguo fallo del parser.

## Transporte y Desktop

Server 1cad1f7, Desktop 56e79cc. CPU y CUDA superaron 12/12 CTest cada uno. El contrato con Llama 3.2 completó 17 comprobaciones por backend, incluido SSE. Una segunda tanda sin modelo completó 23 por backend, con solapamiento entre ambas. Incluye rechazo de origen, SAN y cadena, puerto ocupado, apagado, persistencia y reinicio local. No se probaron clientes físicos, rotación con conexiones abiertas, certificados fuera de vigencia, TLS 1.0/1.1, replay real ni carga prolongada. La configuración del contexto fija TLS 1.3 en ambos límites y early data a cero. dumpbin /dependents no encontró DLL de OpenSSL en los dos ejecutables. Los hashes están en native-builds.json.

En /health sobre loopback con 20 conexiones nuevas por protocolo y una solicitud adicional por conexión, HTTP midió 0,442 ms de mediana total nueva y 0,140 ms reutilizada. HTTPS midió 4,283 y 0,144 ms. La conexión TCP con negociación TLS midió 3,861 ms. La biblioteca 3.0.11 indicada en health-tls.json es la del cliente Python. No hubo inferencia en esta microprueba. No estima el coste en LAN, Caddy o una sesión de generación.

Desktop compiló en Release sin restauración ni descarga de PDFium. Sus siete contratos unitarios existentes pasaron. No se verificó visualmente el panel. La administración de la política requiere reinicio y conexión directa local. La emisión y renovación se realizan fuera de Desktop. Faltan el inventario de interfaces, la lectura de vigencia y huella en UI y la rotación en caliente. Ver [operación y rollback](private-network/README.md) y [dependencias](../THIRD_PARTY_NOTICES.md). No se sustituyó la instalación habitual.

## Corrección posterior de la sonda y comprobación de herramientas

La comparación anterior corresponde al commit 100cee9. La sonda experimental posterior corrige dos límites en su copia de compilación del driver. Detiene el bucle al alcanzar el presupuesto y evita iniciar un borrador cuando queda un único token, ya que llama-common interpreta n_max igual a cero como ausencia de recorte. Con el mismo objetivo y profundidad 2, Q4_K_M produjo exactamente 96 tokens a 31,189 t/s y Q8_0 produjo 96 a 30,249 t/s. La prueba adicional Q4_K_M produjo 97 de 97 solicitados. En cada caso se aceptaron 64 propuestas de 64. Ver bounded-Q4_K_M.json, bounded-Q8_0.json y odd-Q4_K_M.json. Son resultados de una sola secuencia por combinación. El driver original sigue disponible para reproducir el exceso.

La ejecución adicional mtp-tools-4.json probó la API de Alfred con profundidad 4 y --functional. Produjo una única llamada válida a la función sintética local_clock, sin ejecutarla. Pasaron las comprobaciones de límites, stop, pensamiento, muestreo, cancelación y SSE Unicode posterior. No demuestra equivalencia de logits ni habilita automáticamente MTP.
