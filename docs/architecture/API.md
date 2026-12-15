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

Sampling: `temperature` [0,2], `top_p` [0,1], seed entero [0,2147483647], stop string o hasta 4 strings no vacíos. `top_k` [0,100000], `min_p` [0,1], `repeat_penalty` [0.5,2] y `repeat_last_n` [-1,131072] son extensiones locales. Seed es best effort; 0 es válido. `max_completion_tokens` positivo con límite del servidor; alias `max_tokens`. Enviar ambos es error, incluso si coinciden. `n` solo admite 1.

Al omitir el presupuesto o enviar un único alias con valor null, Alfred reserva el menor valor entre el default del modelo, el límite administrativo y el espacio restante tras tokenizar la conversación con su plantilla y herramientas. Los valores explícitos deben ser enteros positivos. Si exceden el límite administrativo, Alfred devuelve `output_limit_exceeded`. Si no caben junto al prompt renderizado, devuelve `context_length_exceeded` e identifica el alias enviado. Cuando el prompt agota la ventana, el error señala `messages`. El presupuesto incluye razonamiento, control y contenido visible. Las cuotas se aplican a la reserva resultante.

El catálogo devuelve un `id` público y `display_name`. Los registros migrados de Desktop conservan su ID anterior como alias y comparten identidad de ACL, contabilidad e historial. El contexto de secuencia verificado aparece en `context_length` y `meta.n_ctx` mientras la asignación está vigente. El contexto nativo aparece por separado en `alfred.metadata.native_context_length`. La extensión `alfred` contiene los controles declarados y los verificados durante la carga.

Tools: hasta 128 funciones con nombre válido, descripción y schema objeto. `tool_choice`: auto/none/required o función nombrada; `parallel_tool_calls` booleano. El soporte se valida contra el template real del GGUF. `tools.function.strict=true` se rechaza. `response_format` permite json_object y un subconjunto acotado de JSON Schema estricto con plantilla nativa compatible, sin streaming, tools ni stops personalizados; no se admiten gramáticas arbitrarias. Server solo genera y valida llamadas, nunca ejecuta herramientas. Deltas de tool_calls se emiten como lote al finalizar, con índice/ID/nombre/argumentos JSON serializados.

## Respuestas y streaming

Desde 1.0.11, `messages[].reasoning_content` admite string (hasta 1 MiB UTF-8), vacío o null exclusivamente en mensajes assistant. Se conserva separado de content y se entrega al adaptador nativo de llama.cpp. La plantilla decide si conservarlo, convertirlo (por ejemplo a Harmony) u omitirlo según el turno. No se añaden delimitadores manuales. El conteo de entrada, la reserva de cuotas y la identidad de prefijo usan el resultado renderizado, incluidas herramientas y razonamiento cuando la plantilla los incorpora. El fallback de texto omite este campo. Las demás propiedades desconocidas siguen rechazándose.

Los rechazos de inferencia generan `request_rejected` en el logger rotativo existente. Campos cerrados: request_id, timestamp Unix UTC, endpoint, method, http_status, code, param, stage, duration_ms y, tras autorización y resolución, credential_id público y modelo canónico. No se registra el texto de excepciones ni cuerpos, mensajes, resultados, razonamiento o cabeceras. Nombres ajenos al schema aparecen como `<unknown>`; identificadores están acotados y JSON escapa controles. `body_validation`, `preparation` y `generation` ocurren antes de iniciar SSE; `sse_generation` distingue errores posteriores a sus cabeceras. La duración SSE empieza al preparar el proveedor de contenido y no es latencia HTTP completa. Estos logs no son una nueva API ni modifican el estado HTTP, el cuerpo de error o la liquidación de cuotas. El rechazo de autenticación del middleware conserva su auditoría previa.

`GET /api/v1/system/status` requiere system:read y añade `source_revision`, el commit presente al configurar CMake. En un archivo de fuentes sin Git puede ser `unknown`. Compilar un checkout modificado no lo convierte en un commit limpio; conservar siempre SHA-256 y manifiesto de compilación. `version` sigue devolviendo solamente la versión semántica.

JSON estándar: ID, object, created (Unix UTC), model, choices[0].message/finish_reason/logprobs, usage. Finish stop, length o tool_calls. `reasoning_content` es extensión opcional separada de content. Usage usa tokenizer efectivo: prompt lógico incluyendo template y tokens especiales; completion incluye razonamiento y control generados, excluyendo EOG terminal. Cached tokens indica trabajo de prefill realmente reutilizado.

