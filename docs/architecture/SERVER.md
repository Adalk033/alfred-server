# Alfred Server: compilación y operación manual

Server es un ejecutable C++ headless. No requiere WinUI, .NET, CLI, PDFium ni internet para inferencia local. El adaptador del asistente anterior sigue disponible en el original para la transición y se puede excluir completamente con `ALFRED_BUILD_LEGACY_BACKEND=OFF`. Por petición posterior al roadmap, `installer.ps1` genera el setup independiente; véase [instalación](../INSTALLATION.md). No crea servicio Windows, Docker ni publicación automática.

## Compilar en el entorno verificado

VS 2026 / MSVC 14.52, CMake 4.2.3 y CUDA 13.5 del entorno existente. El pin de llama.cpp y los flags CPU/NVIDIA previos se conservan. `scripts/build-local-cuda.ps1` e `installer.ps1` originales permanecen sin cambios.

```powershell
# La referencia RTX 5070 se verificó con 120a. Otras GPUs requieren su arquitectura adecuada.
.\scripts\build-server.ps1 -Backend cuda -CudaArchitecture 120a -Tests
# Alternativa ya soportada:
.\scripts\build-server.ps1 -Backend cpu -Tests
```

`-VisualStudioRoot` permite usar la ubicación real de VS. `-OfflineDependencies` usa fuentes de dependencias previamente disponibles; no finge descargarlas si faltan. El script compila exclusivamente Server y sus pruebas, sin target del adaptador Desktop. Un build CUDA nuevo exige arquitectura explícita; una caché existente puede conservar la ya elegida. No se modifican toolchain ni drivers.

Para invocar directamente un build existente:

```powershell
cmake -S . -B cmake-build-vs2026-cuda135 -DALFRED_BUILD_LEGACY_BACKEND=OFF -DFETCHCONTENT_FULLY_DISCONNECTED=ON
cmake --build cmake-build-vs2026-cuda135 --config Release --parallel 2 -- /nodeReuse:false
ctest --test-dir cmake-build-vs2026-cuda135 -C Release --output-on-failure
```

Ejecutar bajo Developer PowerShell. Las DLL CUDA de la versión seleccionada deben estar en PATH, normalmente `…/CUDA/v13.5/bin/x64` en este entorno; también se necesita el runtime C++ de VS ya instalado. No distribuir pesos ni secretos junto al binario. La prueba headless copia solo `alfred-server.exe` a una carpeta nueva sin PDFium/WinUI y hace inferencia real con DLLs CUDA instaladas.

## Primer arranque

```powershell
alfred-server config init --data-dir C:\AlfredData --backend cuda --offline
alfred-server config validate --data-dir C:\AlfredData
# Capturar la salida en memoria y guardar el secreto mediante el almacén del SO.
# Bootstrap requiere el servidor cerrado y un almacén sin claves previas.
$bootstrap = alfred-server keys bootstrap --data-dir C:\AlfredData | ConvertFrom-Json
alfred-server serve --data-dir C:\AlfredData
```

`serve` corre en primer plano; Ctrl+C inicia cierre ordenado. No abre puertos remotos ni necesita modelo cargado. El directorio por defecto es `%LOCALAPPDATA%/AlfredServer`, separado de `%APPDATA%/Alfred` del cliente anterior. Un lock exclusivo impide dos servidores sobre los mismos datos. Secreto nuevo aparece solo al crear/rotar una clave; la variable del ejemplo no debe imprimirse, guardarse como JSON plano ni incorporarse a scripts. Consultar [API.md](API.md) para scopes y almacenamiento.

Para comandos HTTP, establecer `ALFRED_API_KEY` en el proceso usando el almacén del SO o entrada segura, sin poner su valor en argumentos/historial. Ejemplo de entrada manual en una terminal de administración:

```powershell
$secureKey = Read-Host 'Alfred API key' -AsSecureString
$env:ALFRED_API_KEY = [Net.NetworkCredential]::new('', $secureKey).Password
alfred-server status --data-dir C:\AlfredData
alfred-server models import 'C:\ruta-aprobada\modelo.gguf' --id local/modelo --data-dir C:\AlfredData
alfred-server models list --data-dir C:\AlfredData
alfred-server models load local/modelo --data-dir C:\AlfredData
alfred-server models unload local/modelo --data-dir C:\AlfredData
alfred-server keys create --name cli --scopes inference:execute,models:read --models local/modelo --data-dir C:\AlfredData
alfred-server keys list --data-dir C:\AlfredData
alfred-server keys inspect <key-id> --data-dir C:\AlfredData
alfred-server keys rotate <key-id> --data-dir C:\AlfredData
alfred-server keys revoke <key-id> --data-dir C:\AlfredData
alfred-server stop --data-dir C:\AlfredData
```

