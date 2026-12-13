# Credenciales de Alfred Server 1.0.7

## Auditoría y contrato

Antes, Settings exponía tres campos de texto, rotación y revocación inmediatas. El servidor ya generaba un ID público aleatorio de 8 bytes y un secreto de 32 bytes con el proveedor criptográfico de Windows. Conserva SHA-256 del token de alta entropía, comparación constante, SQLite WAL y el directorio privado del usuario. El permiso keys:manage bastaba para crear administradores. La nueva política comprueba de nuevo la autoridad al escribir bajo el bloqueo del almacén.

| Operación | Permisos y condiciones |
|---|---|
| GET /api/v1/session | Bearer válido. Incluye server_time en segundos UTC |
| GET /api/v1/keys y /api/v1/keys/{id} | keys:manage. Solo metadatos |
| GET /api/v1/keys/{id}/audit | keys:manage. Últimos 100 eventos de la clave, incluidos rechazos de escritura con ID conocido |
| GET /api/v1/usage?key_id=…&from=…&to=… | usage:read y keys:manage para otra clave. Tiempos Unix y retención configurada |
| POST /api/v1/keys | Administrador completo. Devuelve key una sola vez |
| PATCH /api/v1/keys/{id} | Administrador completo distinto del destino. Requiere revision entera del GET. 409 si cambió o se revocó |
| POST /api/v1/keys/{id}/rotate y /revoke | Administrador completo distinto del destino. Rotación inmediata, sin solapamiento. No se rota una clave suspendida |

Un administrador completo tiene todos los scopes de la tabla siguiente, allowed_models igual a ["*"] y expires_at igual a 0. No se puede modificar la propia clave. Conserva una segunda vía administrativa. Los gestores limitados conservan lectura pero pierden las operaciones de escritura. Las políticas de cuota de la clave administradora no limitan las que puede asignar como administrador completo.

| Permiso | Uso |
|---|---|
| inference:execute | Generar dentro de la ACL y las cuotas |
| models:read | Enumerar y consultar modelos autorizados |
| models:manage | Cargar, descargar de memoria y configurar. El plan también requiere system:read |
| models:download | Consultar catálogo remoto y obtener pesos |
| models:delete | Eliminar modelos |
| system:read | Diagnóstico |
| system:manage | Administración del servidor sujeta a restricciones locales |
| calibration:manage | Calibración |
| usage:read | Consumo de la credencial |
| keys:manage | Catálogo de claves y auditoría. Escritura sujeta a la regla anterior |

El PATCH acepta name, description, application, tags (texto), scopes, allowed_models, rpm, concurrency, tokens_per_day, expires_at y suspended. Por ejemplo, para suspender se envía `{"revision":1,"suspended":true}`. Relee antes de editar si hay conflicto. Los campos omitidos se conservan. Una ACL específica contiene identificadores local/… y se resuelve a identidad persistente. Para impedir inferencia se retira inference:execute. Cero tokens diarios significa ilimitado. Las claves caducadas necesitan una vigencia futura o indefinida para volver a usarse. No se puede reactivar una revocada. La fila revocada se conserva como evidencia.

Las nuevas solicitudes se autentican en cada petición. La actualización no cancela trabajo ya admitido, incluido SSE, ni garantiza reevaluar la cola. Rotar conserva la configuración pero crea un ID nuevo con sus propios contadores. Sin periodo de gracia. No se ofrecen límites mensuales ni por minuto de tokens. La actividad usa métricas existentes, sin añadir contenido de chats. El registro administrativo guarda actor, destino, evento, hora, campos modificados o código HTTP de rechazo. Un fallo de almacenamiento puede impedir registrar una denegación. Los rechazos sin ID se asocian al catálogo. No introduzcas secretos en metadatos.

## Persistencia y recuperación local

Se mantiene el esquema 3. Metadatos antiguos se leen con revision 1 y suspended false. La edición actualiza metadatos, revisión y auditoría en una transacción. La suspensión marca el verificador con un prefijo incompatible con el hash normal para impedir que un binario anterior lo acepte. La reactivación quita la marca. No se realiza una reescritura masiva.

Si se pierde el último secreto, detén Server y abre una terminal privada como propietario del directorio protegido. Ejecuta `alfred-server keys recover --data-dir <ruta-absoluta>` y confirma con `RECOVER` tras comprobar la ruta. Guarda la nueva clave inmediatamente en un gestor de secretos. El comando requiere el bloqueo exclusivo de datos, deja rastro de recuperación y conserva los registros anteriores. En una base vacía usa keys bootstrap. Reinicia, comprueba /api/v1/session y revisa las claves antiguas. No existe ruta HTTP de recuperación.

Para volver atrás detén Server, conserva una copia protegida del directorio completo con WAL y usa el binario anterior. Revisa antes las delegaciones keys:manage porque la versión anterior concede más autoridad. Evita restaurar instantáneas obsoletas que pudieran rehabilitar claves revocadas. Si no puedes garantizarlo, mantén el servicio detenido. Desktop puede volver a 1.0.7 conservando sus perfiles locales.
