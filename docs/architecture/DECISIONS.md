# Decisiones de migración

## ADR-001 — Transición aditiva
Conservar ejecutable y API legacy para proteger clientes durante fases 2–9. Añadir un servicio neutral que use `LLMEngine` directamente. No heredar `AlfredCore` ni usar su constructor de prompts en `/v1`. Extraer físicamente después del gate headless.

## ADR-002 — Contrato explícito
Chat Completions JSON y SSE, herramientas generadas y ejecutadas solo por cliente. Parámetros no soportados se rechazan. Distinguir ausente/null/cero por campo; no mutar defaults durables. Precedencia: límites del servidor > request > defaults de modelo > servidor. `max_tokens` es alias; ambos presentes se rechazan para evitar ambigüedad.

## ADR-003 — Aislamiento y recursos
Una generación local activa por motor inicialmente, cola acotada y cancelable. KV aislada por ID de clave/modelo; nunca compartir contenido entre credenciales. Sampling y estado temporal se aplican/restauran bajo el lock del motor. No prometer determinismo entre versiones/GPU.

## ADR-004 — OpenRouter aplazado
Instrucción directa del usuario el 2026-12-03: aplazar **todo** OpenRouter hasta finalizar fases 1–11. No implementar adaptador, catálogo, credenciales, mocks ni pruebas reales durante estas fases. Contabilidad remota pendiente; seguridad y cuotas locales continúan.

## ADR-005 — Datos existentes
No editar el perfil real. Registro de GGUF en sitio solo bajo raíces aprobadas por el administrador. Borrado del registro y eliminación física son acciones distintas. No borrar pesos originales durante migración. Backups se validan antes de aplicar migraciones.

## ADR-006 — Clientes y secretos
Desktop guarda historial, memoria, preferencias y claves mediante DPAPI del usuario y ACL protegido. Cada secreto de perfil incluye la URL normalizada para impedir enviarlo a un servidor distinto al editar la conexión. Las variables de entorno son overrides efímeros explícitos. CLI mantiene su journal local y nunca descubre un token de Desktop salvo modo legacy solicitado. No se comparte personalidad/historial mediante endpoints privados del nuevo Server.

## ADR-007 — Medición honesta y controles de recursos
El contador previo de tokens usa el tokenizer real del modelo residente e inactivo, sin estimaciones por caracteres ni carga implícita. Si no está disponible, lo indica. Las recomendaciones de recursos son aproximadas: Desktop prepara un borrador y la aplicación en Server requiere el botón administrativo separado. Las métricas de UI usan tokens reales por duración HTTP; decode del motor se reporta por separado. Se restauraron `/GL` y `/LTCG` de Release tras detectar una regresión y se conservaron ambas condiciones crudas.
