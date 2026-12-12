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
