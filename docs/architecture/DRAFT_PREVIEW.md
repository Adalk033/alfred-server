# Previsualización de recursos sin guardar · Server117 / Desktop12

`GET /api/v1/models/{admin_id}/configuration` conserva configuration_api2 y
añade `draft_preview_api:1`. Desktop muestra el botón de borrador solo cuando
el servidor anuncia esta capacidad. Un servidor anterior conserva la estimación
guardada y el editor híbrido anterior.

`POST /api/v1/models/{admin_id}/configuration/preview` recibe el mismo PATCH
validado de settings, con `if_revision` obligatorio y máximo21 propiedades.
Usar `preserve_resource_overrides:true` para conservar valores independientes.
Null hereda; cero/-1 conservan su semántica nativa; automatic_parameters mantiene
el opt-in de las seis dimensiones publicadas. No se crea una preferencia ni
revisión nueva. El CAS devuelve409 si el guardado cambió desde que se leyó.

La resolución comparte validación con settings y selección de Registry con
la activación normal. La selección se calcula contra el **manifiesto candidato**,
no contra los recursos guardados. Una calibración incompatible sigue stale; no
se mide ni se calibra al solicitar preview. Las restricciones manuales se
mantienen y los parámetros heredados proceden de defaults reales del servidor.

La operación requiere models:manage, system:read y ACL del modelo, como el plan
administrativo existente. Usa la reserva de acceso administrativo y el lease
de ejecución. Con inferencia, carga existente o calibración devuelve409; nunca
descarga el modelo para estimar. Debe descargarse explícitamente antes de probar
otro borrador. La validación comprueba que los GGUF registrados no cambiaron.

El planificador construye un grafo no_alloc, sin pesos ni contexto de inferencia.
Puede consumir metadatos y tiempo de CPU. Se omiten los callbacks de persistencia
de colocación y no se reutiliza ni escribe la caché de estimaciones guardadas.
No modifica catálogo, preferencias, historial de asignación, registro de
calibración ni configuración efectiva. El resultado indica scope=draft,
preferences_persisted=false, saved_revision, draft_patch y la traza de resolución.
estimated_fit no es allocated y no certifica calidad a toda la ventana.

Desktop distingue dos botones: configuración guardada y borrador sin guardar.
La respuesta del borrador identifica la revisión guardada. Un cambio de campos
o perfil invalida el texto de estimación. El cliente rechaza resultados cuando
el borrador, modelo o conexión cambiaron durante la consulta; errores y409
conservan el borrador. Aplicar sigue siendo explícito y afecta la próxima carga.

Contratos: `tests/draft_preview_contract.py` usa HTTP y no_alloc reales, comprueba
no mutación, campos manuales/null/automáticos, CAS, permisos y modelo cargado.
`alfred-desktop/tests/hybrid_server_contract.py` ejecuta los servicios C# reales
contra un servidor temporal y comprueba preview, guardado, conflictos y reapertura.
Estas pruebas no sustituyen QA visual.

## Procedimiento visual pendiente

Ejecutar el binario Desktop12 de pruebas con `ALFRED_DESKTOP_DATA_DIR` apuntando
a una carpeta temporal y conectar a Server117 temporal, nunca al perfil habitual.
La herramienta Computer Use42035 volvió a rechazar la propiedad de la ventana
el16 de diciembre: identificó la ruta instalada aunque el PID ejecutaba el build.
Falló la captura y una recuperación; cero capturas y cero inputs. Estado BLOCKED.

1. Con administrador, abrir recursos de un modelo descargado. Separar visualmente
   Guardado, Borrador, Estimación y Efectivo. Cambiar Auto, contexto8192 y microbatch128.
2. Estimar borrador; verificar ventana solicitada8192 y que releer desde otro
   cliente conserva revisión y preferencias. Aplicar y comprobar próxima carga.
