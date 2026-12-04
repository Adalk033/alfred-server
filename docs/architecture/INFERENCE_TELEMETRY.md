# Métricas de inferencia

Las respuestas JSON de `/v1/chat/completions` conservan los campos estándar de OpenAI y añaden `timings` y `alfred.configuration`. En SSE estas extensiones aparecen en el chunk final con `finish_reason`, aunque no se solicite `stream_options.include_usage`. Cuando se solicita, el chunk de uso mantiene `choices: []` y los contadores estándar. Un consumidor puede ignorar las extensiones.

Los tiempos usan `std::chrono::steady_clock`. La contabilidad administrativa de `/api/v1/usage` guarda tiempos y configuración, sin prompts, respuestas ni credenciales. No se cuentan caracteres, palabras o chunks para calcular tokens.

| Campo | Delimitación |
|---|---|
| `queue_ms` | Desde admisión del proveedor hasta adquirir la ejecución exclusiva, antes de validar/cargar el modelo. |
| `model_load_ms` administrativo | Tiempo de preparación dedicado a cargar, incluyendo planificación y creación del contexto; cero para un modelo ya cargado. |
| `resource_plan.planning_time_ms` | Planificación previa mediante grafo sin asignación de pesos. |
| `resource_plan.model_load_time_ms` | Carga efectiva de pesos y contexto posterior a la planificación. |
| `tokenize_ms` | Render del template y tokenización de la generación; el conteo previo de presupuesto pertenece a preparación. |
| `prompt_ms` | Desde el inicio del prefill hasta completar su procesamiento, incluyendo invalidación y un eventual reintento acotado. |
| `predicted_ms` | Después del prefill hasta salir del bucle de generación: sampler, decode posterior, parser incremental y callbacks. |
| `first_token_ms` | Inicio del procesamiento del motor hasta el primer token generado; excluye la tokenización previa y puede incluir razonamiento/control. |
| `first_visible_ms` | Inicio de `generate_chat` hasta el primer callback de contenido con un carácter distinto de espacio ASCII, tabulación o salto de línea. Incluye render y tokenización. Es `null` si no hay contenido visible. |
| `duration_ms` administrativo | Duración de la operación contabilizada, incluyendo preparación/cola y generación. |

El primer token se obtiene de los logits del prefill. Se incluye en `predicted_n` y en el intervalo de generación; para N tokens generados puede haber N−1 pasos de decode adicionales. El EOG terminal no se cuenta como token generado. El parser puede liberar contenido al finalizar, por lo que el primer contenido puede llegar después del intervalo `predicted_ms`. La latencia HTTP y el primer byte observable por el cliente deben medirse desde ese cliente.

`prompt_n = prompt_tokens - cached_prompt_tokens`; `prompt_per_second = prompt_n * 1000 / prompt_ms`. `predicted_n` coincide con `usage.completion_tokens`; `predicted_per_second = predicted_n * 1000 / predicted_ms`. Un intervalo no disponible o no positivo no produce una tasa inventada. En un fallo con reintento, el contador de prompt describe los tokens finalmente evaluados; el intervalo puede incluir trabajo fallido adicional, por lo que no es un microbenchmark puro del prefill.

El total generado incluye razonamiento, contenido y tokens de control no terminales. `reasoning_tokens` y `visible_tokens` permanecen `null`: volver a tokenizar el texto separado no demuestra cuáles fueron los tokens originalmente generados. `reasoning_content` se separa usando el parser del template, sin afirmar un presupuesto fijo por nivel de esfuerzo.

`resource_plan.estimated_memory` representa buffers proyectados por el grafo. `allocated_memory` procede del contexto real y solo existe después de una carga verificada. Ninguno equivale a RAM residente del proceso ni a memoria global de la GPU. `/api/v1/system/resources` distingue RAM/VRAM total y libre, working set/privados del proceso y pico OS de toda su vida. Las métricas no observables son desconocidas; el pico OS no se presenta como pico por solicitud.

Para comparar configuraciones deben mantenerse el fixture, modelo/hash, sampler efectivo, contexto y presupuesto, registrar calentamientos y fallos y separar éxito de protocolo de evaluación de calidad. Los resultados son artefactos locales, ajenos al contrato del servidor.
