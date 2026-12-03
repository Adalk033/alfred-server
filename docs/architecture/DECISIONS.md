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