SSE `text/event-stream`: frames `data: {json}\n\n`, delta inicial de role, deltas de content, llamadas y finish_reason; final `data: [DONE]` solo al completar con éxito. `stream_options.include_usage=true` añade usage null en chunks normales y chunk final choices=[] con conteo agregado. Una desconexión cancela ejecución al siguiente punto comprobable (entre batches/tokens en GPU). Error después de cabeceras: frame con error JSON, sin `[DONE]`; no se inventa una finalización exitosa.

Errores `{error:{message,type,code,param}}`. HTTP 400 parámetros/contexto, 401 credencial, 403 permisos, 404 modelo/ruta, 413 tamaño, 429 saturación, 503 carga/backend, 504 timeout, 500 fallo de generación. Error no revela paths, prompts ni stack traces. `X-Request-ID` para chat.

## Claves y administración (fase 4)

Bearer obligatorio en todas las rutas salvo liveness. El bootstrap temporal de fase 3 fue retirado; `ALFRED_BOOTSTRAP_TOKEN` no autoriza solicitudes. `alfred-server keys bootstrap --data-dir <directorio-absoluto-privado>` crea la primera credencial únicamente si nunca hubo claves. Devuelve secreto una vez: capturar el JSON en memoria y guardarlo mediante el almacén del SO, sin archivos de texto ni logs. Después usar la API con `keys:manage`.

| Método / ruta | Scope |
|---|---|
| GET `/api/v1/session` | Clave válida; devuelve sus propios grants e ID. |
| POST / GET `/api/v1/keys` | keys:manage; crear/listar. Solo POST devuelve secreto nuevo. |
| GET `/api/v1/keys/{id}` | keys:manage; metadatos sin secreto/verificador. |
| POST `/api/v1/keys/{id}/rotate` | keys:manage; devuelve nueva clave, revoca anterior atómicamente. |
| POST `/api/v1/keys/{id}/revoke` | keys:manage; revocación idempotente. |

Crear clave: name (1–128, sin controles), scopes explícitos, allowed_models opcional (`["*"]` significa modelos locales; o IDs exactos), expires_at Unix UTC (0 sin expiración), rpm (default 60), concurrency (default 2) y tokens_per_day (0 sin límite diario). Los dos últimos se aplican en fase 9. Scopes válidos: inference:execute, models:read/download/delete/manage, system:read/manage, keys:manage, usage:read. No hay grants remotos durante la postergación de OpenRouter. GET modelos requiere models:read; inferir requiere inference:execute y permiso al modelo. La lista y recuperación ocultan modelos no autorizados; inferencia denegada devuelve 403 antes de cargar.

Revocación/expiración se aplican en la admisión de nuevas solicitudes. Solicitudes ya admitidas (incluidas en cola) pueden concluir; rotación no agrega periodo de gracia. Una clave no afecta al resto. Se limita RPM por clave incluso en administración; la DB conserva ventanas al reiniciar. CSPRNG BCrypt y SHA-256 del token completo de 256 bits, comparación constante del verificador. No se guardan secretos recuperables. Directorio con DACL protegida (owner/system) en Windows; 0700 en otros sistemas, OpenSSL requerido allí para criptografía. SQLite transaccional/WAL separado de conversaciones. Auditoría guarda IDs, eventos, grants denegados y timestamps; nunca prompt/respuesta/secretos.

Bind solo loopback. Acceso remoto requiere terminador TLS confiable en la misma máquina y certificados validados por cliente; listener interno permanece loopback. No se confía en X-Forwarded-* ni se habilita CORS. No se ha ejecutado prueba remota entre dos hosts. Body máximo 4 MiB y profundidad JSON 64. El backend legacy conserva su propio token de sesión durante la transición; no sirve como bypass del target Server.

## Extensiones para clientes oficiales

El objeto `alfred` en cada modelo público incluye capacidades, defaults de sampling y `configured_resources` (contexto, batch, microbatch y capas GPU). No revela paths ni secretos; `seed:null` significa selección aleatoria del motor. Estos valores son configuración, no una garantía de memoria disponible.

