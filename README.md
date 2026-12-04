# Alfred Server 1.0

Servidor independiente de inferencia GGUF C++20 con API Chat Completions `/v1`, autenticación Bearer persistente y administración `/api/v1`. No necesita Desktop, CLI, PDFium ni datos de conversaciones.

Windows de referencia: VS 2026 v145, CMake, CUDA 13.5 para RTX 5070 (`120a`). Build manual:

```powershell
./scripts/build-server.ps1 -Backend cuda -CudaArchitecture 120a -Tests
./scripts/build-server.ps1 -Backend cpu -Tests
```

Configure `-VisualStudioRoot` para su instalación; `H:` no es obligatorio. Dependencias fijadas por commit en CMake; primer build requiere acceso a sus repositorios. `-OfflineDependencies` usa fuentes ya disponibles en `out/dependencies/{llama_cpp,httplib,json,spdlog,sqlitecpp}` o el cache propio de CMake. No usa rutas de repositorios hermanos. Ejecutar el build directamente requiere DLL CUDA en PATH; el setup incluye las DLL necesarias junto al ejecutable.

Para generar el instalador independiente Windows x64: `./installer.ps1 -OfflineDependencies`. Compila Release, ejecuta CTest y genera `out/installers/<ejecución>/Alfred-Server-v1.0.0-win-x64-cuda-sm120a-setup.exe`. Requiere Inno Setup 6/7 (o `-InnoCompiler <ISCC.exe>`); `-SkipBuild` empaqueta un Release existente. Instala por usuario, con entrada en Aplicaciones, accesos directos y desinstalador. No crea servicio/autostart ni incluye GGUF o credenciales. [Instalación y primeros pasos](docs/INSTALLATION.md).

Inicio y credenciales: [SERVER.md](docs/architecture/SERVER.md). Contrato: [API.md](docs/architecture/API.md), [OpenAPI](docs/architecture/openapi.json). Modelos: [MODELS.md](docs/architecture/MODELS.md). Cuotas: [USAGE.md](docs/architecture/USAGE.md). Proveedores: [PROVIDERS.md](docs/architecture/PROVIDERS.md). Nunca genera claves en parámetros de proceso, nunca ejecuta herramientas ni activa fallback remoto. OpenRouter está aplazado.

La licencia Apache 2.0 original se conserva en LICENSE.txt. Las dependencias conservan sus licencias en sus fuentes; véase THIRD_PARTY_NOTICES.md. Historia pertinente extraída del commit original `df8137a3ac9d85e9c1ed4e543896b829eef14c82`, sin reescribir el original ni publicar remotos.

Configuración del motor: [perfiles y controles por modelo](docs/architecture/MODEL_CONFIGURATIONS.md), [planificación de memoria/contexto](docs/architecture/RESOURCE_PLANNER.md) y [métricas JSON/SSE](docs/architecture/INFERENCE_TELEMETRY.md). El ajuste automático es opt-in; los parámetros manuales válidos se conservan. Un build CUDA solicitado sin toolchain CUDA falla explícitamente; seleccione `-Backend cpu` para compilar la variante CPU.
