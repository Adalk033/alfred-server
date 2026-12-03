# Contrato HTTP de inferencia (v1)

Subconjunto de Chat Completions; referencias upstream consultadas el 2026-12-03: [crear chat completion](https://developers.openai.com/api/reference/resources/chat/subresources/completions/methods/create), [streaming](https://developers.openai.com/api/reference/resources/chat/subresources/completions/streaming-events/). No implica implementar toda la API OpenAI.

## Rutas implementadas

| Método / ruta | Resultado |
|---|---|
| GET `/health` | Liveness público, sin rutas ni recursos privados. |
| GET `/ready` | Listener y servicio inicializados; no requiere un modelo cargado. Autenticado. |
| GET `/v1/models` | Modelos registrados utilizables. Metadatos públicos, sin paths internos. |
| GET `/v1/models/{model}` | ID completo, incluyendo barras; `local/qwen…` puede ir como segmentos normales o URL-encoded. Se resuelve en registro, nunca como path. |
| POST `/v1/chat/completions` | JSON o SSE compatible con SDK oficial. |

No hay `/v1/completions`, embeddings, Responses, audio ni imágenes nuevos. No existían en el backend inventariado.

## Peticiones

`model` y `messages` son obligatorios. Texto UTF-8, hasta 2048 mensajes / 4 MiB por body. Roles user/system/assistant/tool; developer se normaliza explícitamente a system para templates GGUF. Content string; assistant puede usar null si incluye tool_calls. Modalidades, content arrays y parámetros desconocidos se rechazan (400). Todas las respuestas tool deben correlacionarse una sola vez con llamadas anteriores.

Sampling: `temperature` [0,2], `top_p` [0,1], seed entero [0,2147483647], stop string o hasta 4 strings no vacíos. `top_k` [0,100000], `min_p` [0,1], `repeat_penalty` [0,10] y `repeat_last_n` [-1,131072] son extensiones locales. Seed es best effort; 0 es válido. `max_completion_tokens` positivo con límite del servidor; alias `max_tokens`. Enviar ambos es error, incluso si coinciden. `n` solo admite 1.

Ausente o null en parámetros opcionales escoge default; cero se conserva en campos cuyo rango lo permite. `max_*` cero se rechaza. Defaults no son modificados por requests. Contexto: prompt renderizado + reserva deben caber en contexto efectivo; no se recorta historial silenciosamente. El presupuesto incluye razonamiento/control del modelo, además de contenido visible.

Tools: hasta 128 funciones con nombre válido, descripción y schema objeto. `tool_choice`: auto/none/required o función nombrada; `parallel_tool_calls` booleano. El soporte se valida contra el template real del GGUF. Strict JSON Schema y `response_format` se rechazan; no se promete salida JSON estricta por prompting. Server solo genera y valida llamadas, nunca ejecuta herramientas. Deltas de tool_calls se emiten como lote al finalizar, con índice/ID/nombre/argumentos JSON serializados.

## Respuestas y streaming

JSON estándar: ID, object, created (Unix UTC), model, choices[0].message/finish_reason/logprobs, usage. Finish stop, length o tool_calls. `reasoning_content` es extensión opcional separada de content. Usage usa tokenizer efectivo: prompt lógico incluyendo template y tokens especiales; completion incluye razonamiento y control generados, excluyendo EOG terminal. Cached tokens indica trabajo de prefill realmente reutilizado.

SSE `text/event-stream`: frames `data: {json}\n\n`, delta inicial de role, deltas de content, llamadas y finish_reason; final `data: [DONE]` solo al completar con éxito. `stream_options.include_usage=true` añade usage null en chunks normales y chunk final choices=[] con conteo agregado. Una desconexión cancela ejecución al siguiente punto comprobable (entre batches/tokens en GPU). Error después de cabeceras: frame con error JSON, sin `[DONE]`; no se inventa una finalización exitosa.

Errores `{error:{message,type,code,param}}`. HTTP 400 parámetros/contexto, 401 credencial, 403 permisos, 404 modelo/ruta, 413 tamaño, 429 saturación, 503 carga/backend, 504 timeout, 500 fallo de generación. Error no revela paths, prompts ni stack traces. `X-Request-ID` para chat.

## Seguridad de transición

En fase 3 el target provisional escucha exclusivamente loopback con Bearer aleatorio leído de `ALFRED_BOOTSTRAP_TOKEN`; nunca X-Alfred-Token ni token por argumentos. Este bootstrap transitorio se reemplaza en fase 4 por claves persistentes con scopes. No configurar ni exponer un listener remoto con este mecanismo temporal.
