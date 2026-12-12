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

## HTTPS nativo opcional en Windows

El procedimiento anterior usa Caddy. Para el listener nativo se necesita una compilación con ALFRED_TLS_ROOT. Al omitir network.https, Alfred sigue en modo local. Un binario sin soporte nativo rechaza el arranque si se solicita HTTPS. No se crea una CA al iniciar.

Preparar una CA privada fuera del directorio del servidor. Mantener su clave fuera del equipo de servicio. Emitir una hoja de servidor para el SAN IP exacto, con EKU serverAuth, vigencia limitada y clave exclusiva. En el subdirectorio tls del directorio de datos protegido colocar ca.crt (raíz pública), server.crt (hoja PEM e intermedias) y server.key (PEM sin contraseña para arranque no interactivo). Crear los archivos con permisos solo para el propietario del servicio y SYSTEM. Revisar los permisos efectivos con icacls, incluidos permisos explícitos y heredados. El servidor rechaza puntos de reanálisis. No verifica por completo las ACL de archivos preexistentes. No reutilizar los certificados sintéticos de las pruebas.

Desde Desktop conectado directamente a loopback, abrir Servidor → Acceso a red privada. El permiso system:read permite consultar el estado. El permiso system:manage permite guardar mediante PATCH /api/v1/system/private-network sobre HTTP local. La política se valida antes de escribirla y se aplica al reiniciar. El cambio no reinicia el servicio. Los proxies locales deben bloquear esta ruta. La detección de cabeceras de proxy no identifica todos los intermediarios.

Ejemplo de objeto network.https y cuerpo del PATCH para una Mac cuya dirección **observada por Windows** sea 192.168.100.25. Confirmar la interfaz y la ruta antes de usar el ejemplo.

```json
{"enabled":true,"host":"192.168.100.4","port":8443,"allowed_clients":["192.168.100.25"]}
```

Solo IPv4 RFC 1918 explícita y hasta 64 direcciones individuales. El modo de prueba acepta 127.0.0.1 con clientes exclusivamente 127.0.0.1. La lista usa el par TCP antes de TLS. La validación de IP privada no garantiza que el perfil de red sea privado o que no exista NAT. Confirmar Get-NetConnectionProfile y Get-NetIPAddress. No abrir puertos en routers. Si se requiere una excepción de firewall, someter a aprobación una regla entrante TCP limitada al programa, perfil Private, dirección local concreta, puerto 8443 y origen exacto.

### Mac y clientes

Exportar únicamente ca.crt. Comparar el resultado de openssl x509 -in ca.crt -noout -fingerprint -sha256 por un canal independiente antes de confiar en la copia. Usar un archivo de confianza por aplicación. Si se requiere confianza global, la importación en Acceso a Llaveros es una decisión separada del propietario.

```sh
curl -V
export ALFRED_URL="https://192.168.100.4:8443"
export ALFRED_CA="$HOME/alfred-tls/ca.crt"
curl --tlsv1.3 --tls-max 1.3 --cacert "$ALFRED_CA" "$ALFRED_URL/health"
printf 'Authorization: Bearer %s\n' "$ALFRED_API_KEY" | curl --tlsv1.3 --tls-max 1.3 --cacert "$ALFRED_CA" -H @- "$ALFRED_URL/v1/models"
```

Comprobar soporte TLS 1.3 en el backend de curl. Alfred CLI usa fetch de Node en src/backend.js. Iniciar su proceso con NODE_EXTRA_CA_CERTS apuntando a la raíz pública. En Studio seleccionar OpenAI Chat Completions y la base https://192.168.100.4:8443/v1. El cliente compartido de external_provider.py usa httpx.AsyncClient. SSL_CERT_FILE solo surte efecto en rutas con trust_env activo y debe conservar las raíces necesarias para otras conexiones. Las rutas administradas y de loopback pueden ignorarlo. No se ha validado esa integración en la Mac. Desktop usa HttpClientHandler sin validadores personalizados y depende de la confianza del sistema.

Ejemplo de SDK Python con confianza específica del proceso.

```python
import os, ssl, httpx
from openai import OpenAI
ctx = ssl.create_default_context(cafile=os.environ["ALFRED_CA"])
ctx.minimum_version = ctx.maximum_version = ssl.TLSVersion.TLSv1_3
with OpenAI(base_url=os.environ["ALFRED_URL"] + "/v1", api_key=os.environ["ALFRED_API_KEY"],
            http_client=httpx.Client(verify=ctx)) as client:
    print([m.id for m in client.models.list()])
```

### Diagnóstico y recuperación

Usar Get-NetTCPConnection -LocalPort 8443 y revisar OwningProcess antes de atribuir un fallo a un puerto ocupado. tls_bind_failed también puede indicar IP ausente. invalid_tls_identity requiere revisar SAN, fechas, cadena y correspondencia de la clave. En macOS comprobar route -n get 192.168.100.4 y, si se usa DNS, dscacheutil -q host -a name NOMBRE. Un corte antes del handshake puede indicar origen fuera de lista. Un timeout requiere revisar rutas, NAT y firewall. Un 401 indica credencial ausente o inválida, un 403 permisos y un 429 límites de uso.

Renovar fuera del servicio, validar la cadena y SAN con openssl verify -purpose sslserver -verify_ip IP -CAfile ca.crt server.crt, detener Alfred y sustituir el conjunto completo conservando permisos. Reiniciar y repetir las pruebas. Si falla, recuperar el conjunto anterior vigente o guardar {"enabled":false} como network.https con el servicio detenido. Para regresar a Caddy liberar antes el puerto, mantener HTTP en loopback y aplicar el procedimiento inicial. Las claves, modelos y bases de datos no requieren migración.

### Emisión y renovación asistida

scripts/private-certificates.ps1 requiere PowerShell 7.4 o posterior sobre Windows. Ejecutarlo de forma explícita en el equipo emisor con la sesión del propietario, en ubicaciones nuevas y separadas. No suministrar la contraseña en la línea de comandos. La clave P-256 de la CA se cifra con AES-256-CBC y PBKDF2. Las carpetas nuevas limitan el acceso al usuario y SYSTEM. La contraseña existe temporalmente en memoria del proceso de emisión. El servidor de inferencia solo recibe el contenido del directorio de la hoja.

```powershell
./scripts/private-certificates.ps1 -Action NewCA -Authority X:\offline\alfred-ca
./scripts/private-certificates.ps1 -Action Issue -Authority X:\offline\alfred-ca -Address 192.168.100.4 -OutputDirectory X:\transfer\alfred-leaf-01
./scripts/private-certificates.ps1 -Action Inspect -Authority X:\transfer\alfred-leaf-01
```

NewCA crea una raíz de cinco años. Issue crea una hoja nueva de 90 días. Repetir Issue en un destino nuevo antes del vencimiento. Transportar la hoja y su clave solo por un canal protegido, instalar el conjunto con el servicio detenido y confirmar permisos bajo la identidad del servicio. Para los clientes exportar únicamente ca.crt. Inspect muestra la huella de esa raíz. Las herramientas no instalan certificados en el sistema operativo ni abren el firewall.
