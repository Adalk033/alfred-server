# Cierre técnico de arquitectura — 2026-12-03

## Alcance y estado

Implementación local de fases 1–7 y 9–11 entregada en repositorios independientes. Fase 11 tiene estado **PARTIAL**: regresiones y contratos locales pasan, pero los ensayos de calidad autónoma y la red entre hosts no justifican un PASS global. OpenRouter completo (fase 8, catálogo, credenciales, mocks y pruebas) queda DEFERRED por instrucción posterior del usuario. No se inició fase 12.

## Resultado implementado

- Server C++20 independiente, CPU/CUDA, sin WinUI, PDFium, personalidad, historial o herramientas ejecutables. API Chat Completions JSON/SSE y administración separada; OpenAPI implementado, no endpoints de relleno.
- Motor neutral con sampling por request, seed 0, restauración, scopes de caché, contexto explícito, stops, cancelación y FIFO acotada. Router LocalProvider sin fallback remoto.
- Claves propias hasheadas, ACL, bootstrap, scopes, permisos por modelo, rotación/revocación/expiración, RPM, concurrencia y cuotas transaccionales. Uso real del tokenizer; sin prompts/secretos en contabilidad ni costo upstream inventado.
- Model Manager: registro en sitio de ambos GGUF, validación, raíces aprobadas, recursos/defaults por modelo, jobs HF durables, Range/ETag/hash/shards, cancelación y protección SSRF. Offline falla antes de red; no se descargaron ni duplicaron los pesos existentes.
- Desktop .NET 11 independiente: perfiles y claves DPAPI vinculadas a conexión, historial/memoria/preferencias del cliente, PDFium local, API administrativa para modelos/keys/jobs/recursos y cierre sin detener Server. Preferencias y recursos se aplican por separado. Conteo exacto del borrador cuando está disponible.
- CLI 0.5.0: transporte Bearer `/v1`, SSE y errores, historial de cliente, herramientas/permisos/journal/validadores conservados. Saludos sin lecturas de proyecto. Reserva efectiva limitada por conteo exacto sin quitar mensajes ni cambiar defaults de Server. Legacy solo por opt-in.

## Validación reproducida

| Comprobación | Resultado / evidencia |
|---|---|
| Original CUDA | 13/13 CTest; `phase11-original-tests.log` en original. |
| Server independiente | CPU 10/10 y CUDA 10/10; `phase11-*-lto-build.log`. |
| Motor con GGUF reales | Ambos exit 0: neutralidad, seed/restauración, aislamiento, exceso de contexto y cancelación; `phase11-engine-final.json`. |
| SDK OpenAI 3.63.0 | 13/13; `phase11-sdk-final.json`. |
| Tres clientes / dos GGUF | 10/10 en `phase11-cross-clients-final-release.json`, claves distintas y servicios reales de Desktop/CLI. Usa CLI `144187d`; `266109b` añade diagnósticos, con suite completa repetida. |
| Seguridad HTTP | 13/13; `phase11-security.json`. |
| Consumo/cuotas HTTP | 7/7; `phase11-usage-final.json`. |
| CLI completo | 123/123 PASS, cero skips, incluido Docker real; `phase11-cli-tests-docker.log` en CLI. |
| Desktop | Build .NET 11 exit 0; 5/5 contrato local, migración y QA visual en su repo. |
| Script NVIDIA original | Exit 0, validación `sm_120a`, WinUI y portable; sin `-Installer`. Dos warnings CS0252 heredados permanecen solo en UI original; corregidos en Desktop extraído. |
| HF | Fase 5: 8/8, metadatos reales opt-in y dos GGUF existentes; sin descargar pesos. |

La correspondencia de los 7 tests CUDA originales y los 120 del CLI está en VALIDATION.md. No se convierten compilaciones, mocks o skips en inferencia real.

## Benchmarks e investigación

Todos los intentos se conservan, incluidos errores. La primera comparación detectó pérdida de `/GL` al extraer el motor. Se restauraron `/GL` y `/LTCG`, recompiló y repitió el mismo harness: Inkling mediana decode 67,367 → 65,231 tokens/s (−3,17 %), prefill 322,831 → 346,759 ms (+7,41 %). Qwen 39,479 → 56,797 tokens/s y prefill 78,222 → 76,972 ms; respuestas/longitudes distintas impiden afirmar mejora universal. Tokenización Inkling +0,200 ms; rangos superpuestos. Método, límites y distribuciones en BENCHMARKS.md y `phase11-paired-summary.json`.

RNG dirigido: antes seed 1235 en caliente conservaba la anterior; después se aplica sin recarga en ambos modelos. KV reutilizado 0 en estos híbridos: no se afirma aceleración de caché. Memoria muestreada prácticamente igual; picos muestreados y frecuencia en `phase11-rng-kv-summary.json` de Server. IQ1_M histórico no está disponible y no se mezcla con IQ1_S.

API neutral con reserva 128: 36/36 protocolo, 33/36 criterios de contenido; los tres fallos son HTML de Inkling, `length` sin contenido visible al gastar la reserva en razonamiento. Seis casos dirigidos de seed 0, truncamiento real y stop solicitado pasan. Los tokens son los del motor, incluidos razonamiento/control.

## Agente y límites de los ensayos

Programación `uniqueSorted`: seis ejecuciones reales válidas (tres por modelo) con verificación Node. Corrección del archivo existente `sumPositive`: seis de seis, cliente exit 0 y verificación autorizada ejecutada (`phase11-agent-bugfix.json`). Truncamiento real de un token y reanudación del literal: dos modelos, una sola escritura confirmada por journal (`phase11-agent-recovery-final.json`). En texto libre el cliente puede informar `unverified`; la comprobación externa demuestra bytes exactos y ausencia de efectos duplicados, sin inventar verificación semántica del runtime.

