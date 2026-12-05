# Plan de fortalecimiento de Alfred Server

Solicitud: plan de once fases y anexo Model Capability Registry, recibido 2026-12-03. Prioridad: Server independiente C++20/llama.cpp. La ejecución conserva el alcance completo; una fase solo pasa cuando existe evidencia de sus criterios. Seguimiento y resultados en [SERVER_IMPROVEMENT_STATUS.md](SERVER_IMPROVEMENT_STATUS.md).

## Orden y entregables

| Fase | Trabajo y evidencia de salida |
|---|---|
| 1. Auditoría y baseline | Inspeccionar Server y llama.cpp; commits/licencias/dependencias; hardware y GGUF con hashes/tamaños/metadatos; compilación CPU/CUDA y baseline de ambos modelos sin cambiar sus pesos |
| 2. Hardware y engine capabilities | Dispositivos reales, backend activo, RAM y VRAM total/disponible separadas; métricas ausentes como desconocidas; explicar restricciones de caché/FA/offload |
| 3. Model Intelligence | Identidad por GGUF y arquitectura/variante; perfiles versionados Inkling 2 y Qwen3.5 con fuente, revisión, límites y validación; fallback general explícito |
| 4. Resolver | Separar sampling por solicitud, contexto y carga; precedencia, valores explícitos y trazas solicitadas/efectivas; validar controles y recarga sin mutar defaults globales |
| 5. Resource Planner | Evaluar primero fit/no_alloc de la revisión integrada; estimación por grafo, reserva/RAM/GPU y comprobación posterior real; perfiles Auto/Performance/Long Context/Manual; errores controlados y sin fallback silencioso |
| 6. Contexto y KV | Híbridos/recurrentes, K/V cuantizadas, prefijos, invalidación, aislamiento, presupuesto, cancelación, cambios de modelo, memoria liberada y exceso controlado |
| 7. Templates y sampling | Jinja/tokenizer/EOG/stops/roles/tools/semillas en caliente; controles nativos específicos y razonamiento separado; identificar causa de respuestas vacías o sin terminación |
| 8. Telemetría | Tiempos monotónicos delimitados, tokens reales/prefill/decode/reutilizados, primer token y primer contenido, contexto/memoria/terminación; extensiones compatibles JSON/SSE y coste de instrumentación |
| 9. Benchmark Engine | Harness reproducible con hashes/commit/hardware/driver/fixtures/parámetros efectivos; calentamiento y repeticiones; retener fallos; comparar condiciones equivalentes y separar calidad de rendimiento |
| 10. Perfiles verificados | Matriz progresiva 4K/8K/12K/16K/Auto y superiores viables; K/V/FA/offload/batch; Qwen thinking on/off e Inkling esfuerzo real; estabilidad/calidad/memoria/terminación además de tps |
| 11. API e interoperabilidad | OpenAPI para hardware/metadatos/recomendaciones/configuración/procedencia/plan/métricas; SDK OpenAI/curl/tercer cliente, permisos/cuotas/SSE; descarga HF pequeña controlada y segundo host protegido cuando estén disponibles |

## Contratos transversales

Precedencia: restricciones administrativas > valores compatibles explícitos del cliente > preferencias persistentes del modelo > perfil específico > familia > defaults generales. Las políticas de recursos/seguridad se aplican siempre. Omitido, `0`, `false` y `-1` se distinguen. Cada parámetro expone solicitado, efectivo, fuente, razón, soporte y ciclo de vida/recarga.

El registry separa capacidad nativa, detectada, aplicada por Alfred y comprobada mediante inferencia. Controles: booleanos de thinking, modelos always-on, esfuerzo discreto/numérico y presupuestos únicamente cuando se implementan realmente. No se fabrica una capacidad mediante instrucciones genéricas. No se anuncia un interruptor off para Inkling solo por seleccionar esfuerzo mínimo.

El plan expone por separado contexto nativo, solicitado, fit estimado, asignado, efectivo por slot, usado y disponible. El resultado no_alloc es estimación; no equivale a memoria asignada. Un valor manual incompatible falla descriptivamente y ofrece alternativas. El valor aproximado 48.4K de Studio se investiga sin convertirlo en objetivo.

Las mediciones conservan intervalos del motor separados de la latencia del cliente; los tokens salen del tokenizer/contadores, nunca de caracteres o fragmentos SSE. No se atribuye mejora a KV si `tokens_reused == 0`. La memoria global de GPU, la del proceso y la estimación se etiquetan separadamente.

## Gates de ejecución

1. Congelar fuente/binario baseline y registrar condiciones antes de cambios que afecten rendimiento.
2. Integrar cada conjunto con pruebas de contrato, compilación y suites CPU/CUDA apropiadas, conservando cambios ajenos.
3. Correr inferencia real con ambos GGUF y conservar errores, timeout/OOM, respuestas truncadas y sin contenido.
4. Resolver comparabilidad de fixtures/configuración antes de extraer conclusiones de optimización.
5. Revisar evidencia y límites por fase; mantener PARTIAL cuando no se haya demostrado aceptación.

El hardware de referencia solicitado es RTX 5070/12 GB VRAM y 32 GB RAM/Windows; los ensayos registran lo observado. Modelos: `Inkling-2-Mini-UD-IQ1_S.gguf` y `Qwen3.5-9B-Q5_K_M.gguf`. IQ1_M histórico no se usa como sustituto. Se conservan archivos en sitio y no se descargan pesos innecesarios.

## Límites y coordinación

Sin reescritura del backend, dependencias Python obligatorias, entrenamiento, nuevos motores, OpenRouter, UI nueva, instaladores ni despliegue público. Desktop/CLI solo admiten adaptación mínima si se demuestra incompatibilidad. No modificar firewall/puertos públicos automáticamente. Segunda máquina ausente se registra pendiente, nunca como localhost validado entre hosts.

El plan solicita agentes especializados: coordinación integra trabajo de motor/hardware/modelos/rendimiento y QA, evitando ediciones simultáneas del mismo componente. El coordinador revisa implementación y pruebas antes de aceptar fases.

Referencias: [cierre heredado](architecture/FINAL_REPORT.md), [benchmarks heredados](architecture/BENCHMARKS.md). Estos informes históricos no cuentan como pruebas nuevas hasta reproducirlos.
