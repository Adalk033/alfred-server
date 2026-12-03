# Inventario y transición

## Línea base verificada

Windows, NVIDIA RTX 5070, 12227 MiB, compute capability 12.0, driver 621.01. CMake 4.2.3, CUDA 13.5.37, Node v26.13.1 y .NET SDK 11.0.100. Caché existente CUDA `120a`: se conserva sin atribuirle portabilidad a otras GPUs. CTest 7/7 y CLI 117/120 con 3 skips reproducidos. Hashes y logs en `evidence/`.

## Flujo actual

```mermaid
flowchart LR
  UI[WinUI .NET 11] --> BPM[BackendProcessManager]
  BPM --> MAIN[src/main.cpp]
  CLI[CLI / VS Code] --> HTTP[HttpServer / X-Alfred-Token]
  UI --> HTTP
  MAIN --> HTTP
  HTTP --> EP[endpoints.cpp]
  EP --> CORE[AlfredCore: perfil e historial]
  CORE --> CHAT[chat_inference.cpp: template GGUF]
  CHAT --> ENGINE[LLMEngine: sampler / KV / llama.cpp]
  CORE --> DB[DBManager / SQLite]
  UI --> HF[HF y descargas en C#]
```

| Área y símbolos | Propietario final | Acoplamiento / transición |
|---|---|---|
| `src/main.cpp`, `HttpServer`, `endpoints.cpp` | Server / adaptador legacy | Main inicializa perfil, cifrado y PDFium. Rutas privadas sin contrato OpenAI. Separar entrada headless y handlers públicos. |
| `LLMEngine`, `LLMConfig`, `ChatRequest`, `generate_chat` | Server | Motor C++ ya reutilizable. Sampling muta configuración global; añadir resolución por request bajo lock y restauración. |
| `prepare_chat`, `tokenize_chat_parts`, `generate_tokens` | Server | Jinja una vez; EOG antes de detokenizar, stops fragmentados; sampler nuevo por generación. KV usa prefijo del último request, sin identidad de credencial. |
| `AlfredCore::make_chat_request`, `resolve_system_prompt`, `run_chat` | Cliente / adaptador | Perfil, hora, historial y personalización implícitos. Ruta neutral debe omitir Core. Legacy se conserva temporalmente para regresiones. |
| `ConversationManager`, `DBManager`, `tone`, PDFium, `TokenAccountant` | Desktop | Datos de conversación y documentos. No copiar datos privados al nuevo servidor. |
| `ModelLifecycle`, `model_fit`, `GPUManager` | Server | Reutilizar sin perfil de asistente. Lifecycle actual mezcla selección UI y caché de configuración. |
| `HuggingFaceService`, `ModelDownloadService` (C#) | Server / UI HTTP | Descarga actualmente depende de UI; extraer semántica, mantener UX. |
| `AlfredApiClient`, `BackendProcessManager`, `JobObject` | Desktop | HTTP privado y propiedad del proceso. Introducir perfiles, secreto protegido y servidor compartido. |
| CLI `src/agent.js`, `tools.js`, `workspace.js`, `stream.js`, `backend.js` | CLI | Runtime y permisos permanecen. Transporte actual depende de conversaciones privadas y registro Desktop. |
| VS Code `src/` | Cliente legacy | Consumidor existente a preservar; su migración no se añade silenciosamente al alcance obligatorio Desktop/CLI. |

## Contrato objetivo y orden

1. Preservar baseline antes de alterar inferencia. Inventariar límites reales del motor.
2. Ruta neutral `ChatRequest` sin Core, con parámetros efímeros, rechazo de contexto excedido y cache aislada por credencial/modelo.
3. `/v1/models`, `/v1/models/{id}` y `/v1/chat/completions`, JSON/SSE y errores estándar. No declarar Responses/embeddings/completions sin implementación.
4. `/api/v1` requiere privilegios específicos. Claves Alfred separadas de secretos HF. Bind loopback; acceso remoto solo con TLS confiable.
5. Registro, jobs y config de servidor separados del perfil de conversaciones. Modelos existentes se registran sin moverlos ni duplicarlos.
6. Target CMake headless sin PDFium, DB de conversaciones ni .NET; después router local y contabilidad.
7. Extraer a repositorios destino solo tras validar Server. Mantener original y trazabilidad Git, no reescribir remotos.
8. Migrar Desktop/CLI a mensajes explícitos y almacenamiento de conversación del cliente; validar con SDK externo.

## Pendientes heredados

Nexus es una **landing page de evaluación**, no otro modelo: `alfred-cli/test/fixtures/nexus.js`, `scripts/audit-inference.mjs`, `optimization-nexus.mjs` y evaluadores. Usar fixtures originales. Ensayos IQ1_M históricos no se comparan directamente con IQ1_S. Logs originales permanecen en `.audit-instructions/optimization/` del CLI. JSON/HTML/©, recuperación, sandbox y permisos siguen en el cliente.
