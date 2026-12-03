# Model Manager y descargas

La autoridad de modelos es Server. Desktop y CLI consumen IDs de registro; nunca convierten un ID en un path. Los dos GGUF originales se importaron en perfiles de prueba **en sitio**, con sus SHA-256 de baseline, sin copiar ni modificar pesos. Registro y claves sobreviven al reinicio. La ruta HTTP neutral usa defaults GGUF válidos, defaults administrativos por modelo y overrides efímeros del request.

## Rutas implementadas

| Método y ruta | Scope / comportamiento |
|---|---|
| GET `/api/v1/models` | models:read; metadatos filtrados por modelos permitidos. Estado del motor solo con system:read. |
| GET `/api/v1/models/{admin_id}` | models:read; admin_id opaco `mdl_…`, sin barras. Paths internos no se devuelven. |
| POST `/api/v1/models/import` | models:manage; `{id:"local/…",path:"ruta absoluta del servidor"}`. Registro idempotente, sin copia. |
| DELETE `/api/v1/models/{admin_id}` | models:delete; elimina registro por defecto. `?delete_file=true` permite borrar solo archivos administrados descargados por Server. Originales importados siempre se conservan. |
| POST `/api/v1/models/{admin_id}/load` o `/unload` | models:manage; espera solicitudes activas antes de cambiar/liberar recursos. Unload de A no descarga B. |
| PATCH `/api/v1/models/{admin_id}/settings` | models:manage; defaults de sampling y recursos validados. Revisión nueva invalida carga/configuración anterior. |
| GET `/api/v1/catalog/search?query=…` | models:download; consulta explícita a HF, máximo 20 repositorios. |
| GET `/api/v1/catalog/files?repo=owner/name&revision=main` | models:download; resuelve revisión a commit inmutable, enumera GGUF, tamaño, hash LFS si existe y licencia disponible. Primeras 1000 entradas, límite declarado; un conjunto dividido incompleto se rechaza. |
| POST `/api/v1/models/download` | models:download; `{id,repo,filename,revision?}`. 202 + job persistente. DirectURL está deshabilitado; no se admiten URLs arbitrarias. |
| GET `/api/v1/downloads` o `/{job_id}` | models:download; jobs propios, o gestión con models:manage, siempre sujetos a allowed_models. |
| POST `/api/v1/downloads/{job_id}/pause`, `/resume`, `/cancel` | models:download + propiedad/gestión; acciones explícitas. Progreso por polling; no se publica un endpoint SSE de jobs ficticio. |

Los permisos se comprueban antes de inspeccionar archivos, cargar modelos o consultar HF. Los IDs de inferencia `local/…` y administrativos `mdl_…` tienen funciones distintas. No se infieren capacidades de herramientas por nombre: son desconocidas hasta verificar el template mediante el motor. Templates y arquitectura proceden del GGUF. Cuantización se obtiene del file_type del artefacto.

## Archivos y recuperación

Server solo importa desde `models/` propio y raíces aprobadas localmente con `--import-root <directorio-absoluto>`. `--model local/id=archivo-absoluto.gguf` aprueba explícitamente su directorio durante la transición. Las raíces aprobadas se conservan; no existe endpoint para habilitar cualquier path. Se rechazan traversal, symlinks y reparse points, incluidos junctions reales en pruebas Windows. La ruta de un Desktop remoto no representa una ruta del servidor; no hay upload remoto nuevo.

Se validan encabezado, versión, límites de metadatos, arquitectura, offsets y tamaño de tensores antes de registrar. Se calcula SHA-256 completo, tamaño y mtime; si el archivo cambia, hay que importarlo nuevamente y la revisión invalida el modelo cargado. Hash local acredita identidad, no autenticidad del origen. Para shards se requiere el primero y el conjunto completo con nombres, índices, arquitectura y conteo coherentes. Hay hashes por archivo; el hash agregado es SHA-256 de sus hashes ordenados, identificado explícitamente como tal.

Jobs: queued → downloading → completed, o paused/failed/cancelled. Cancelación/pausa de un job activo se hace efectiva cuando se cierra el flujo; no se anuncia cancelado antes de limpiar los parciales propios. La publicación final es un commit: una cancelación que llega después se rechaza como tardía. Al reiniciar, jobs interrumpidos/encolados pasan a paused y requieren resume explícito; no hay tráfico automático. Bytes se reconcilian con los parciales reales.

Descargas en `downloads/partial/<job_id>/`, fuera de las raíces importables. Se comprueba espacio, rango, ETag fuerte, tamaño, hash upstream si está disponible y estructura GGUF. Range se utiliza solo con identidad fuerte; un 200 en lugar de 206 reinicia el parcial y lo registra; un cambio de ETag/rango se rechaza. Se publican todos los shards juntos por rename del directorio; solo después se registra el modelo. Los originales no se sobrescriben. Repetir un job pendiente no duplica transferencias; un artefacto conservado se reutiliza al restaurar su registro; uno eliminado puede descargarse nuevamente.

Un proceso por directorio de datos mediante lock del SO. SQLite WAL, migraciones transaccionales y backup online con quick_check antes de actualizar schema existente. Binarios separados de datos. Cerrar Desktop no interrumpe un job del servidor.

## Red

HTTPS nativo WinHTTP con validación del SO, sin proxy implícito, cookies ni autenticación automática de Windows. Solo orígenes HF autorizados, redirects manuales acotados y controlados. DNS privado/loopback/metadata y peer IP privado se rechazan; HF_TOKEN solo se envía al host base, nunca se copia a CDN ni se guarda en DB/config. No se registran URLs firmadas. HF gated conserva sus requisitos de autenticación/licencia: no se eluden.

Referencias consultadas el 2026-12-03: [HF Hub API](https://huggingface.co/docs/hub/api), [descargas y revisiones](https://huggingface.co/docs/huggingface_hub/package_reference/file_download), [opciones WinHTTP](https://learn.microsoft.com/en-us/windows/win32/winhttp/option-flags), [peer IP de WinHTTP](https://learn.microsoft.com/en-us/windows/win32/api/winhttp/ns-winhttp-winhttp_connection_info). El transporte HF de esta etapa está validado en Windows; otros hosts no se presentan como verificados.

## Evidencia

Los recursos por modelo admiten también `n_threads_batch`, `flash_attn` (-1 automático, 0 desactivado, 1 activado), `offload_kqv`, `use_mmap`, `use_mlock` y `cache_type_k/v` (`f16`, `q8_0`, `q4_0`). Se validan antes de persistir y se aplican en la siguiente carga/revisión, separados del sampling por solicitud. La disponibilidad efectiva depende de arquitectura/backend; una estimación no certifica una combinación de kernels. Tests negativos incluyen enteros fuera de rango para evitar conversiones con wrap.

- `tests/test_model_manager.cpp`: fixtures HTTP loopback, cortes reales, Range, ETag, corrupción, espacio, pausa/cancelación, duplicados, shards, junctions y reinicio sin requests implícitos.
- `tests/test_server_security.cpp`: lock exclusivo y migración con backup verificado, además de secretos y permisos.
- `tests/model_contract.py`: dos GGUF reales, hashes iguales a baseline, carga/unload, defaults por modelo, negativos y persistencia. Catálogo HF real opcional con `ALFRED_TEST_HF=1`; no descarga pesos.
- Resultados en `evidence/phase5-models-final.json`; comandos/logs de compilación y CTest en `evidence/phase5-*.log` (artefactos locales ignorados por Git).