`POST /api/v1/tokenize` requiere `inference:execute` y permiso al modelo. Valida el mismo cuerpo de chat y cuenta con su template/tokenizer exactos. Solo funciona si ese modelo ya está cargado y el motor está libre: en caso contrario devuelve `available:false`, sin cargar, encolar ni generar. Si está disponible devuelve `prompt_tokens`, `context_tokens` y `output_reserve`. No sustituye la reserva de cuotas de inferencia.

Cambiar los settings de un modelo invalida el conteo previo y la consulta de plan hasta recargar su revisión: tokenize devuelve `available:false` y plan devuelve 409 mientras el contexto residente corresponda a una revisión anterior.

Desktop usa este conteo en el borrador. CLI puede limitar el techo efectivo de salida al espacio restante, conservando todos los mensajes y defaults del servidor; informa ambos valores en sus métricas. La consulta previa cuenta para RPM y no genera consumo de tokens.

`POST /api/v1/models/estimate` requiere `system:read`; admite un `model_id` permitido o `model_size_bytes` positivo acotado y `n_ctx` opcional. Con solo tamaño devuelve evaluación desconocida, pesos serializados y ninguna recomendación: no conoce KV ni estados recurrentes. Con identidad requiere además `models:manage` y usa el planificador de grafo real; el contexto opcional no se persiste. `GET /api/v1/models/{admin_id}/plan` requiere ambos scopes y ACL del modelo, y consulta la configuración registrada. Un modelo descargado devuelve estimación con asignación nula; uno cargado devuelve asignación verificada. Ambos endpoints rechazan con 409 una estimación incompatible con el modelo que ya ocupa memoria o el motor ocupado. No descargan automáticamente modelos.

`GET /api/v1/system/settings` requiere `system:read`; `PATCH` requiere `system:manage` y exactamente `model_idle_timeout_seconds` entero 0–86400. Política persistente, default 0 (desactivada). Descargar por inactividad usa lock no bloqueante y nunca interrumpe generación.

`alfred.profile` publica recomendaciones por familia/variante con fuente y revisión. `alfred.metadata.discovered_controls` distingue controles detectados antes de cargar de soporte verificado por el runtime. Después de cargar, `alfred.capabilities.controls` informa tipo, valores/rango, default, restricciones, procedencia y necesidad de recarga. Las extensiones `enable_thinking`, `reasoning_effort` y sus aliases en `chat_template_kwargs` se validan contra el template del modelo; controles incompatibles o aliases contradictorios devuelven 400. Presencia/frecuencia son parámetros del sampler, independientes del razonamiento. La configuración efectiva por solicitud se entrega en `alfred.configuration`, sin mutar preferencias persistentes. Véase [configuración por modelo](MODEL_CONFIGURATIONS.md).

`PATCH /api/v1/models/{admin_id}/settings` también guarda `enable_thinking` o `reasoning_effort` cuando el template los admite. `null` elimina esa preferencia y restaura el default del servidor. Las capacidades públicas publican `default`, `default_source` y `server_default`, conservando por separado el default nativo del template cuando puede detectarse. El override por solicitud conserva prioridad y no cambia la preferencia guardada. Los controles persistidos se validan sin cargar pesos y vuelven a comprobarse contra las capacidades reales al inferir.

Los recursos aceptan perfiles `manual`, `auto`, `performance` y `long_context`. Contexto cero y capas GPU −1 requieren un perfil automático; los valores explícitos positivos se conservan. El plan distingue contexto nativo, solicitado, estimado y asignado, y separa memoria proyectada de buffers reales. Véase [planificación](RESOURCE_PLANNER.md). Los intervalos y estadísticas JSON/SSE están definidos en [telemetría](INFERENCE_TELEMETRY.md).

La guía de clientes y prueba remota reproducible está en [CLIENTS.md](CLIENTS.md). Los endpoints privados de conversaciones/configuración de personalidad no existen en Server independiente.

## Trazas de carga y telemetría aditiva

`alfred.configuration` incluye sampling, controles nativos y recursos de la revisión usada para ejecutar. Se conservan los nombres reales de configuración: `n_ctx` (contexto), `n_gpu_layers`, `n_batch`, `n_ubatch`, `n_threads`, `n_threads_batch`, `flash_attn`, `cache_type_k`, `cache_type_v`, `parallel_slots`, `use_mmap`, `use_mlock`, `offload_kqv`, `load_profile`, `fit_margin_bytes` y `fit_min_context`. Los controles configurables de esta lista se modifican mediante administración, sin overrides en un cuerpo Chat Completions. `parallel_slots` es una propiedad de lectura del runtime/scheduler: esta versión fija un slot y no admite cambiarlo por settings.

