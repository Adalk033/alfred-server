# Pendientes y límites de validación

| Prioridad | Estado | Pendiente concreto |
|---|---|---|
| Acordado | DEFERRED | Todo OpenRouter, incluidos adaptador, catálogo, credenciales, mocks, consumo y pruebas reales. Instrucción posterior del usuario; no bloquea el alcance local autorizado. |
| Validación externa | NOT_RUN | Prueba entre dos hosts con TLS confiable: no hay segundo host/proxy/certificado preparado. Procedimiento reproducible en `alfred-server/docs/architecture/CLIENTS.md`; localhost solo prueba local. |
| Validación CLI | RESOLVED | Docker estuvo inicialmente inaccesible; al continuar estaba disponible y se ejecutaron ambos tests con `node:22` existente: suite 123/123 PASS. No se instaló, inició ni descargó Docker/imágenes automáticamente. |
| Portabilidad | NOT_RUN | Builds/pruebas Server Linux/macOS y transporte HF fuera de Windows. No se ofrecen como plataformas verificadas. |
| Calidad autónoma / contexto | PARTIAL | Nexus inicial con política correcta: 2/6 éxitos autónomos a 8K; final 6/6 artefactos válidos tras reanudación a 12K y una reparación asistida. Solo 4/6 últimos estados finished; un unverified y un error backend por contexto durante verificación. Inkling a reserva 128 agota razonamiento antes de HTML (3/3). No prometer finalización autónoma fiable de estas tareas/configuraciones. Evidencia y cronología en `phase11-agent-summary.json` e informe final. |
| Rendimiento | OBSERVED | Tokenización Inkling +0,200 ms en la repetición pareada; decode/prefill no muestran la regresión inicial >20 % tras restaurar LTO. KV reutilizado 0 en ambos híbridos; no prometer aceleración de caché. |
| Comparabilidad | UNAVAILABLE | IQ1_M histórico no está disponible: se prueba IQ1_S con sus hashes reales. No extrapolar resultados entre cuantizaciones o artefactos. |
| Operación | MANUAL | Activar perfil/credenciales de producción y migración al destino elegido son pasos operativos documentados. Se validó una copia aislada real; no se sobrescribió ni activó el perfil original. |

La extensión VS Code conserva el cliente legacy por alcance de esta migración; Desktop y CLI tienen transporte nuevo. El original y los informes previos permanecen disponibles para rollback. No se inició fase 12, publicación, nuevos instaladores, servicios ni Docker del servidor.

Los resultados detallados y cualquier gate de calidad que permanezca abierto se registran en FINAL_REPORT.md; este archivo no convierte un NOT_RUN/SKIP en PASS.

## Estabilización avanzada: prioridades de continuación

| Prioridad | Estado | Pendiente o corrección |
|---|---|---|
| Crítica: corrección | RESOLVED | Revisión releída tras adquirir el slot; publicar capacidades no sobrescribe settings más recientes. Regresión determinista incluida y suites CPU/CUDA pasan. |
| Crítica: exactitud | RESOLVED | Prefill por batches confirmados, parcial desconocido y trabajo de reintentos separado. Cancelación conserva trabajo evaluado y publica cero retenido al limpiar; reproducción HTTP antes/después con ambos modelos. |
| Crítica: trazabilidad | RESOLVED | Trazas de carga, fuentes y lifecycle con getter separado de entrada/estimación; null elimina override. No recomendar sentinelas internos ni valores de un plan rechazado. |
| Crítica: contextos/perfiles | PARTIAL | Fixtures tokenizadas hasta30299 tokens Inkling/118393 Qwen y candidatos por objetivo medidos. Falta registro y selección automática de calibraciones versionadas; Auto/Performance aún pueden coincidir. Elegir la ventana máxima no prueba mayor throughput. |
| Alta: KV híbrida | PARTIAL | La revisión del motor rechaza rollback recurrente sin snapshots. Alfred no guarda checkpoints. Publicar candidatos, intentos, motivo y reutilización real; no afirmar aceleración con cero reutilizado. |
| Alta: FA | PARTIAL | Sin getter público del kernel activo. Mantener unknown; no introducir lectura de estructuras privadas ni parser global de logs para certificarlo. |
| Alta: razonamiento | PARTIAL | llama-common ofrece cierre forzado por presupuesto con tags compatibles. No integrado en Alfred, ni presupuesto nativo garantizado del modelo. Validar antes de exponerlo. |
| Alta: calidad Q8/Q4 | VALIDATED_BOUNDED | A igual contexto, recuperación, thinking cuando existe y generación real de código/JSON/HTML/resumen pasan; Q8/Q4 a16K y Q4 Inkling32K comprobados. No es calidad general ni motivo para hacer Q4 default. |
| Posterior: slots | DEFERRED | Runtime soporta secuencias, pero batching continuo exige cambios de scheduler/seguridad/contabilidad. Mantener cola FIFO y un slot. |
| Externa | BLOCKED | No se dispone de segundo equipo/HTTPS ni UI gráfica compatible preparada. Entregar procedimiento; no instalar proxies ni modificar firewall. |
| Medición | PARTIAL | Disco frío, picos GPU por solicitud y A/B aislado de instrumentación no certificados. Snapshots de dispositivo y pico OS de proceso no se atribuyen a una solicitud. |
| Alta: cierre de proceso | PARTIAL | Consola sobre binario7ee1:12/13 por una salida no limpia, seguida de tres repeticiones13/13. El primer harness no registraba el código; ahora lo añade sin relajar la aserción. Causa no reproducida ni corregida; conservar `server_console-current-final.json` y `server_console-diagnostic-repeat*.json`. |

Consulta auxiliar de solo lectura: repositorio local `H:/Projects/Alfreds/unsloth`, commit `a8dc930f6e4f4c8494d8a25dc62dec229b0f676d`. Se localizaron `studio/backend/core/inference/{llama_cpp.py,llama_server_args.py,chat_template_helpers.py,inference.py}`, `studio/backend/utils/inference/inference_config.py`, `studio/backend/assets/configs/inference_defaults.json` y `studio/INFERENCE_ENGINES.md`. Raíz Apache-2.0; módulos Studio consultados AGPL-3.0-only. No se incorporó su implementación ni se modificó el repositorio. Las decisiones del motor se fundamentan en las APIs de la revisión local de llama.cpp, no en extrapolar defaults ajenos a esta GPU.

## Límite observado en clientes externos

Studio Custom puede convertir un campo de presupuesto vacío en un límite explícito que excede tanto una ventana desconocida como el techo administrativo. La API de Alfred admite reserva automática cuando el campo se omite del JSON. El comportamiento y las variantes reproducibles están registrados en [la auditoría de interoperabilidad](../INTEROPERABILITY.md). La validación de UI y el transporte de Studio son comprobaciones distintas.
