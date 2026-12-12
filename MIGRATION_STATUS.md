# Migración arquitectónica de Alfred

Autorizada el 2026-12-03. Fuente: `C:/Users/example-user/Downloads/ALFRED_ARCHITECTURE_ROADMAP.md`.
La instrucción posterior del usuario aplaza **todo OpenRouter** hasta terminar el trabajo local de fases 1–11. Fase 8, catálogo remoto, credenciales upstream, mocks y pruebas reales: DEFERRED. No se habilita fallback remoto.

| Fase | Estado | Evidencia / siguiente paso |
|---|---|---|
| 1 Auditoría y baseline | PASS | Build CUDA exit 0; CTest 7/7; CLI 117 PASS / 3 SKIP; 36 corridas reales y limitaciones en `docs/architecture/BENCHMARKS.md`. |
| 2 Motor neutral | PASS | Build CUDA exit 0; CTest 8/8. `test_engine_contract` exit 0 en ambos GGUF: seed 0, restauración, scopes KV, exceso de contexto y cancelación. |
| 3 API /v1 | PASS | Build headless exit 0; SDK oficial 3.63.0: 13/13 PASS incluyendo ambos GGUF, tools SSE/continuación y desconexión. Legacy smoke PASS. |
| 4 Autenticación | PASS | Build exit 0; CTest 9/9; seguridad HTTP 13/13; SDK con claves persistentes 13/13. ACL, hash, rotación, expiración y RPM verificados. |
| 5 Model Manager | PASS | Build completo exit 0; CTest 10/10; API con ambos GGUF + HF metadata real 8/8. Shards, junctions, espacio, corrupción, Range, cancelación, reinicio y restauración probados. Ver `docs/architecture/MODELS.md`. |
| 6 Consola headless | PASS | CTest 11/11; build sin legacy/PDFium 8/8; consola aislada 13/13, configuración, offline, claves, cierre y persistencia. Ver `docs/architecture/SERVER.md`. |
| 7 Providers locales | PASS | CTest 12/12: router, MockProvider sin red, FIFO, cancelación y saturación. SDK oficial 13/13 con ambos GGUF; sin fallback. Ver `PROVIDERS.md`. |
| 8 OpenRouter | DEFERRED | Aplazado por instrucción del usuario. |
| 9 Uso/cuotas locales | PASS | CTest 13/13, consumo HTTP 7/7 y seguridad HTTP 13/13. Reservas, concurrencia, reconciliación, reinicio y privacidad; `USAGE.md`. |
| 10 Extracción | PASS | Server independiente CPU 10/10 y CUDA 10/10, offline; Desktop .NET 11 build exit 0; CLI 123/123 incluido Docker. Historia filtrada, backups, modelos y licencias preservados. |
| 11 Clientes/regresión | PARTIAL | Implementación local entregada: contrato cruzado 10/10, SDK 13/13, seguridad 13/13, consumo 7/7, Desktop 5/5 y scripts NVIDIA exit 0. Nexus: 2/6 en ejecución autónoma inicial; 6/6 artefactos tras reanudaciones, uno asistido; 4/6 estados finales finished. TLS entre hosts no ejecutado. Detalle en `docs/architecture/FINAL_REPORT.md`. |

## Protección de trabajo previo

- Original `3d0275a`; CLI `6940287`. Estados iniciales guardados en `docs/architecture/evidence/` de cada repositorio.
- Original: informes y evidencia sin seguimiento. CLI: dos documentos modificados y reportes/docs sin seguimiento. No se descartan ni se incluyen automáticamente en commits nuevos.
- Binario inicial y PDFium preservados en `out/architecture-baseline/` (ignorado por Git).
- No se alteran modelos, conversaciones, configuración ni credenciales del perfil real. Pruebas con `ALFRED_DATA_DIR` aislado.

## Limitaciones observadas

- Consultas CIM de CPU/RAM denegadas; usar APIs de sistema alternativas y registrar la diferencia.
- Build CUDA inicial y reintento sandbox detenidos tras no producir progreso. Fuera del sandbox, Developer PowerShell con `/nodeReuse:false`: exit 0. Aviso MSBuild de dependencias de módulos en tercero llama.cpp conservado en log.
- Skips CLI iniciales resueltos: junctions fuera del sandbox y Docker disponible al continuar. Suite final 123/123 PASS, cero skips, usando `node:22` ya instalado.
- No hay segundo host/TLS de pruebas identificado. Validación remota real pendiente, no se sustituye por localhost.
- Transporte HF validado en Windows; compilación/prueba de otros hosts pendiente. DirectURL deshabilitado por política.
- Comparativas dirigidas RNG/KV y finales realizadas: seed caliente corregida; KV reutilizado 0 en ambos híbridos. Regresión inicial investigada y LTO restaurado; no se afirma mejora universal. Ver `docs/architecture/BENCHMARKS.md`.

## Cierre de esta ejecución

Código y evidencia local guardados en commits por repositorio, sin push. No se activa un perfil de producción ni se inicia OpenRouter. El gate global de fase 11 permanece parcial por los límites de calidad autónoma documentados y la validación de red externa pendiente; no se convierte una reparación asistida o una prueba no ejecutada en PASS.

## Ampliación posterior autorizada: instaladores

El usuario solicitó después setup.exe independientes de Desktop y Server. Este repositorio añade `installer.ps1`, `scripts/build-installer.ps1` e Inno Setup en `installer/`. Instalación por usuario, entrada propia de Windows y desinstalador, DLL CUDA/Visual C++ app-local, sin modelos, claves, servicio o arranque automático. Guía en `docs/INSTALLATION.md`; pruebas de ciclo de instalación en `docs/installer-evidence/`. La evidencia histórica de fases 1–11 conserva su alcance original.