Cada traza publica `requested`, `recommended`, `effective`, `source`, `administrative_constraint`, `reason`, `modification_reason`, `runtime_supported`, `verification`, `reload_required` y `context_recreation_required`. Para carga añade `requested_scope`, `configured`, `planned`, `recommendation_source` y `selection_source`. `requested:null` puede significar ausencia de preferencia por modelo; el valor general heredado sigue visible en `configured`. Cero/false/sentinelas explícitos se conservan. Un plan sin asignación deja `effective:null`; `planned` conserva el resultado del grafo. `runtime_getter`, `runtime_input_only`, `no_alloc_graph_only` y `unknown_no_public_getter` distinguen métodos de verificación. No se presentan entradas GPU/mmap/mlock como medidas de residencia física ni modo FA como kernel certificado. Las recomendaciones de ajuste auto se identifican como política del runtime, no como benchmarks.

La consulta administrativa de plan incluye estas mismas trazas en `configuration`. Un `n_ctx` efímero de una consulta se identifica como `administrative_plan_query`, sin persistirlo. Después de esperar la cola, el servidor vuelve a leer la revisión registrada antes de resolver defaults y cargar. La publicación de capacidades de una carga no puede sustituir ajustes más recientes escritos durante ella. Una inferencia ya activa conserva su revisión; la siguiente utiliza la vigente.

`planned` y los valores marcados `runtime_input_only` pueden contener representaciones nativas, por ejemplo GPU `-2` para offload completo. Una asignación automática también puede superar el máximo público de contexto explícito (`131072`). Esos resultados se conservan exactamente, pero no se recomiendan como entradas copiables a settings: `recommended` permanece `null` y `reason` explica conservar los sentinelas públicos (`n_gpu_layers:-1` con Performance, o `n_ctx:0` con el perfil automático elegido). La asignación vuelve a depender de la memoria libre al recargar.

JSON y el chunk final SSE añaden `alfred.telemetry`: tiempos de cola, carga, planificación, conteo previo, preparación, generación, latencia hasta terminar la generación y primer contenido desde admisión; también el plan de recursos utilizado. Los mismos campos se conservan en las métricas de uso administrativo. Las fronteras y campos desconocidos se detallan en [telemetría](INFERENCE_TELEMETRY.md). Estos tiempos no incluyen transporte completo ni certifican latencia de otro equipo. Los clientes estándar pueden ignorar toda la extensión.

En settings de sampling, `null` elimina el valor persistido y su procedencia explícita para volver a heredar recomendaciones/defaults. Se conservan el resto de preferencias y los ceros válidos. Esto sigue la semántica de eliminación de las preferencias nativas; en solicitudes de inferencia, `null` continúa significando usar el default sin modificar la persistencia.


## Joint measured resource selection (1.0.14)

Model settings accept `automatic_parameters`, a unique array drawn from `n_batch`, `n_ubatch`, `cache_type_k`, `cache_type_v`; `calibration_budget` is a separate preference (96/192/256/512). Opt-in preserves numeric fallbacks; explicit changes disable that field's automatic selection. Manual retains configured values. `null` clears a stored preference for one of these four fields. Calibration/run accepts optional `workload` and `max_completion_tokens` from the same budget enum. Workloads additionally include `long_chat`, `long_document_retrieval`, `code_analysis` and `reasoning`. No new public inference permission or background search is introduced. See [selection, precedence, limits and quality scope](JOINT_PROFILE_SELECTION.md).

## Isolated calibration and measured threads (1.0.15)

The automatic field set additionally supports `n_threads` and `n_threads_batch`.
Calibration API 3 accepts private `resources`, `expected_revision` and a bounded
`timeout_seconds`; settings PATCH supports transient `if_revision`. Temporary
candidates never change production preferences. Conflicting operations return
409, interrupted jobs release their reservation, and startup recovers unfinished
jobs. Measurement schema 6 and environment identity prevent incompatible reuse.
See [isolation, permissions, cancellation and compatibility](CALIBRATION_ISOLATION.md).
