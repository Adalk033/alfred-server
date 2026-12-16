# Configuración híbrida · Server 1.0.16 / Desktop 1.0.11

El perfil de carga y las preferencias individuales se resuelven por separado.
Un contexto positivo es una restricción, también con perfil Auto. Cambiar el
perfil desde Desktop nuevo conserva esas restricciones. No reduce un contexto
explícito si falta memoria: la carga devuelve un error estructurado y alternativas.

## Modos individuales

| Modo | Representación persistente | Comportamiento |
|---|---|---|
| Predeterminado | Campo ausente; PATCH `null` lo elimina | Hereda servidor, runtime y política del perfil. No equivale a selección calibrada. |
| Automático: contexto/capas | `n_ctx:0` / `n_gpu_layers:-1` | Planificador nativo bajo un perfil automático. |
| Automático: seis dimensiones medidas | Nombre en `automatic_parameters` | Registry compatible, con fallback configurado si falta evidencia. |
| Manual | Valor explícito | Restricción del usuario; elimina únicamente su opt-in automático. |

Las seis dimensiones medidas son lote, microlote, KV K/V e hilos de generación y
lote. FA, mmap, mlock, offload y reservas no reciben un modo automático ficticio.
FA `-1` es la opción Auto del runtime, no una medición de FA activa ni una
selección del Registry. Un cero explícito de hilos conserva su semántica nativa;
no es el opt-in a calibración. Manual requiere contexto positivo y capas no
negativas resueltos; los demás campos pueden heredarse. Performance mantiene
su exigencia de colocación GPU completa, por lo que puede rechazar restricciones
incompatibles en vez de ignorarlas.

## API y compatibilidad

`GET /api/v1/models/{admin_id}/configuration` requiere `models:read` y ACL del
modelo. Publica `configuration_api:2`, revisión, recursos, quince descriptores,
defaults reales y trazas configurado/recomendado/efectivo/origen. Es lectura de
metadatos: no planifica, calibra ni carga pesos. Los valores efectivos quedan
desconocidos durante mantenimiento/inferencia o cuando la revisión guardada no
coincide con la cargada. FA puede permanecer desconocida incluso cargada.

Los descriptores indican rangos del servidor y soporte nativo mmap/mlock. El
techo administrativo predeterminado sigue siendo 131072; su máximo configurable
es 1048576. El contexto declarado por el GGUF, el estimado por memoria, el
historial de asignación y la calidad evaluada son dimensiones distintas. Este
cambio no valida inferencia por encima de 131072 ni elimina protecciones.

```json
{"if_revision":7,"preserve_resource_overrides":true,"load_profile":"auto","n_ctx":98304,"n_batch":512,"n_ubatch":256}
```

```json
{"if_revision":8,"preserve_resource_overrides":true,"n_ctx":null}
```

El segundo PATCH conserva lote, microlote y todos los demás campos. La revisión
desactualizada produce 409 `configuration_conflict` sin modificar preferencias.
`preserve_resource_overrides` e `if_revision` son transitorios. No se cambia el
esquema SQLite ni se persisten claves nuevas. Los clientes antiguos conservan
su comportamiento: cambiar a un perfil automático sin el flag restablece
contexto/capas automáticos. El servidor anterior ignora el descriptor nuevo,
porque no está almacenado. No restaurar bases antiguas de credenciales para
hacer rollback; usar el mismo estado y conservar los backups habituales.

## Desktop

El editor utiliza los descriptores del servidor y conserva un borrador por
modelo/conexión. Envía únicamente campos editados, el perfil si cambia y la
revisión. Un conflicto conserva el borrador y exige una relectura deliberada;
no reintenta sobrescribiendo preferencias ajenas. Restablecer todos prepara
un borrador con campos heredados y el perfil default real, sin guardar todavía.
Aplicar afecta a la próxima carga y no descarga el modelo automáticamente.

Los presets 4/8/16/32/64/96/128K están acotados por el techo administrativo,
pero no certifican que el modelo quepa ni la calidad de esa ventana. El valor
personalizado admite el rango publicado. La estimación explícita usa el
planificador existente para la **configuración guardada** y lo indica en la
interfaz. La previsualización del borrador sin guardar sigue pendiente: no se
presenta un plan guardado como si correspondiera a cambios aún no aplicados.

Calibración permite consultar tareas publicadas, elegir presupuesto
96/192/256/512 y un candidato aislado de las seis dimensiones soportadas. No
modifica preferencias ni activa opt-ins. Server comprueba revisión, calidad,
cinco mediciones frías y validación independiente antes de publicar evidencia.
Ocupación arbitraria, contexto del candidato y objetivos nuevos no son controles
de API 3. La interfaz conserva lectura, cancelación, progreso, rechazos y fallback.

## Verificación y límites

`tests/hybrid_configuration_contract.py` usa servidor temporal, HTTP real,
recarga nativa y restart. El contrato de Desktop usa `ResourceDraft` y
`AlfredApiClient` de producción; no sustituye QA visual. Los resultados y
limitaciones de esta iteración se publican en el informe de continuación.
Plan Cache mantiene namespace v2, reservas, límites y revalidación nativa;
cambiar recursos/revisión invalida la identidad existente. Registry conserva
esquema 6 y la compatibilidad por contexto, tarea, presupuesto y recursos.

8/24 horas, MTP, DFlash2 y especulación: `DEFERRED_BY_USER`. No se alteran sus
bancos ni se presentan como criterios satisfechos.

## Offload de operaciones por contexto

`op_offload` permite o prohíbe al contexto nativo descargar operaciones de tensores host al dispositivo. Default `true`, igual al runtime fijado; modos Predeterminado y Manual, sin selección automática no medida. Se aplica al grafo de estimación y a la carga real, forma parte de la identidad Plan Cache y de las restricciones del Registry. La traza lo identifica como input del runtime: no observa la ubicación de cada kernel. No modifica `GGML_OP_OFFLOAD_MIN_BATCH`, no reinicializa CUDA por mensaje y no añade una clave al server.json. Server 1.0.15 ignora esta preferencia de modelo al volver atrás; restablecerla a null antes del rollback si se necesita la misma política efectiva. Conservar la base de datos y credenciales, sin restauraciones de producción.
