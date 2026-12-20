# Validación y correspondencia de suites

## Entrega 1.0.15 · 15 diciembre 2026

CTest 15/15 CPU y CUDA; 21 grupos QA finales, seguridad 18/18 y TLS 36/36 por backend, persistencia y recuperación/rollback de jobs. Inferencias largas reales, costes de checkpoint y Desktop 1.0.10 se documentan por fuente y alcance en el [informe de consolidación](../CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Se conservan TIME_LIMIT y errores de bancos corregidos; no equivalen a fallos semánticos ocultos. Estabilidad corta 31/31 en 300.156 s,8/24h DEFERRED_BY_USER.

## Entrega 1.0.14 · 15 de diciembre de 2026

CTest 15/15 por backend, diez bancos principales y dieciséis QA finales aprobados. Se suman selección conjunta real en tres familias y CPU, presupuestos versionados, preservación de calibraciones en upgrade/rollback y aplicación medida tras restart. Ver [resultados, fallos preservados y límites](../CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md). Estabilidad corta 31/31 en 300.406 s; 8/24 h DEFERRED_BY_USER. La tabla siguiente conserva el seguimiento histórico.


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

CLI conserva los 120 tests originales: baseline 117 PASS/3 SKIP; final **123/123 PASS, cero skips**. Se añadieron dos tests de integración sobre Bearer, herramientas normalizadas/fragmentadas, historial durable, errores SSE, saludo sin lectura de AGENTS, rechazo HTTP remoto y reserva de salida exacta sin quitar mensajes, más una regresión de recuperación de contexto. Esta última comprueba que renovar la conversación no mantiene una guía de 12 tokens cuando vuelve a existir reserva completa. El test legacy de append sigue verificando su comportamiento anterior y ausencia de efectos repetidos. Junctions pasa fuera del sandbox. Docker estuvo inicialmente inaccesible; al continuar el trabajo se verificó el daemon Linux y la imagen `node:22` ya existente y se ejecutó la suite con `ALFRED_TEST_DOCKER_IMAGE=node:22`. Pasan los dos tests reales de contenedores, red deshabilitada, copia filtrada y permisos de escritura. Las tres fixtures legacy optan explícitamente por ese transporte. No se borró cobertura JSON/HTML/©, permisos, recovery, journal, sandbox o Docker.

`phase11-cross-clients-final-release.json` registra la repetición con el CLI definitivo: tres claves, un Server y dos GGUF mediante SDK oficial, entrada real del CLI y servicios de producción de Desktop; defaults aislados, conteo exacto, usage privado, denegación administrativa, política idle y reinicio. Las iteraciones anteriores (`phase11-cross-clients-budgeted.json`, entre otras) se conservan. `phase11-security.json`: 13/13 negativas/rotación/revocación/expiración/RPM y bind remoto rechazado. `phase11-sdk-final.json`: 13/13, incluidos tools y desconexión. La prueba remota entre hosts no se ejecutó: véase CLIENTS.md.

Desktop: `docs/evidence/phase11-client-unit-complete.json` en su repo (5/5), migración real aislada y QA visual documentada en `docs/QA.md`. Los builds finales registran exit 0; sin warnings/errores en contrato .NET. PDFium queda en el cliente. Los scripts NVIDIA originales se conservan y el build original CUDA pasa; Server tiene script propio independiente.

Benchmarks, casos de agente y sus fallos crudos se describen en BENCHMARKS.md e informe final. Un resultado de transporte no equivale a calidad de un modelo ni a verificación semántica completa. OpenRouter (incluidos mocks) permanece DEFERRED por instrucción del usuario. No hay validación de compilación en Linux/macOS ni segundo host TLS disponible; son limitaciones explícitas, no PASS.

## Comandos y matriz del roadmap

Ejecutar desde el checkout correspondiente. Sustituir `<server.exe>`, `<cli.js>`, `<ClientContract.dll>` y `<salida.json>` por rutas explícitas. Las pruebas reales usan solo ambos GGUF existentes en `%APPDATA%/Alfred/models`, puertos loopback y datos/claves de prueba aislados. Python requiere la versión de SDK registrada arriba; CUDA requiere su directorio DLL en PATH. La columna de evidencia identifica el resultado ejecutado, no promete igualdad de texto en una repetición.

| IDs | Comando / procedimiento | Resultado real y evidencia |
|---|---|---|
| T01–T09 | `python tests/sdk_contract.py <server.exe> <salida.json>` y contrato nativo del motor | SDK 13/13; ambos motores exit 0 (`phase11-sdk-final.json`, `phase11-engine-final.json`). |
| T04–T05 | Harness `alfred-cli/scripts/audit-local-performance.mjs`; configuración y SHA en resultados | Seed caliente corregida; KV reutilizado 0; `phase11-rng-kv-summary.json`. Comparativa histórica independiente, no claim de aceleración. |
| T10, T13 | `python tests/security_contract.py <server.exe> <salida.json>` | 13/13 (`phase11-security.json`). SSRF/traversal, transferencias corruptas y shards además en CTest/model_contract de fase 5. |
| T11–T12 | `python tests/model_contract.py <server.exe> <salida.json>` | 8/8 fase 5, HF metadata real sin descargar pesos; fixture de transferencias en `test_model_manager`. |
| T14 | `python tests/server_console_contract.py <server.exe> <salida.json>` | 13/13 fase 6 (`phase6-console-closure.json` en original); smoke CPU final. |
| T15 | `ctest --test-dir cmake-build-server-cuda -C Release --output-on-failure` | 10/10, incluidos provider/FIFO/cancelación y modo offline; `phase11-cuda-lto-build.log`. |
| T16–T17 | Sin ejecución | DEFERRED: todo OpenRouter aplazado por el usuario, incluidos mocks. |
| T18 | `python tests/usage_contract.py <server.exe> <salida.json>` | 7/7 (`phase11-usage-final.json`). |
| T19, T25 | `./scripts/build-server.ps1 -Backend cuda -CudaArchitecture 120a -OfflineDependencies -Tests`; repetir con `-Backend cpu`; Desktop `./scripts/build-desktop.ps1 -NoRestore`; original `./scripts/build-local-cuda.ps1` | Server 10/10 CPU y CUDA; Desktop exit 0; original 13/13 y script NVIDIA exit 0, sin instalador. |
| T20 | Contrato Desktop y procedimiento visual en `docs/QA.md` de Desktop | 5/5 local, migración aislada real y QA visual; no escribir perfil original. |
| T21 | CLI: `$env:ALFRED_TEST_DOCKER_IMAGE='node:22'; npm test`; recovery real con `python tests/agent_regression.py --server <server.exe> --cli <cli.js> --fixtures recovery --context 8192 --max-tokens 1536 --output <salida.json>` | 123/123 cero skips; recovery ambos modelos, una escritura confirmada cada uno (`phase11-agent-recovery-final.json`). |
| T22 | `python tests/agent_regression.py --server <server.exe> --cli <cli.js> --fixtures nexus --context 8192 --max-tokens 4096 --turns 30 --output <salida.json>`; `--fixtures programming` / `bugfix` para código | Nexus PARTIAL: 2/6 autónomo inicial; 6/6 artefactos finales tras reanudación a 12K y una asistencia, solo 4/6 últimos estados finished. Programación 6/6 y bugfix 6/6. Cronología: `phase11-agent-summary.json`. |
| T23–T24 | `python tests/cross_client_contract.py --server <server.exe> --cli <cli.js> --desktop-contract <ClientContract.dll> --output <salida.json>`; red externa según CLIENTS.md | Local 10/10 (`phase11-cross-clients-final-release.json`). TLS entre hosts NOT_RUN. |

Reevaluación final de Nexus, sin inferencia ni cambios en archivos: `python scripts/summarize-agent-regression.py --cli-root <checkout-cli>`. Requiere los workspaces sintéticos preservados. El manifiesto final registra estado parcial y hashes de documentos/evidencia; la producción no se activa como parte de QA.
