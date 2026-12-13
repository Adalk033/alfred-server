# Continuidad de Alfred Server y Desktop

Leer MASTER_PROGRESS.md, docs/CONTINUATION_1212_TLS.md y docs/CONTINUATION_1212.md en ese orden. El seguimiento conserva las 18 fases. Estado general PARTIAL. La sesión no cambió la instalación, las reglas de red, los almacenes de confianza ni los pesos. No se hizo push. Mantener la ejecución individual y pedir autorización para cambios de configuración del equipo.

## Identidad y pruebas

- Server partió de 992e46d. d20a2f0 incorporó las comprobaciones de auxiliares. 8982cfb cambió la clasificación de calibraciones. 90adcd3 corrigió la cola recurrente. 1cad1f7 agregó el listener TLS. 100cee9 contiene la sonda posterior a PLE previa a la corrección de presupuesto. cbe1a78 amplió las pruebas TLS y 6230ce7 registró la matriz MTP.
- Desktop 56e79cc agrega estado y edición local para el siguiente inicio. CLI y el checkout de Unsloth quedaron sin cambios de código. Se obtuvo la etiqueta oficial v0.1.934-beta.
- Las compilaciones Release están en cmake-build-local-cpu y cmake-build-server-cuda. Se usaron los directorios de fuentes ya presentes y ALFRED_TLS_ROOT apuntando a out/openssl-3.5.10. Comprobar docs/architecture/evidence/native-builds.json antes de comparar mediciones. No usar un build sin la opción para validar el listener.
- No subir out, claves, certificados, logs de proceso o GGUF. Los auxiliares descargados bajo out/dflash2 son reproducibles a partir de la revisión y hashes registrados. No reimportarlos como modelos de chat.

## Siguiente trabajo sobre las fases existentes

1. Mantener generación convencional por defecto. Antes de integrar DFlash2 en el motor, demostrar el contrato del objetivo mediante tareas variadas, controlar memoria del auxiliar y su identidad en Model Manager, comprobar equivalencia de muestreo y cubrir rechazo, cancelación y aislamiento. Las sondas no se distribuyen con Server.
2. Validar el selector contra candidatos múltiples, ampliar las cargas de calibración y volver a medir las siete familias. No extrapolar la velocidad de copia JSON a prosa ni combinar métricas de HTTP con speculative-simple.
3. Comprobar restauración simultánea de objetivo y auxiliar antes de habilitar checkpoints especulativos. Siguen pendientes MoE, kernels, contextos largos y fallos de publicación de archivos.
4. HTTPS sigue optativo. Faltan revisión de permisos efectivos de claves importadas, ciclo de certificados en UI, inventario de interfaces, rotación en vivo y pruebas negativas adicionales. Se confirmó desde macOS el handshake TLS 1.3 con SAN válido, HTTP 200 en /health, el catálogo y la conexión de Studio. Falta comprobar la inferencia y SSE desde Studio. Consultar [acceso privado](docs/private-network/README.md). No activar LAN por iniciativa propia.
5. Repetir pruebas de clientes reales, matriz de seguridad, validación visual y estabilidad prolongada. El procedimiento local y rollback están en docs/private-network/README.md.

## 2026-12-12 · Contexto automático · PARTIAL

Objetivo actual: reproducir la terminación prematura de Auto al encontrar una calibración corta. Continuar con docs/CONTINUATION_1212_CONTEXT.md y la evidencia context-1212.json. No cambiar instalación ni red. Repositorios main limpios al inicio: alfred-server 25525b91, alfred-desktop 0b274aee, alfred-cli 90ff1633, unsloth 7f026a4a (solo lectura). llama.cpp 1579b02545274244eb159d204218d8dfab37baf0. El binario instalado coincide con el CUDA anterior. El ajuste persistente quedó inaccesible incluso tras elevar la lectura.

Cambio local en src/app/llm_engine.cpp, tests/calibration_contract.py, tests/advanced_inference_validation.py, tests/context_estimates.py y en Desktop, AlfredApiClient.Server.cs y tests/ClientContract/Program.cs. Se mide primero el ajuste actual en Auto. Con Llama CPU, la calibración de 1024 ya no impide recomendar 131072. No confundir la estimación con validación a alta ocupación. CTest CPU y CUDA 11/12 dentro del sandbox y model_manager 1/1 en cada backend fuera por la unión de directorios. ClientContract Release pasó. Usar --parallel 1 en MSBuild. Fases 1–14 y 16–18 PARTIAL, 15 DEFERRED para la Mac. Próximo paso: verificar los resultados de 16384 y la recuperación de Qwen3.5 y continuar la matriz sin habilitar especulación automática.

Cierre del bloque de contexto. Llama CPU calibrado a 16384 reprodujo 16384 antes y recomendó 131072 después. CUDA Qwen3.5 e Inkling 12/12 al 25 %. TLS CPU 23/23. Binarios finales CPU b8c5a756… y CUDA 65e2d494… con hashes completos en docs/architecture/evidence/context-1212.json. Ver docs/CONTINUATION_1212_CONTEXT.md para comandos, rollback y siguientes ocupaciones. Las pruebas largas de esta compilación no se iniciaron.
