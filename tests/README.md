# Pruebas del servidor

CTest ejecuta contratos unitarios y fixtures pequeños sin descargar pesos:

```powershell
ctest --test-dir <build> -C Release --output-on-failure
```

La inferencia real es opt-in. Use un binario CPU o CUDA adecuado y los GGUF existentes; no copie modelos al repositorio. Los harnesses heredados buscan primero `ALFRED_TEST_MODEL_DIR`, después `%LOCALAPPDATA%/AlfredServer/models` y finalmente la ubicación histórica de Roaming. Fuera de Windows, indique la variable explícitamente.

```powershell
$env:ALFRED_TEST_MODEL_DIR = 'D:\Models'
python tests/model_contract.py <alfred-server.exe> out/model-contract.json
python tests/security_contract.py <alfred-server.exe> out/security-contract.json
python tests/usage_contract.py <alfred-server.exe> out/usage-contract.json
python tests/sdk_contract.py <alfred-server.exe> out/sdk-contract.json
python tests/capability_contract.py --server <alfred-server.exe> --model-dir D:\Models --output out/capabilities.json
```

SDK y capabilities requieren el SDK oficial de OpenAI instalado en el entorno de pruebas; no es una dependencia del servidor. Los contratos crean perfiles temporales y listeners loopback, y conservan sus resultados por separado del código. Capabilities comprueba controles del template, precedencia, estadísticas JSON/SSE, revisión del contexto, permisos y recuperación. Su presupuesto de razonamiento predeterminado es 512 tokens; `--reasoning-max-tokens` permite estudiar truncamientos sin confundirlos con éxito de calidad.

La prueba de Hugging Face es una descarga real explícita, acotada a un único archivo pequeño de una revisión inmutable, en `out/`. Verifica offline, catálogo, hash, registro, carga y generación CPU. Necesita acceso de red del proceso; un fallo de red se registra como fallo, no como descarga validada:

```powershell
python tests/hf_weights_contract.py --server <alfred-server-cpu.exe> --output out/hf-weights.json
```

Para comprobar el motor sin HTTP, `test_engine_contract <modelo.gguf> cpu|cuda` verifica semillas, aislamiento, exceso de contexto y cancelación. `test_resource_planner <modelo.gguf> cpu|cuda` distingue estimaciones de asignaciones reales y verifica la descarga. No ejecute estas pruebas a la vez que una medición de rendimiento. Los reportes, logs y resultados de inferencia son artefactos locales; no deben incluirse en commits funcionales.
