# Acceso privado a Alfred desde macOS

Alfred mantiene el listener HTTP en loopback. En modo privado un terminador TLS en la misma PC escucha en una dirección de la interfaz LAN, limita el origen y pasa las solicitudes a Alfred. El servidor sigue comprobando Bearer, scopes, cuotas y ACL. La URL del cliente es https://NOMBRE:8443/v1. La configuración local predeterminada sigue funcionando con el terminador detenido.

## Preparar la ruta y la identidad

En Windows, Get-NetIPConfiguration permite identificar la IPv4 de la interfaz privada y su gateway. En la Mac, route -n get 192.168.100.4 muestra la interfaz y el siguiente salto. Verificar la dirección del par que recibe Windows. Si el segundo router hace NAT, puede ser la dirección WAN privada del router. En ese caso varios clientes comparten dirección de origen y cada uno requiere su propia API key. La IP del gateway de la Mac por sí sola no identifica al par.

Usar una hoja TLS con SAN DNS para el nombre exacto del servidor o SAN IP para la dirección que se usa en la URL. Mantener la clave privada del servidor bajo ACL de la cuenta que ejecuta el terminador. Guardar la clave de la CA fuera del servidor. Distribuir a la Mac solo la CA pública por un canal autenticado y verificar su huella SHA-256 por un segundo canal. Para validar con curl basta indicar la CA mediante --cacert. La confianza de otras aplicaciones se configura explícitamente en el cliente.

## Configuración en Windows

El [Caddyfile](Caddyfile) admite estos valores en el entorno del proceso. El modo de prueba usa loopback por defecto. Para la LAN es necesario especificar la interfaz y el origen observados.

| Variable | Valor |
|---|---|
| ALFRED_TLS_HOST | Nombre del SAN que resuelve a la PC o la IP privada presente en el SAN |
| ALFRED_TLS_BIND | IP de la interfaz privada comprobada |
| ALFRED_TLS_PORT | Puerto TLS, por defecto 8443 |
| ALFRED_TLS_CLIENT | IP exacta permitida que llega a Windows |
| ALFRED_TLS_CERT | Ruta absoluta de la cadena PEM de la hoja |
| ALFRED_TLS_KEY | Ruta absoluta de la clave PEM del servidor |
| ALFRED_LOOPBACK_PORT | Puerto local de Alfred, por defecto 8080 |

Con Caddy disponible, ejecutar caddy validate --config Caddyfile --adapter caddyfile y después caddy run --config Caddyfile --adapter caddyfile. El archivo usa certificados suministrados y deshabilita la administración de Caddy por HTTP. La configuración se ejecuta en primer plano. La red y el firewall requieren revisión del administrador antes de utilizar la LAN. Las decisiones de filtrado usan el par TCP, sin confiar en X-Forwarded-For del cliente. [Opciones](https://caddyserver.com/docs/caddyfile/options) · [Interfaz](https://caddyserver.com/docs/caddyfile/directives/bind) · [Filtro por dirección](https://caddyserver.com/docs/caddyfile/matchers#remote-ip) · [Streaming del proxy](https://caddyserver.com/docs/caddyfile/directives/reverse_proxy)

## Pruebas desde la Mac

Con ALFRED_URL apuntando a la URL HTTPS con puerto, ALFRED_CA a la CA pública y la clave de inferencia cargada en el entorno, comprobar:

```sh
curl --cacert "$ALFRED_CA" "$ALFRED_URL/health"
curl --cacert "$ALFRED_CA" "$ALFRED_URL/v1/models"
curl --cacert "$ALFRED_CA" -H "Authorization: Bearer $ALFRED_API_KEY" "$ALFRED_URL/v1/models"
```

Se esperan una respuesta saludable, HTTP 401 sin credencial y un catálogo filtrado por ACL con la clave. Para validar generación, seleccionar un ID de ese catálogo y usar /v1/chat/completions con stream verdadero. Comprobar los eventos hasta [DONE]. Verificar también denegación con credencial revocada, origen ajeno y nombre de certificado incorrecto. Los clientes administrativos requieren sus propios scopes en Alfred.

Para renovar, emitir una hoja con los SAN correctos antes de su caducidad, validar el par de archivos y reiniciar el terminador. Si se compromete una clave, detener el terminador, sustituir certificados y revisar las claves API expuestas. Para volver al modo local, cerrar Caddy. Alfred sigue disponible en el loopback habitual.