3. Preparar otro borrador; modificar el guardado desde otro cliente. Estimar y
   aplicar deben mostrar conflicto sin perder las ediciones ni sobrescribir.
4. Restablecer un campo y luego todos. Verificar que Predeterminado, Automático
   y Manual permanecen independientes, con valores heredados y límites publicados.
5. Cargar modelo y solicitar preview: mensaje409, modelo sigue cargado. Probar
   calibración activa, servidor desconectado y usuario sin permisos; conservar borrador.
6. Modificar perfil/campo durante estimación y cambiar modelo/conexión: ningún
   resultado atrasado debe presentarse como actual. No mostrar botón contra116.
7. Repetir a100/150/200% DPI, ventana mínima/maximizada y navegación con teclado.
   Revisar selectores, NumberBox, scroll, lectura de errores y estados de carga.
8. Reabrir Desktop temporal y verificar persistencia guardada y revisión. El
   borrador no guardado no debe aparecer como configuración efectiva ni persistida.

No cambiar el escalado global del equipo mediante automatización. Conservar
capturas y resultados por escenario antes de promover los criterios visuales.

## Configuración independiente del modelo del chat · 21 de diciembre

Desktop `ce0d2ff` añade «Configurar recursos» a cada modelo instalado. El editor
obtiene el `admin_id` de ese modelo y conserva la selección del chat. Borrador,
preview y plan guardado quedan ligados al modelo y al identificador de conexión,
además de la URL; cambiar a otra conexión con la misma URL invalida el borrador.
Si el servidor no soporta esta API, no se aplica un fallback al modelo del chat.
Las respuestas atrasadas se descartan al abrir otro editor.

VALIDATED: compilación WinUI Release y siete casos del contrato C# contra API
CPU temporal, incluyendo edición explícita con chat seleccionado distinto,
preview sin escritura, CAS sin retry, resets independientes, permisos y rechazo
de cambios de conexión/modelo. Evidencia local:
`out/resource-target-1797872066445245400/report.json`.

La nueva sesión visual aislada arrancó Desktop y Server propios. El helper volvió
a fallar, incluso después de renovar la selección una vez, con
`window id 460286 no longer belongs to ...`; ambas rutas del error eran iguales
y correspondían a la instalación aunque el PID ejecutaba el build. Cero capturas
e inputs, por lo que **QA visual permanece BLOCKED**. La sesión temporal se cerró;
cerrar Desktop dejó vivo su Server hasta el cierre explícito del harness (PASS).
No se alteraron perfiles ni instalación habituales.

## Reintento visual del22 de diciembre

Mismo Desktop candidato771d272, Server payload18 y perfil nuevo; el helper de
sesión admite `--second-gguf` y registró Muse e Inkling, con Muse seleccionado
para chat. Se identificó una sola ventana nueva respecto del inventario previo.
El [skill computer-use](C:/Users/adal_/.codex/plugins/cache/openai-bundled/computer-use/26.1215.71434/skills/computer-use/SKILL.md)
remite a [Recovery](C:/Users/adal_/.codex/plugins/cache/openai-bundled/computer-use/26.1215.71434/docs/guidance.md):
«Refresh the app/window selection and retry once; report the exact error if recovery fails».
Se aplicaron la selección inicial y ese único reintento documentado; ambos
devolvieron `window id 2688828 no longer belongs to…`, mostrando la misma ruta
instalada como propietario esperado y actual pese al PID de nuestro payload.
Es un bloqueo del helper, no evidencia de fallo funcional del editor.

Cero capturas y cero inputs. La sesión temporal se cerró; Server siguió vivo
tras cerrar su Desktop y se detuvo después explícitamente. El paquete Desktop
conservó sus595 archivos y hashes al verificarlo después de la sesión.
La versión del runtime del helper no está expuesta por su API; la versión
anterior identifica el skill leído. QA visual permanece BLOCKED y los siete
contratos C# conservan su alcance. [Metadatos del intento](evidence/desktop-visual-1222.json).
