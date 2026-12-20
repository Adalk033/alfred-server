Alfred Server 1.0 — instalación Windows x64
=========================================

El setup instala Alfred Server para tu usuario en:
%LOCALAPPDATA%\Programs\Alfred Server
También lo registra en Aplicaciones instaladas y crea un grupo en Inicio.
El acceso directo de escritorio es opcional. El Server es una aplicación de
consola: el acceso directo lo ejecuta en primer plano, sin servicio ni autostart.

Este paquete CUDA sm_120a está preparado para la RTX 5070 de referencia.
Incluye sus DLL CUDA 13.5 y Visual C++; requiere un driver NVIDIA compatible.
No incluye modelos GGUF, claves, conversaciones ni datos del perfil anterior.
No modifica firewall, PATH global, drivers ni la aplicación Alfred original.

Primera configuración (con el Server cerrado)
--------------------------------------------
Abre PowerShell y ejecuta:

$server = "$env:LOCALAPPDATA\Programs\Alfred Server\alfred-server.exe"
& $server config init --backend cuda --offline
$bootstrap = & $server keys bootstrap | ConvertFrom-Json

Guarda $bootstrap.key en tu almacén seguro. El secreto solo se entrega una vez;
no lo pegues en comandos, capturas, logs ni archivos del proyecto. No ejecutes
bootstrap sobre un almacén que ya tenga claves. La instalación no crea claves.
Si config init indica que la configuración ya existe, conserva esa configuración.

Después inicia Alfred Server desde Inicio o ejecuta:
& $server serve

Datos persistentes: %LOCALAPPDATA%\AlfredServer, fuera del directorio instalado.
No es necesario ejecutar Server o Desktop como administrador. Si aparece
`configuration_unavailable: Cannot read server configuration` y la ejecución
elevada funciona, consultar `architecture/WINDOWS_DATA_ACCESS.md`: las versiones
anteriores usaban una ACL dependiente del propietario. Conservar los datos y
usar el ejecutable corregido junto con una reparación explícita del perfil.
La API escucha por defecto en http://127.0.0.1:8080; Chat Completions en /v1.
Antes de usar un GGUF existente, añade su carpeta a import_roots en server.json
o usa --import-root al arrancar; regístralo mediante la API o consola autenticada.
Los modelos existentes no se descargan, copian ni importan automáticamente.
Conecta Desktop/CLI con claves de consumo separadas y el modelo registrado.
La guía completa SERVER.md permanece en el repositorio del producto.

Actualizar o desinstalar
-----------------------
Cierra el Server de forma ordenada (Ctrl+C) antes de actualizar/desinstalar.
El setup no fuerza el cierre de un servidor compartido. Ejecutar de nuevo el
setup actualiza esta misma aplicación. Desinstalar desde Windows elimina solo
los archivos instalados: conserva %LOCALAPPDATA%\AlfredServer y los GGUF.

Generar el setup desde el repositorio
-----------------------------------
.\installer.ps1 -OfflineDependencies
Opciones: -SkipBuild para un Release ya validado; -InnoCompiler C:\ruta\ISCC.exe;
-VisualStudioRoot para otra instalación VS; -Backend cpu para paquete sin CUDA.
-BuildDirectory para otro directorio de compilación; -LlamaSource para un checkout
del commit exacto fijado. Se detectan automáticamente los checkouts compatibles
de out/dependencies/llama_cpp*. Una caché antigua no autoriza usar otro runtime.
Sin -OfflineDependencies se reactivan las actualizaciones FetchContent; con él
se exige una fuente local compatible. Los ejecutables Release quedan dentro
del directorio de compilación, sin reutilizar redirects antiguos de benchmarks.
Inno Setup 6/7 debe estar disponible. No se descarga automáticamente.
Salida: out\installers\<ejecución>\Alfred-Server-v1.0.17-win-x64-*-setup.exe
Incluye package-manifest.json (hashes del payload) y setup.exe.sha256.
Los binarios generados no están firmados con certificado de publicación.
