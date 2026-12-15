# Métricas de inferencia

Las respuestas JSON de `/v1/chat/completions` conservan los campos estándar de OpenAI y añaden `timings`, `alfred.configuration` y `alfred.telemetry`. En SSE estas extensiones aparecen en el chunk final con `finish_reason`, aunque no se solicite `stream_options.include_usage`. Cuando se solicita, el chunk de uso mantiene `choices: []` y los contadores estándar. Un consumidor puede ignorar las extensiones.

Los tiempos usan `std::chrono::steady_clock`. La contabilidad administrativa de `/api/v1/usage` guarda tiempos y configuración, sin prompts, respuestas ni credenciales. No se cuentan caracteres, palabras o chunks para calcular tokens.

| Campo | Delimitación |
|---|---|
| `queue_ms` | Desde admisión del proveedor hasta adquirir la ejecución exclusiva, antes de validar/cargar el modelo. |
| `model_load_ms` administrativo | Tiempo de preparación dedicado a cargar, incluyendo planificación y creación del contexto; cero para un modelo ya cargado. |
| `resource_plan.planning_time_ms` | Planificación previa mediante grafo sin asignación de pesos. |
| `resource_plan.model_load_time_ms` | Carga efectiva de pesos y contexto posterior a la planificación. |
| `tokenize_ms` | Render del template y tokenización de la generación; el conteo previo de presupuesto pertenece a preparación. |
| `prompt_ms` | Desde el inicio del prefill hasta completar su procesamiento, incluyendo invalidación dentro del prefill y un eventual reintento acotado. Excluye el clear previo por cambio de ámbito y la comparación de prefijos; estos sí quedan dentro de `generation_ms`. |
| `predicted_ms` | Después del prefill hasta salir del bucle de generación: sampler, decode posterior, parser incremental y callbacks. |
| `first_token_ms` | Inicio del procesamiento del motor hasta el primer token generado; excluye la tokenización previa y puede incluir razonamiento/control. |
| `first_visible_ms` | Inicio de `generate_chat` hasta el primer callback de contenido con un carácter distinto de espacio ASCII, tabulación o salto de línea. Incluye render y tokenización. Es `null` si no hay contenido visible. |
| `duration_ms` administrativo | Duración de la operación contabilizada, incluyendo preparación/cola y generación. |

`alfred.telemetry` expone los siguientes intervalos también en JSON y SSE: `queue_ms` hasta adquirir ejecución exclusiva; `model_load_ms` incluyendo planificación (cero si ya estaba residente); `resource_planning_ms` de esa carga (cero en caliente, sin repetir la observación histórica); `token_budget_ms` de render/conteo previo; `preparation_ms` desde adquirir ejecución hasta preparar la solicitud; `generation_ms` alrededor de `generate_chat`; `server_latency_ms` desde entrada al proveedor hasta retornar esa generación; `first_visible_from_admission_ms` con el mismo inicio. `resource_plan` es el snapshot del contexto usado. No se suman los intervalos anidados ni se llama a `server_latency_ms` latencia HTTP completa: quedan fuera autenticación previa, serialización y transporte. El timestamp final se captura antes de consultar el snapshot de recursos.

`timings.cached_n` cuenta tokens de prefijo realmente reutilizados. `prefix_candidate_n` cuenta coincidencias tokenizadas antes del umbral y del reprocesamiento del último token. `prefix_attempted_n` es el prefijo que se intenta conservar después de esas políticas. `prefix_cache_status` distingue `empty_state`, `no_common_prefix`, `below_reuse_threshold`, `runtime_rejected`, `prefix_prefill_failed`, `reused` y `not_evaluated`. Puede conservar `reuse_attempted` si la operación se interrumpe antes de concluir. Un candidato positivo no implica ahorro; solo `cached_n` confirma reutilización. `prefix_cache_scope_changed` indica limpieza por cambio de ámbito sin revelar el identificador de la credencial ni del estado.

El primer token se obtiene de los logits del prefill. Se incluye en `predicted_n` y en el intervalo de generación; para N tokens generados puede haber N−1 pasos de decode adicionales. El EOG terminal no se cuenta como token generado. El parser puede liberar contenido al finalizar, por lo que el primer contenido puede llegar después del intervalo `predicted_ms`. La latencia HTTP y el primer byte observable por el cliente deben medirse desde ese cliente.

