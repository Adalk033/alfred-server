# Alfred Server 1.0.5

Servidor independiente de inferencia GGUF C++20 con API Chat Completions `/v1`, autenticación Bearer persistente y administración `/api/v1`. No necesita Desktop, CLI, PDFium ni datos de conversaciones.

[Conectar una Mac y Unsloth Studio por HTTPS](docs/private-network/README.md) · [Resolver errores de conexión](docs/private-network/README.md#diagnóstico-rápido)

## Novedades de 1.0.5

- El [acceso privado](docs/private-network/README.md) admite HTTPS nativo con TLS 1.3, certificados PEM y una lista de clientes IPv4 autorizados. Está desactivado por defecto. HTTP sigue limitado a loopback.
- Para compilar con HTTPS, sigue las [instrucciones de OpenSSL estático](THIRD_PARTY_NOTICES.md) y configura CMake con `ALFRED_TLS_ROOT`. Caddy sigue disponible como alternativa.
- La generación especulativa MTP es experimental. `resources.mtp_draft_tokens` acepta de 0 a 4 y empieza en 0. Con MTP activo, el batch y el microbatch efectivo deben admitir al menos la profundidad más dos tokens. DFlash2 solo está disponible en las [sondas de prueba](docs/CONTINUATION_1212_TLS.md).
- El registro conserva hasta 64 calibraciones por modelo. El perfil automático prioriza la latencia mediana en respuestas cortas y el perfil de rendimiento prioriza la velocidad de generación.

## Modelos y contexto

- [llama.cpp 1.1.1](https://github.com/ggml-org/llama.cpp/commit/1579b02545274244eb159d204218d8dfab37baf0) incorpora el soporte requerido por Qwen4. El catálogo agrupa los fragmentos GGUF y valida su integridad.
- El servidor guarda calibraciones, comprueba que siguen vigentes y respeta el contexto elegido explícitamente. Ejecutar una calibración requiere el permiso adicional `calibration:manage`.
- La opción `resources.prefix_checkpoint_mib` permite reservar hasta 256 MiB para restaurar prefijos compatibles. El valor inicial es 0. Consulta [pruebas y limitaciones](MASTER_PROGRESS.md) y la [guía de acceso privado](docs/private-network/README.md).

## Compilación

Windows de referencia: VS 2026 v145, CMake, CUDA 13.5 para RTX 5070 (`120a`). Build manual:

```powershell
./scripts/build-server.ps1 -Backend cuda -CudaArchitecture 120a -Tests
./scripts/build-server.ps1 -Backend cpu -Tests
```

Configure `-VisualStudioRoot` para su instalación; `H:` no es obligatorio. Dependencias fijadas por commit en CMake; primer build requiere acceso a sus repositorios. `-OfflineDependencies` usa fuentes ya disponibles en `out/dependencies/{llama_cpp,httplib,json,spdlog,sqlitecpp}` o el cache propio de CMake. No usa rutas de repositorios hermanos. Ejecutar el build directamente requiere DLL CUDA en PATH; el setup incluye las DLL necesarias junto al ejecutable.

Si CMake conserva una copia antigua del motor y falta la plantilla de Qwen4, selecciona una copia local del commit `1579b02545274244eb159d204218d8dfab37baf0` con `-LlamaSource C:/ruta/llama.cpp`. CMake guarda la ruta en el directorio de compilación. Al cambiar de revisión, actualiza esa copia o elige otro directorio. Comprueba la versión de Server con `./cmake-build-server-cuda/Release/alfred-server.exe version`.

Para generar el instalador independiente Windows x64: `./installer.ps1 -OfflineDependencies`. Compila Release, ejecuta CTest y genera `out/installers/<ejecución>/Alfred-Server-v1.0.5-win-x64-cuda-sm120a-setup.exe`. Requiere Inno Setup 6/7 (o `-InnoCompiler <ISCC.exe>`); `-SkipBuild` empaqueta un Release existente. Instala por usuario, con entrada en Aplicaciones, accesos directos y desinstalador. No crea servicio/autostart ni incluye GGUF o credenciales. [Instalación y primeros pasos](docs/INSTALLATION.md).

Inicio y credenciales: [SERVER.md](docs/architecture/SERVER.md). Contrato: [API.md](docs/architecture/API.md), [OpenAPI](docs/architecture/openapi.json). Modelos: [MODELS.md](docs/architecture/MODELS.md). Cuotas: [USAGE.md](docs/architecture/USAGE.md). Proveedores: [PROVIDERS.md](docs/architecture/PROVIDERS.md). Nunca genera claves en parámetros de proceso, nunca ejecuta herramientas ni activa fallback remoto. OpenRouter está aplazado.

La licencia Apache 2.0 original se conserva en LICENSE.txt. Las dependencias conservan sus licencias en sus fuentes; véase THIRD_PARTY_NOTICES.md. Historia pertinente extraída del commit original `df8137a3ac9d85e9c1ed4e543896b829eef14c82`, sin reescribir el original ni publicar remotos.

Configuración del motor: [perfiles y controles por modelo](docs/architecture/MODEL_CONFIGURATIONS.md), [planificación de memoria/contexto](docs/architecture/RESOURCE_PLANNER.md) y [métricas JSON/SSE](docs/architecture/INFERENCE_TELEMETRY.md). El ajuste automático es opt-in; los parámetros manuales válidos se conservan. Un build CUDA solicitado sin toolchain CUDA falla explícitamente; seleccione `-Backend cpu` para compilar la variante CPU.