Los ensayos anteriores de Nexus se conservan por condición. Reserva 1536 truncó los seis intentos. El perfil 16K llegó a 11863 MiB de dispositivo y produjo timeout: fue detenido como condición fallida, sin presentarlo como benchmark satisfactorio. Con 8K aparecieron errores por reserva fija de salida; se corrigió el cliente para consultar conteo exacto. También se corrigió un error del harness: ofrecía verificadores JavaScript no aplicables a la fixture HTML. Los resultados con esa política no son evidencia válida de fallo del producto y no se usan para certificar calidad. La repetición usa únicamente el comando HTML `check-nexus` como verificador disponible, además de los controles internos y la evaluación externa del artefacto; no se afirma que el modelo siempre invoque ese comando.

La primera repetición con política correcta terminó 2/6; los cuatro pendientes conservaron iconos/enlaces inválidos o agotaron contexto. Se detectó y corrigió otra causa de recuperación: el cliente conservaba la guía de una reserva efectiva de 12–73 tokens después de crear una conversación nueva. Ahora distingue agotamiento de contexto y presupuesto de salida, manteniendo el comportamiento legacy. Los diagnósticos de HTML identifican código Unicode, elemento, línea y atributos; la búsqueda aclara que `path` es un directorio y crear un archivo existente remite a edición segura.

Se reanudaron únicamente los pendientes, conservando restricciones y todos los intentos. La condición 12K produjo otros dos artefactos válidos. La siguiente reanudación dejó cinco válidos; el sexto necesitó una nueva petición explícita de reparación con los hallazgos del verificador. Esa reparación asistida terminó con exit 0 y comprobación autorizada. **La comprobación externa final pasa 6/6 artefactos, pero no equivale a 6/6 éxitos autónomos**: cuatro estados finales `finished`, uno `unverified` por criterios subjetivos no probados y uno con error de backend al verificar en contexto agotado después de guardar un artefacto válido. No se eliminan estos fallos ni se fuerza la etiqueta de éxito.

| Modelo / repetición | Artefacto final | Último estado del cliente | Condición final |
|---|---|---|---|
| Inkling 0 y 1 | PASS ambos | finished | Ejecución autónoma inicial, 8K |
| Inkling 2 | PASS | unverified | Reanudación, 12K |
| Qwen 0 | PASS | finished | Reparación asistida explícita, 12K |
| Qwen 1 | PASS | finished | Reanudación, 12K |
| Qwen 2 | PASS | backend | Reanudación, 12K; exceso de contexto en verificación posterior |

`phase11-agent-summary.json` conserva la cronología por caso, hashes SHA-256 y una nueva evaluación de los seis archivos con la fixture original. Se regenera sin inferencia mediante `python scripts/summarize-agent-regression.py --cli-root <checkout-cli>` en Server. El evaluador prueba restricciones deterministas de HTML, no toda calidad visual o semántica. Los cambios de contexto y la asistencia se reportan por separado; no constituyen una comparación estadística ni sustituyen el grupo autónomo inicial.

Las primeras carpetas temporales del sandbox se eliminaron al cerrar el proceso, impidiendo una reanudación posterior; se registra WinError 267, no un fallo de inferencia. El harness actual conserva workspaces, políticas, journals y transcripciones en `alfred-server/out/agent-regression/`, fuera de Git, y permite parada controlada mediante el archivo indicado en cada reporte. No se borran requisitos ni se fuerza éxito para obtener un PASS.

## Datos, trazabilidad y operación

Historia filtrada desde `df8137a3ac9d85e9c1ed4e543896b829eef14c82`: 70 commits pertinentes Server y 80 Desktop, sin reescribir el original ni publicar remotos. Commit maps y manifiesto en EXTRACTION.md. Implementaciones principales: Server `3b393da`, Desktop `dacd06e`/`98c187a`, CLI `7bb8038`/`271623c`/`6b1fd7b`/`144187d`/`266109b`; commits posteriores cierran evidencia/harness.

La migración real se verificó en una copia aislada: 60 conversaciones, 122 mensajes y 7 ajustes, base original sin cambios y cero copias de modelos. No se activó ni sobrescribió el perfil real. DPAPI es del usuario Windows; conservar origen y clave para rollback. Los informes previos y cambios ajenos del usuario siguen fuera de los commits nuevos.

Guías: Server README y docs/architecture/{SERVER,API,MODELS,USAGE,CLIENTS}.md; Desktop docs/{CONNECTION,MIGRATION,QA}.md; CLI docs/SERVER_V1_CONNECTION.md. Compilan sin fuentes de repositorios hermanos. Server/cliente se instalan/configuran manualmente; no se desplegó un servicio ni se publicó un paquete global.

## Validación externa pendiente

No hay segundo host con TLS confiable preparado: procedimiento reproducible en CLIENTS.md de Server. Localhost se reporta únicamente como prueba local. Docker estuvo inicialmente inaccesible, pero al continuar estaba disponible y sus dos tests reales pasaron con la imagen Node 22 ya instalada, sin descargas. Linux/macOS del Server no se presentan como plataformas probadas. OpenRouter sigue aplazado. TECHNICAL_DEBT.md registra los límites explícitamente.

El original conserva `evidence/phase11-final-qualification.json`, con comprobación de 11 suites registradas, estado parcial y hashes de documentos/resultados. Regenerar desde el original con `python scripts/verify-final-evidence.py`: valida evidencia existente, sin lanzar otra inferencia ni recalcular hashes de los GGUF. Los hashes corresponden a los bytes de los archivos del workspace al generar el manifiesto.