En un prefill completo, `prompt_n = prompt_tokens - cached_prompt_tokens`; `prompt_per_second = prompt_n * 1000 / prompt_ms`. En cancelación o fallo, `prompt_n` cuenta únicamente batches cuyo `llama_decode` terminó correctamente en el último intento. Un retorno fallido puede haber evaluado parcialmente el batch: entonces es `null`, igual que su tasa. `prompt_n_method` distingue ambos métodos y `prompt_evaluation_complete` indica si se completó todo el prefill. `prompt_eval_work_n` acumula batches confirmados incluyendo intentos descartados; queda `null` si un batch tuvo evaluación parcial indeterminada. No se usa el tamaño tokenizado completo como trabajo medido después de una interrupción. Estos campos no cambian el conteo lógico ni la política de reserva/cuotas.

`predicted_n` coincide con `usage.completion_tokens`; `predicted_per_second = predicted_n * 1000 / predicted_ms`. Un intervalo no disponible o no positivo no produce una tasa inventada. En un fallo con reintento, el contador de prompt describe los tokens finalmente evaluados; el intervalo puede incluir trabajo fallido adicional, por lo que no es un microbenchmark puro del prefill.

El total generado incluye razonamiento, contenido y tokens de control no terminales. `reasoning_tokens` y `visible_tokens` permanecen `null`: volver a tokenizar el texto separado no demuestra cuáles fueron los tokens originalmente generados. `reasoning_content` se separa usando el parser del template, sin afirmar un presupuesto fijo por nivel de esfuerzo.

Trabajo evaluado y estado retenido son medidas distintas. Una cancelación puede confirmar 512 tokens procesados y después limpiar todo el estado: el plan debe publicar `used_context_tokens:0` y `available_context_tokens` igual al contexto por slot. Un cambio de ámbito también sincroniza el snapshot al limpiar, incluso si después falla el render. Un rechazo temprano en el mismo ámbito que conserva la memoria puede seguir mostrando el contexto anterior; no representa trabajo de la solicitud rechazada. Las evidencias anteriores al fix de esta continuación conservan un snapshot obsoleto tras ciertos abortos; sus verificaciones de calidad y conteos procesados siguen siendo resultados independientes.

`resource_plan.estimated_memory` representa buffers proyectados por el grafo. `allocated_memory` procede del contexto real y solo existe después de una carga verificada. Ninguno equivale a RAM residente del proceso ni a memoria global de la GPU. `/api/v1/system/resources` distingue RAM/VRAM total y libre, working set/privados del proceso y pico OS de toda su vida. Las métricas no observables son desconocidas; el pico OS no se presenta como pico por solicitud.

Para comparar configuraciones deben mantenerse el fixture, modelo/hash, sampler efectivo, contexto y presupuesto, registrar calentamientos y fallos y separar éxito de protocolo de evaluación de calidad. Los resultados son artefactos locales, ajenos al contrato del servidor.
## Consumo por clientes externos

El historial `reasoning_content` de entrada atraviesa el mismo render y tokenización que el resto de la conversación. No se cobra su longitud textual si la plantilla lo omite; sí sus tokens efectivos si lo conserva o convierte. La coincidencia de prefijo continúa basada en tokens efectivos dentro del ámbito de credencial. Aceptar el campo no cambia los checkpoints ni su máximo de 256 MiB. Ver el [contrato HTTP](API.md) para el diagnóstico sin contenido de rechazos y la distinción de etapas SSE.

La entrega final 1.0.11 refresca la detección al consultar recursos. Las lecturas VRAM del API anteriores podían conservar el snapshot previo a cargar/descargar; no usarlas como medición física de esas operaciones. Los buffers nativos del runtime y los contadores OS de RAM son fuentes independientes. El refresco consulta el driver y su coste pertenece al endpoint administrativo, no a prefill/decode. Un snapshot no certifica un pico de VRAM.

`usage` cuenta el prompt renderizado y los tokens generados que informa el motor. Se incluye en JSON y en un chunk SSE de agregado cuando el cliente solicita `stream_options.include_usage`. `timings` viaja con JSON y con el chunk de cierre normal. Los clientes pueden calcular sus propias tasas o medir el tiempo de red, por lo que sus cifras pueden diferir de las del motor.

El identificador de chat coincide con `X-Request-ID` y con la fila de contabilidad cuando se registra una ejecución. Los aliases conservan el mismo identificador de modelo en las filas de uso.

Desde 1.0.15, el plan añade tiempos/bytes de captura y restauración de checkpoint
(`prefix_checkpoint_capture_ms/bytes`, `prefix_checkpoint_restore_ms/bytes`) y sus
estados. Los valores se reinician por generación: null y `not_attempted` indican
ausencia de medición. El tiempo incluye operación nativa, asignación y sincronía;
no equivale a una medición aislada de PCIe. Se conserva el límite de 256 MiB,
el default cero y la separación de ámbitos. No se serializa KV ni texto.
Ver [contrato y límites](CALIBRATION_ISOLATION.md).
