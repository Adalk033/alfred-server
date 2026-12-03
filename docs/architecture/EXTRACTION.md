# Extracción física

Fuente `df8137a3ac9d85e9c1ed4e543896b829eef14c82`. `git-filter-repo 2.47.0` ejecutado exclusivamente en clones nuevos `--no-local`; original y remotos sin reescritura. Destinos comprobados con solo `.git` e historia vacía antes de poblarlos. Rama local `codex/architecture-extraction` en ambos. Ningún push ni creación de remoto.

Server conserva 70 commits pertinentes (tip filtrado `901382f1bfe008f9e5dbe9748b51fc845a69dd27`); Desktop conserva 80 (`b8e281095496fe370e189f9cace82986a6f6f28d`). Inventario exacto: `evidence/extraction.json`; mapas de commits adjuntos. La fase posterior elimina ramas transitorias legacy únicamente del CMake extraído. Original con adaptador legacy y tres pruebas de datos permanece disponible para rollback.

Server: motor neutral, administración, API, providers, scheduler, consumo, headers utilizados, tests independientes y documentación de contrato. Sin PDFium, WinUI, DBManager, ConversationManager ni herramientas de cliente. Desktop: UI WinUI .NET 11, assets y servicios administrados, licencia y global.json; sin motor ni fuentes C++. CLI conserva su repositorio e historial actuales; Extension no se modifica.

Dependencias externas siguen fijadas a los mismos commits; para builds offline de esta máquina se copiaron sus fuentes/licencias a `alfred-server/out/dependencies`, ignorado. Los builds independientes resuelven únicamente rutas internas de ese checkout. No se copian cachés binarios del original como sustituto de compilación. Scripts manuales independientes, presets CPU/CUDA de referencia y notices por destino. Scripts originales NVIDIA/instalación permanecen intactos; no se crea instalador, servicio o pipeline de publicación nuevo.

Herramienta de migración idempotente y rollback en Desktop `scripts/migrate-profile.py` / `docs/MIGRATION.md`. Verifica SQLite y hashes, conserva origen, exporta datos del cliente protegidos por DPAPI y no copia pesos. Pruebas usan fixtures aislados; la importación del perfil real se trata con el cliente migrado para comprobar lectura, sin imprimir contenido privado.

Versionado: Server 1.0.0, contrato HTTP v1/OpenAPI 1.0.0; Desktop conserva .NET 11 y se versiona independientemente; CLI conserva su versión y adoptará contrato v1 en fase 11. Fixtures/OpenAPI se copian como snapshots de contrato, sin importaciones desde carpetas hermanas. Las 7 pruebas CUDA originales se conservan: 4 de motor/utilidades en Server, 3 de conversación/config/encriptación permanecen en el original y se cubren también al migrar el almacén del cliente.
