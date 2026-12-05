# Estado de estabilización de Alfred Server

Fecha: 2026-12-04, America/Mexico_City. Estado global **PARTIAL**. Informe activo: [FINAL_REPORT.md](FINAL_REPORT.md). Los reportes anteriores se archivaron con hash en `../out/stabilization/prior-*.md`; evidencia nueva local e ignorada, evidencia histórica intacta46/46.

Implementación local en `codex/inference-hardening`: ocho commits desde44c9a10 hasta53de8c6, diagnóstico de apagado en e0be624 y cierre documental. Sin push. Revisiones de configuración en cola, trazabilidad de carga, null, contadores reales de prefill y snapshots tras cancelación corregidos. C++20/llama.cpp conservados; modelos originales intactos y Unsloth limpio de solo lectura.

CPU/CUDA12/12 cada uno; motor real ambosGGUF/ambosbackends; capacidades46/46, SDK13/13, curl12/12, scheduler42/42, seguridad13/13, cuotas7/7, ModelManager7/7, CLI2/2. Consola12/13 inicial por salida no limpia, seguida de tres repeticiones13/13: causa intermitente pendiente, sin declarar fix. Generación Q8 yQ4:36/36 y36stop por formato. Comparación pareada cinco muestras sin aceleración general demostrada.

Contexto con fixture correcta: Inkling30299tokens en32768/Q4/U128 (prefill138s; timeout180s), Qwen118393 en128000/FP16 (prefill44,4s). No confundir con contexto nativo ni asignacionesLongContext. U512/FP16/8K confirma mejora localizada de prefill frenteU256; candidatos y condiciones en informe y `recommended-candidates.json`, sin modificar perfiles reales.

| Fase | Estado en este corte | Límite concreto |
|---|---|---|
| 1. Estado/línea base | PASS local | Integridad, revisiones, pesos, binarios y suites base identificados; sin disco frío certificado. |
| 2. Contextos largos | PASS acotado | Progresión prevista hasta Inkling32K y Qwen128000 completada con fixtures; máximos reales30299/118393. No es calidad universal ni certificación a capacidad nativa. |
| 3. Perfiles | PARTIAL | Candidatos vinculados y medidos, U512 confirmado; falta registro/selección automática de perfiles calibrados e invalidación persistente de esa calibración. Auto/Performance aún pueden coincidir. |
| 4. KV | PARTIAL | Causa y casos compatibles demostrados; checkpoints recurrentes no implementados. |
| 5. Cachés | PASS acotado | FP16/Q8/Q4 comparadas a igual contexto; Q8/Q4_16K12/12 cada una y generación real36/36 por formato. Long32K/Q4 comprobado; no certificación de calidad general. |
| 6. Resolver | PASS en alcance soportado | Precedencia, zero/false/null, revisión en cola, trazas y recomendaciones públicas compatibles verificados; no se anuncian controles no implementados. |
| 7. Flash Attention | PARTIAL | Getter público ausente y unknown correcto; Auto/On/Off comparados sin atribuir kernel activo ni beneficio universal. |
| 8. Razonamiento | PARTIAL | Controles y límites comprobados en tareas acotadas; presupuesto nativo separado no implementado y no hay calidad universal por nivel. |
| 9. Telemetría | PARTIAL | Snapshot de cancelación corregido y reproducido; falta coste aislado de instrumentación y picos/tokens no observables. |
| 10. Scheduler/estabilidad | PARTIAL |42/42 clientes concurrentes más pruebas FIFO/cuotas/revisión; no soak prolongado ni múltiples slots, estos últimos DEFERRED. |
| 11. Benchmark | PASS acotado | Warmups, tres repeticiones exploratorias, cinco para finalistas y base/final, hashes y fallos preservados. Sin significancia estadística ni control térmico estricto. |
| 12. Interoperabilidad | PARTIAL | SDK/curl/CLI locales pasan; GUI de tercero y segundo hostHTTPS BLOCKED por entorno no preparado. Procedimiento entregado sin tocar red. |
| 13. Documentación/cierre | PARTIAL | Reporte, docs y manifiesto cerrados; fallo intermitente de salida limpia pendiente de causa aunque tres repeticiones pasan. Sin push ni incorporación de archivos previamente excluidos. |

Pendientes: calibración automática persistente de perfiles; checkpoints híbridos; observaciones no disponibles; soak y comprobaciones externas. No se instalaron proxies ni se cambió firewall. Modelos, estados y secretos permanecen locales. Se conserva la modificación previa del usuario en `tests/final_inference_benchmark.py` y todos los benchmarks/reportes previamente excluidos.