Importación exige raíz aprobada en configuración o `--import-root` del arranque. No lee una ruta local del cliente remoto como si fuera del servidor. `models remove <id>` quita solo el registro; `--delete-file` solicita eliminación física de archivos administrados y nunca borra originales importados.

`models pull --repo owner/repo --file modelo.gguf --revision <commit> --id local/modelo` encola descarga HF cuando la red está habilitada. No usarlo para los dos modelos iniciales: ya existen y se registran en sitio. Pausa/resume/cancel y progreso se consumen por API; cerrar Desktop no cierra Server.

## Configuración JSON versionada

`config init` crea schema 1 y se niega a sobrescribir. `config show` muestra la configuración efectiva; `config validate` valida un archivo existente. En el primer `serve`, si no existe el archivo por defecto, se guarda la configuración inicial efectiva. En arranques posteriores, overrides de CLI/env son efímeros: no reescriben el archivo. Cambios manuales de recursos globales requieren reinicio; ajustes por modelo tienen su endpoint administrativo y revisión propios.

Precedencia: CLI > variables de entorno > JSON > defaults. Para inferencia: límites obligatorios del servidor > valores explícitos del request > defaults del modelo > defaults del servidor. `null` en sampling escoge default; seed 0 y otros ceros admitidos se conservan. Semilla aleatoria en configuración se representa con null; no se acepta -1 como seed público. `repeat_penalty` conserva el rango validado existente [.5,2], evitando división por cero.

Variables: `ALFRED_SERVER_DATA_DIR`, `ALFRED_SERVER_CONFIG`, `ALFRED_SERVER_HOST`, `ALFRED_SERVER_PORT`, `ALFRED_SERVER_BACKEND`, `ALFRED_SERVER_OFFLINE`. `ALFRED_SERVER_URL`/`--url` seleccionan el origen para comandos HTTP. `ALFRED_API_KEY` es la credencial de consumo; `HF_TOKEN` es un secreto upstream separado y solo se lee si se solicita HF. Ninguno se admite como campo del archivo JSON.

Secciones: schema_version, data_dir, host, port, backend, import_roots, models (declaraciones iniciales opcionales), resources, sampling, limits, network y logging. Se rechazan campos, valores y versiones desconocidos, puertos mal formados y bind remoto en claro. Límites incluyen cola, salida máxima, timeout y retención de usage. Recursos incluyen contexto, threads, capas GPU, batch/microbatch, KV, flash attention y offload. Solo se ofrecen backends ya existentes: CPU/CUDA.

`network.offline=true` o `huggingface_enabled=false` instala un transporte que falla antes de DNS/HTTP. No reanuda downloads de manera automática tras reinicio. El router local nunca cambia a remoto por fallo u OOM. OpenRouter permanece aplazado.

## Estado, recursos y cierre

GET `/health`: liveness público mínimo. GET `/ready`: servicio inicializado, incluso sin modelos, con Bearer; devuelve 503 al cerrar. GET `/api/v1/system/status`, `/resources` y `/config`: system:read. POST `/api/v1/system/stop`: system:manage; detiene solo el servidor al que se autenticó la petición, sin matar procesos por PID. Cancela inferencia/cola y pausa jobs, persiste estado y libera GPU antes de salir. Una clave normal no puede cerrar el servidor compartido.

`hardware` y `doctor` son diagnósticos locales, con JSON y sin llamadas a catálogos ni envío de contenido. Doctor informa configuración, backend, memoria y estado de rutas; status consulta el servidor autenticado. Códigos de salida: 0 éxito, 2 configuración/argumentos inválidos, 3 autenticación/permisos, 1 otros fallos. Los errores no imprimen secretos.

Remote: usar HTTPS con certificado confiable en un terminador TLS sobre el mismo host; mantener el listener interno en loopback y validar el certificado en clientes. El cliente administrativo rechaza HTTP para hosts remotos y no sigue redirects. No hay prueba entre dos hosts disponible en este entorno y no se presenta localhost como conexión remota.

## Evidencia de fase 6

`tests/test_server_config.cpp`: schema, precedencia, null/cero, errores y publicación atómica. `tests/server_console_contract.py`: binario aislado, configuración, lock entre procesos, administración con scopes, inferencia offline real, ausencia de secretos y cierre/reinicio correcto. Evidencia en `evidence/phase6-console.json`, `phase6-*-tests.log` y `phase6-*-build.log`. La separación física sigue prevista para fase 10.
