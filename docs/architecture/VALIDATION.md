# Validación y correspondencia de suites

Entorno de referencia: Windows, i5-14400F, 16 hilos lógicos, RAM 34112798720 bytes, RTX 5070 12227 MiB/driver 621.01, CUDA 13.5.37/arquitectura 120a, VS 2026 v145, CMake 4.2.3, .NET 11.0.100 y Node 26.13.1. No se cambia la cuantización de los GGUF. Builds manuales, sin instalador o publicación remota.

| Suite de línea base | Destino / comprobación final |
|---|---|
| chat_templates | Mismo test nativo en Server y original. |
| tool_protocol | Mismo test nativo en Server y original; API valida IDs y argumentos sin ejecutar. |
| model_fit | Mismo test nativo; endpoint de estimación identificado como aproximado. |
| stream_text | Mismo test nativo; SDK y clientes añaden SSE/UTF-8/interrupción. |
| conversation_history | Conservado en original; Desktop verifica almacén propio, revisión optimista, búsqueda, edición y borrado. No se incorpora DB de conversaciones al Server. |
| inference_config_validation | Conservado para configuración legacy en original; Server añade inference_request, server_config y model_manager para contrato/configuración nuevos. |
| encryption_unsupported | Conservado en original (condición sin OpenSSL); Desktop sustituye persistencia de datos por DPAPI del usuario y prueba AES-GCM legacy/corrupción. No se elimina el gate del original. |

El original pasó de 7/7 a 13/13. Server extraído tiene 10/10 en CPU y 10/10 en CUDA: cuatro tests originales del motor más usage_store, inference_provider, server_config, model_manager, server_security e inference_request. El contrato real con GGUF es opt-in y se ejecuta aparte de CTest; no se cuenta una compilación como inferencia real.

CLI conserva los 120 tests originales: baseline 117 PASS/3 SKIP; final 121 tests, 119 PASS/2 SKIP. Se añadió un test de integración con múltiples aserciones sobre Bearer, herramientas normalizadas/fragmentadas, historial durable, errores SSE, saludo sin lectura de AGENTS y rechazo HTTP remoto. La prueba de junctions pasa fuera del sandbox; los dos skips restantes son Docker (daemon Linux no disponible e imagen de prueba no configurada). Las tres fixtures legacy optan explícitamente por ese transporte. No se borró cobertura JSON/HTML/©, permisos, recovery, journal, sandbox o Docker.

`phase11-cross-clients-final.json`: tres claves, un Server y dos GGUF mediante SDK oficial, entrada real del CLI y servicios de producción de Desktop; defaults aislados, conteo exacto, usage privado, denegación administrativa, política idle y reinicio. `phase11-security.json`: 13/13 negativas/rotación/revocación/expiración/RPM y bind remoto rechazado. `phase11-sdk.json`: 13/13, incluidos tools y desconexión. La prueba remota entre hosts no se ejecutó: véase CLIENTS.md.

Desktop: `docs/evidence/phase11-client-unit-complete.json` en su repo (5/5), migración real aislada y QA visual documentada en `docs/QA.md`. Los builds finales registran exit 0; sin warnings/errores en contrato .NET. PDFium queda en el cliente. Los scripts NVIDIA originales se conservan y el build original CUDA pasa; Server tiene script propio independiente.

Benchmarks, casos de agente y sus fallos crudos se describen en BENCHMARKS.md e informe final. Un resultado de transporte no equivale a calidad de un modelo ni a verificación semántica completa. OpenRouter (incluidos mocks) permanece DEFERRED por instrucción del usuario. No hay validación de compilación en Linux/macOS ni segundo host TLS disponible; son limitaciones explícitas, no PASS.
