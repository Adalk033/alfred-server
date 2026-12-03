# Pendientes y límites de validación

| Prioridad | Estado | Pendiente concreto |
|---|---|---|
| Acordado | DEFERRED | Todo OpenRouter, incluidos adaptador, catálogo, credenciales, mocks, consumo y pruebas reales. Instrucción posterior del usuario; no bloquea el alcance local autorizado. |
| Validación externa | NOT_RUN | Prueba entre dos hosts con TLS confiable: no hay segundo host/proxy/certificado preparado. Procedimiento reproducible en `alfred-server/docs/architecture/CLIENTS.md`; localhost solo prueba local. |
| Validación CLI | RESOLVED | Docker estuvo inicialmente inaccesible; al continuar estaba disponible y se ejecutaron ambos tests con `node:22` existente: suite 123/123 PASS. No se instaló, inició ni descargó Docker/imágenes automáticamente. |
| Portabilidad | NOT_RUN | Builds/pruebas Server Linux/macOS y transporte HF fuera de Windows. No se ofrecen como plataformas verificadas. |
| Calidad autónoma / contexto | PARTIAL | Nexus inicial con política correcta: 2/6 éxitos autónomos a 8K; final 6/6 artefactos válidos tras reanudación a 12K y una reparación asistida. Solo 4/6 últimos estados finished; un unverified y un error backend por contexto durante verificación. Inkling a reserva 128 agota razonamiento antes de HTML (3/3). No prometer finalización autónoma fiable de estas tareas/configuraciones. Evidencia y cronología en `phase11-agent-summary.json` e informe final. |
| Rendimiento | OBSERVED | Tokenización Inkling +0,200 ms en la repetición pareada; decode/prefill no muestran la regresión inicial >20 % tras restaurar LTO. KV reutilizado 0 en ambos híbridos; no prometer aceleración de caché. |
| Comparabilidad | UNAVAILABLE | IQ1_M histórico no está disponible: se prueba IQ1_S con sus hashes reales. No extrapolar resultados entre cuantizaciones o artefactos. |
| Operación | MANUAL | Activar perfil/credenciales de producción y migración al destino elegido son pasos operativos documentados. Se validó una copia aislada real; no se sobrescribió ni activó el perfil original. |

La extensión VS Code conserva el cliente legacy por alcance de esta migración; Desktop y CLI tienen transporte nuevo. El original y los informes previos permanecen disponibles para rollback. No se inició fase 12, publicación, nuevos instaladores, servicios ni Docker del servidor.

Los resultados detallados y cualquier gate de calidad que permanezca abierto se registran en FINAL_REPORT.md; este archivo no convierte un NOT_RUN/SKIP en PASS.
