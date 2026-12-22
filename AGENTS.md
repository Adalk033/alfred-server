# Guía de agentes de Alfred Server

## Lectura inicial

Leer README.md, MASTER_PROGRESS.md, AGENT_HANDOFF.md y docs/CONTINUATION_1220_PERFORMANCE_RECOVERY_AND_CONSOLIDATION.md. Este último consolida los quince informes anteriores: consultar el histórico por fecha e identidad, no trasladar mediciones entre binarios. El plan original tiene 18 fases; preservar sus criterios y resultados negativos. Estado vigente PARTIAL.

Continuación vigente de la ejecución: docs/CONTINUATION_1222_JOINT_AUTOMATIC_OPTIMIZATION.md.
Conservar la comparación causal OpenMP y sus identidades; los candidatos18/13
no cierran las18 fases. Restaurar cualquier pausa temporal de Wallpaper Engine
registrada por los wrappers de benchmark antes de dar por terminada la tarea.

## Repositorios y mapa

Raíz Server: H:/Projects/Alfreds/alfred-server. Hermanos: alfred-desktop (WinUI/C#), alfred-cli, extension-vsc-alfred y unsloth. Revisar sus propias instrucciones antes de modificarlos. Un único agente por instrucción del usuario.

- src/app/llm_engine.cpp: integración nativa, carga, planificación y ejecución.
- src/server/: model_manager, model_calibration, inference_service, configuración y endpoints.
- include/alfred/: contratos y servicios compartidos.
- tests/: contratos C++, bancos Python HTTP/SSE y fixtures; consultar tests/README.md.
- scripts/: build, benchmarking, comparación y configuración de clientes.
- docs/architecture/openapi.json: contrato público vigente; mantener sincronizado al cambiar endpoints.
- docs/architecture/: contratos de configuración híbrida, preview, Registry, recursos, seguridad y checkpoints.
- docs/architecture/evidence/: evidencia versionada e identidades de entrega.
- out/: builds, modelos de pruebas referenciados, logs y evidencia exploratoria; puede contener perfiles temporales y secretos, no publicar su contenido indiscriminadamente.

## Identidades de referencia

Server1.0.17, Desktop1.0.12. Runtime objetivo llama.cpp v1.2.0 commit7b923e60af99239b876f33c192b736623ab573cf. Referencia v1.1.1 commit1579b02545274244eb159d204218d8dfab37baf0 y Server1.0.16 deben conservarse. Fuente funcional final17:51c43e969060b27316b33a2266beab8e9cc8aad7493f6b42036c298ae184814e (identidad documental histórica; contrastar metadatos y hashes). El benchmark intermedio2fdfd3a NO certifica final51c.

## Restricciones persistentes

No push ni instalación automática. No modificar modelos originales, claves, certificados, firewall, red, bases/perfiles habituales, configuración global CUDA ni checkout habitual Unsloth. Usar perfiles y checkouts experimentales aislados. No copiar código AGPL Studio a Alfred. No activar proveedores remotos ni ejecutar herramientas arbitrarias durante calibraciones. Nunca guardar snapshots KV privados en disco.

Por instrucción explícita del usuario Muse-Glimmer-1.5-30B-UD-IQ2_XXS.gguf YA está descargado, aproximadamente10GB declarados. NO descargar otro modelo, cuantización ni proyector. Verificar ruta/hash antes de probar; acceso denegado no demuestra archivo ausente.

MTP, DFlash2, otras técnicas especulativas y estabilidad8/24h: DEFERRED_BY_USER. Checkpoints default0MiB y límite256MiB. Mantener op_offload y reservas hasta evidencia causal. No cambiar variables de entorno globalmente entre solicitudes.

## Invariantes funcionales

Respetar preferencias Manual individuales aun con perfil Auto. No reducir contexto o calidad para esconder pérdidas. Preview privado/CAS/no_alloc no debe escribir preferencias ni contaminar caché, descargar modelos o interrumpir inferencia. Registry: identidad exacta de modelo/shards, runtime, ejecutable, hardware, configuración, tarea, fixture y presupuesto; cinco muestras frías más held-out para promoción, conservar rechazos. Conversaciones normales no disparan calibración. Mantener Pareto y fallback. Flash Attention configurada/solicitada no equivale a observada: conservar unknown si no se verifica.

Reasoning de historial acepta alias reasoning y reasoning_content ya implementados; no reconstruirlo. No anunciar variantes, visión, video ni backend experimental como capacidad efectiva sin validación integral.

## Build y pruebas

El flujo habitual del usuario para generar el ejecutable y su instalador es **siempre `.\installer.ps1` desde la raíz del repositorio, sin parámetros ni comandos adicionales**. No pedir al usuario flags, pasos de build/pruebas separados ni ejecución directa de un binario de `out/`. Resolver dentro del flujo de `installer.ps1` los ajustes de compilación, pruebas y empaquetado necesarios. Los builds internos aislados pueden usarse para diagnóstico y pruebas, pero no sustituyen este flujo. Generar el instalador no autoriza ejecutarlo ni instalar automáticamente.

Windows de referencia: i5-14400F, RTX5070 12GB, RAM32GB, CUDA13.5/sm120a. Generación habitual:

```powershell
.\installer.ps1
```

Usar un nombre nuevo de directorio para cada cambio nativo. Builds internos de diagnóstico/pruebas:

```powershell
./scripts/build-server.ps1 -Backend cpu -Tests
./scripts/build-server.ps1 -Backend cuda -CudaArchitecture 120a -Tests
```

Usar directorio nuevo para cambios nativos. CMake valida el pin; -LlamaSource debe coincidir, -OfflineDependencies requiere dependencias locales exactas. Ejecutar CTest sobre el directorio de build con configuración Release y argumentos/fixtures registrados. out/runtime117-final-* contiene copias de ejecutables; no asumir que contiene CTest. out/runtime117-cpu actualmente tiene referencias Release ausentes. No ejecutar indiscriminadamente todos los test*.exe sin sus argumentos: eso produce resultados inválidos.

Bancos reales: tests/advanced_inference_validation.py, tests/long_context_consolidation.py, scripts/benchmark-inference.py. Revisar --help y sus contratos antes de ejecutar. Usar puerto loopback temporal, datos temporales, límites de tiempo, generación especulativa desactivada y modelos existentes. Comparar pesos, shards, plantilla efectiva, seed, sampling, contexto, batch, microbatch, KV y distribución; separar Auto y Manual. Medir calidad/terminación además de tokens/s. No confundir utilización NVML con tráfico PCIe o tiempos de kernel.

## Pendientes prioritarios

Qwen4: reproducir A/B final16/final17 antes de corregir; ~26,96% histórico en compilación intermedia con pesos equivalentes. Sonda20dic final17 devolvió503 al cargar: no produjo medida. Revisar logs y recursos antes de repetir. Nsight previo ERR_NVGPUCTRPERM; no cambiar permisos/controlador sin autorización.

Auditar Unsloth935→939 en checkout separado, resolver SHA completo y distinguir upstream/fork/Studio/especulación. Glimmer: validar texto8192 primero; arquitectura reconocida no certifica generación. LiteRT: no reemplazar llama.cpp; formato.litertlm separado de GGUF; evidencia por runtime/backend/hardware. Gemma4 26B-A4B TensorRT RTX exige16GB: bloqueado en12GB; investigar E2B/E4B sin asumir compatibilidad. No descargar pesos adicionales.

Conservar pendientes de Low Memory opt-in medido, selección conjunta, alta ocupación, Registry/herramientas, amortización checkpoints, FA efectiva, variantes OpenCode macOS, Hermes CLI/gateway, Desktop/QA visual, Model Manager, roles/cuotas/TLS y segundo host. Pruebas Windows no certifican macOS. No declarar fases completas por un smoke test.

## Entrega

Registrar IMPLEMENTED, VALIDATED, PARTIAL, EXPERIMENTAL, BLOCKED y DEFERRED_BY_USER por alcance. Documentar hashes de ejecutables y fuente compilada separados del HEAD documental. Nuevas versiones e instaladores solo con cambios y validación adecuados; conservar16/17, verificar payload y rollback, no instalar. Consolidar informes obsoletos preservando pendientes y enlaces; no borrar contratos o evidencia vigente sin integrarlos antes.
