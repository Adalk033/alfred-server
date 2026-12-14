# Conectar macOS y Unsloth Studio a Alfred Server

Esta guía usa Alfred Server en Windows con HTTPS nativo y un cliente en macOS. Si el servidor ya ofrece HTTPS y tienes una clave de cliente, empieza en [Verificar la conexión desde macOS](#verificar-la-conexión-desde-macos). Si ya puedes consultar modelos, ve a [Conectar Unsloth Studio](#conectar-unsloth-studio).

HTTP permanece en loopback. El acceso remoto requiere activación explícita. Para usar un proxy existente, consulta la [alternativa con Caddy](#alternativa-con-caddy). No abras puertos en el router ni desactives la validación de certificados.

## Identificar el servidor y el origen

Los valores siguientes son ejemplos. Sustituye las direcciones, el puerto y las rutas a lo largo de la guía.

| Dato | Ejemplo | Dónde se usa |
|---|---|---|
| IPv4 de Windows | `10.20.30.10` | Interfaz de escucha, SAN del certificado y URL |
| Puerto HTTPS | `8443` | Servidor y clientes |
| IP de la Mac | `10.20.30.25` | Lista de clientes si Windows recibe esa IP |
| URL base de la API | `https://10.20.30.10:8443/v1` | Unsloth y otros clientes OpenAI |

En PowerShell identifica la interfaz física conectada a la LAN y comprueba su perfil.

```powershell
Get-NetIPConfiguration
Get-NetConnectionProfile | Format-Table InterfaceAlias,NetworkCategory
```

En Terminal de macOS, usa la interfaz que indique la ruta. Sustituye `en0` si aparece otra.

```zsh
route -n get 10.20.30.10
ipconfig getifaddr en0
```

**Con dos routers**, la Mac puede salir por un gateway de otra subred. Si el segundo router hace NAT, Windows puede ver la IP WAN privada de ese router. En ese caso autoriza esa dirección. Si hay enrutamiento sin NAT, autoriza la IP de la Mac. El gateway de la Mac y la tabla de vecinos de Windows por sí solos no identifican el origen. Para corroborarlo, durante una conexión activa consulta en Windows:

```powershell
Get-NetTCPConnection -LocalPort 8443 -State Established |
    Select-Object LocalAddress,RemoteAddress,OwningProcess
```

Una IP compartida por NAT permite que varios equipos lleguen al listener. Asigna una clave distinta por cliente y limita los modelos accesibles. El listener nativo comprueba el par TCP antes del handshake y admite hasta 64 IPv4 privadas RFC 1918 individuales. Para pruebas locales admite `127.0.0.1` como servidor y único origen.

## Preparar los certificados en Windows

Se necesita un servidor compilado con [OpenSSL estático y ALFRED_TLS_ROOT](../../THIRD_PARTY_NOTICES.md). Comprueba en Desktop que el servidor anuncia soporte HTTPS nativo. La versión por sí sola no garantiza que se haya compilado con esta opción.

Si ya dispones de una CA y un certificado válido, pasa directamente a la tabla de archivos. Para emitirlos con Alfred, usa PowerShell 7.4 o posterior desde la raíz del repositorio. El script requiere carpetas de destino nuevas. No sobrescribas una CA existente.

### Crear la autoridad una sola vez

En un equipo de confianza, usa un directorio protegido fuera de los datos de Alfred. El ejemplo supone una unidad extraíble NTFS y una carpeta raíz existente. Introduce una contraseña única de al menos 16 caracteres cuando la solicite el script. Consérvala en un gestor de contraseñas.

```powershell
$ca = 'X:\Alfred-CA'
./scripts/private-certificates.ps1 -Action NewCA -Authority $ca
./scripts/private-certificates.ps1 -Action Inspect -Authority $ca
```

La raíz dura cinco años. Su clave privada P-256 se guarda cifrada con AES-256-CBC y PBKDF2. Guarda una copia de seguridad protegida y desconecta la unidad tras emitir los certificados. El servidor no la necesita para funcionar.

**Si la USB es FAT32 o exFAT**, no dispone de los permisos NTFS que aplica el script. Puedes crear la CA en una carpeta protegida de un volumen NTFS y copiar únicamente el certificado público y la clave ya cifrada a la unidad. Usa este bloque **en lugar del anterior** y comprueba primero la letra de la unidad.

```powershell
$ca = 'X:\Alfred-CA'
$origen = Join-Path $env:LOCALAPPDATA 'AlfredCA-Protegida'
./scripts/private-certificates.ps1 -Action NewCA -Authority $origen
New-Item -ItemType Directory -Path $ca -ErrorAction Stop | Out-Null
foreach ($nombre in 'ca.crt','authority.encrypted.pem') {
    $a = Join-Path $origen $nombre
    $b = Join-Path $ca $nombre
    Copy-Item -LiteralPath $a -Destination $b -ErrorAction Stop
    if ((Get-FileHash $a).Hash -ne (Get-FileHash $b).Hash) { throw "Copia incorrecta de $nombre" }
}
./scripts/private-certificates.ps1 -Action Inspect -Authority $ca
```

Esta opción deja una copia local protegida. Decide si conservarla después de comprobar la emisión desde la USB y disponer de un respaldo seguro. No compartas la unidad de la CA con los clientes.

### Emitir el certificado del servidor

El SAN debe incluir la **IP del servidor** que se usará en la URL. El siguiente ejemplo usa el directorio de datos predeterminado de Windows, ya inicializado. Si emites en otro equipo, elige una carpeta protegida nueva y transfiere su contenido al servidor por un canal seguro.

```powershell
$tls = Join-Path $env:LOCALAPPDATA 'AlfredServer\tls'
./scripts/private-certificates.ps1 -Action Issue -Authority $ca -Address '10.20.30.10' -OutputDirectory $tls
./scripts/private-certificates.ps1 -Action Inspect -Authority $tls
icacls $tls /T
```

| Archivo | Destino |
|---|---|
| `ca.crt` | Raíz pública en el servidor y los clientes. Es el único archivo que se transfiere a la Mac. |
| `server.crt` | Certificado PEM del servidor con uso `serverAuth`, seguido de las intermedias si corresponde. |
| `server.key` | Clave PEM exclusiva del servidor, sin contraseña para arranque desatendido. |
| `authority.encrypted.pem` | Solo en la ubicación protegida de la CA y sus respaldos. Nunca en el directorio TLS del servidor. |

El directorio `tls` debe quedar bajo el directorio de datos efectivo. Comprueba que solo la identidad del servicio y SYSTEM puedan leer la clave. El servidor rechaza puntos de reanálisis, pero no audita todos los permisos de archivos importados. Conserva la huella SHA-256 de la **raíz** que muestra Inspect para verificarla en la Mac por otro canal.

## Activar HTTPS y crear una clave

1. En Alfred Desktop conectado directamente a loopback abre **Servidor → Acceso a red privada**. El estado requiere `system:read` y los cambios requieren `system:manage`.
2. Introduce la IPv4 de Windows, el puerto y las IP de origen autorizadas. Pulsa **Activar HTTPS al reiniciar**.
3. Cuando no haya inferencias activas, reinicia Alfred Server. Comprueba ambos puertos, ajustando el puerto HTTP si lo cambiaste.

```powershell
Get-NetTCPConnection -State Listen |
    Where-Object LocalPort -in 8080,8443 |
    Format-Table LocalAddress,LocalPort,OwningProcess
```

HTTP debe escuchar solo en loopback y HTTPS en la IP seleccionada. Para administración por API, Desktop guarda el siguiente objeto mediante `PATCH /api/v1/system/private-network` en HTTP local. Corresponde al campo `network.https` de la configuración. Bloquea esta ruta en cualquier proxy local.

```json
{"enabled":true,"host":"10.20.30.10","port":8443,"allowed_clients":["10.20.30.25"]}
```

Crea una clave para Studio desde una sesión privada de PowerShell con una credencial que tenga `keys:manage`. Usa la ruta real del ejecutable y sustituye el ID por uno del catálogo local. Consulta [administración de claves](../architecture/SERVER.md) para instalaciones con otro directorio de datos.

```powershell
$server = Join-Path $env:LOCALAPPDATA 'Programs\Alfred Server\alfred-server.exe'
$admin = Read-Host 'Clave administrativa' -AsSecureString
$previa = $env:ALFRED_API_KEY
try {
    $env:ALFRED_API_KEY = [Net.NetworkCredential]::new('', $admin).Password
    $cliente = & $server keys create --name studio-mac --scopes 'inference:execute,models:read' --models 'local/modelo' | ConvertFrom-Json
} finally {
    $env:ALFRED_API_KEY = $previa
    $admin.Dispose()
}
```

Consulta `$cliente.key` en privado, guárdala en un gestor de contraseñas y cierra la sesión. Transfiere solo la clave del cliente. No incluyas claves en capturas, tickets ni argumentos de comandos.

## Verificar la conexión desde macOS

Copia únicamente `ca.crt` a la carpeta elegida. Los siguientes comandos usan zsh y suponen que el archivo está en Descargas.

```zsh
mkdir -p "$HOME/alfred-tls"
cp -i "$HOME/Downloads/ca.crt" "$HOME/alfred-tls/ca.crt"
export ALFRED_CA="$HOME/alfred-tls/ca.crt"
export ALFRED_URL="https://10.20.30.10:8443"
openssl x509 -in "$ALFRED_CA" -noout -fingerprint -sha256
```

Compara los 64 dígitos hexadecimales con la huella de la raíz obtenida en Windows, ignorando los dos puntos y las mayúsculas. Si difieren, detente.

```zsh
nc -vz -G 5 10.20.30.10 8443
curl -v --cacert "$ALFRED_CA" "$ALFRED_URL/health"
curl -i --cacert "$ALFRED_CA" "$ALFRED_URL/v1/models"
```

- `nc` comprueba TCP. La negociación TLS y la lista de clientes aún pueden fallar.
- En `/health` comprueba TLS 1.3, coincidencia del SAN, verificación correcta del certificado y HTTP 200 con `{"status":"healthy"}`.
- En `/v1/models` sin clave se espera HTTP 401. Repite con la clave de cliente, sin salida detallada para evitar registrar la cabecera.

```zsh
read -rs 'ALFRED_API_KEY?Clave de cliente de Alfred: '
echo
printf 'Authorization: Bearer %s\n' "$ALFRED_API_KEY" |
  curl -sS -i --cacert "$ALFRED_CA" -H @- "$ALFRED_URL/v1/models"
```

Se espera HTTP 200 con el catálogo permitido. Copia un ID exacto de `data[].id`. Para probar generación incremental, sustituye `local/modelo` y espera eventos que terminen con `data: [DONE]`. Para una respuesta JSON normal cambia `stream` a `false`.

```zsh
printf 'Authorization: Bearer %s\n' "$ALFRED_API_KEY" |
  curl -sS -N --cacert "$ALFRED_CA" -H @- -H 'Content-Type: application/json' \
    "$ALFRED_URL/v1/chat/completions" \
    -d '{"model":"local/modelo","messages":[{"role":"user","content":"Saluda en español."}],"max_tokens":128,"stream":true}'
unset ALFRED_API_KEY
```

## Conectar Unsloth Studio

En **Connections** habilita las conexiones externas si están desactivadas y selecciona **Custom**. Los nombres pueden variar según la versión.

| Campo | Valor |
|---|---|
| Connection Name | Alfred Server |
| API Type | OpenAI Chat Completions |
| Base URL | `https://10.20.30.10:8443/v1` |
| API Key | Clave de cliente creada para Studio |
| Model ID | ID devuelto por el catálogo, si se pide manualmente |

Pulsa **Test connection** y, si pasa, **Add connection** o **Save connection**. Actualiza los modelos, selecciona uno en el chat y envía una consulta. Studio añade la ruta de la operación a la URL base. Evita añadir `/chat/completions` o duplicar `/v1`.

### Si Studio indica «Couldn't reach … Is the server running?»

Ese mensaje puede agrupar errores de conexión, de certificado o de tiempo de espera. Desde la máquina donde se ejecuta el **backend** de Studio, compara estas dos consultas sin credenciales:

```zsh
curl -v "$ALFRED_URL/health"
curl -v --cacert "$ALFRED_CA" "$ALFRED_URL/health"
```

Si la primera devuelve error 60 y la segunda HTTP 200, curl necesita la CA privada. La opción [--cacert](https://curl.se/docs/sslcerts.html) solo se aplica a esa ejecución. Comprueba qué almacén usa Studio. Si el backend está en un contenedor o equipo remoto, la confianza del navegador de la Mac puede ser irrelevante.

- **Proceso iniciado en Terminal.** Si usa [HTTPX con variables de entorno habilitadas](https://www.python-httpx.org/environment_variables/), puedes definir `SSL_CERT_FILE` solo al iniciar ese proceso. Usa un conjunto PEM que conserve las raíces públicas necesarias e incluya la CA de Alfred. Las rutas con `trust_env=False` ignoran esta variable.
- **Aplicación de escritorio que usa la confianza de macOS.** Si el propietario autoriza ampliar la confianza SSL de su usuario, sigue los pasos siguientes. Las aplicaciones iniciadas desde Finder pueden ignorar las variables de Terminal.

### Confiar en la CA desde el llavero del usuario

Esta opción afecta a otras aplicaciones que consulten ese llavero y a otros certificados SSL emitidos por la misma CA. Verifica antes la huella por un canal independiente.

1. Abre **Acceso a Llaveros** y selecciona **Inicio de sesión** del usuario que ejecuta Studio.
2. Importa `ca.crt` y localiza la raíz por su nombre y huella. El script de Alfred la llama **Alfred Private Root**.
3. Abre el certificado, despliega **Confiar** y elige **Confiar siempre** únicamente para **SSL**. Conserva los valores predeterminados de los demás usos. Cierra y autoriza el cambio.
4. Cierra Studio completamente con `⌘Q`, reinicia su backend si es independiente y repite **Test connection**.

Para revertirlo, restaura los valores predeterminados de confianza o elimina solo la raíz que importaste después de comprobar su huella y las aplicaciones que dependen de ella. Consulta la [guía de Apple](https://support.apple.com/en-ie/guide/keychain-access/kyca11871/mac). No desactives la verificación TLS.

## Diagnóstico rápido

| Síntoma | Comprobación |
|---|---|
| `ping` sin respuesta o asteriscos en `traceroute` | ICMP puede estar filtrado. Prueba TCP y HTTPS directamente. |
| TCP rechazado o timeout | Comprueba proceso, IP, puerto, ruta, perfil de red, NAT y reglas. Un timeout no identifica por sí solo al firewall. |
| TCP funciona y TLS se corta | Comprueba el origen observado por Windows y la lista autorizada. |
| `curl: (6) Could not resolve host: ca.crt` | Escribe `--cacert` antes de la ruta. Para nombres DNS revisa también la resolución local. |
| `curl: (4)` al forzar la versión | Consulta `curl -V`. Prueba el comando de salud sin opciones de versión y comprueba TLS 1.3 en la salida. El listener nativo solo acepta esa versión. |
| Certificado inválido | Comprueba raíz, cadena, SAN IP, reloj y vencimiento. Usa la IP exacta del certificado. |
| 401, 403 o 429 | Revisa respectivamente credencial, permisos o modelos permitidos, y cuotas. Caddy también puede devolver 403 por origen. |
| `tls_bind_failed` o `invalid_tls_identity` | Comprueba si la IP existe y el puerto está libre, o revisa los tres archivos TLS y la correspondencia de la clave. |

Si la sesión HTTPS ya funciona, no se necesita una regla adicional para ese trayecto. Si se demuestra necesaria una excepción, solicita aprobación para restringirla al ejecutable de Alfred, TCP entrante, interfaz, IPv4 local, puerto, origen y perfil correspondiente. No cambies el perfil ni abras redes completas para resolver un error de confianza.

## Otros clientes

Alfred CLI usa fetch de Node. Define `NODE_EXTRA_CA_CERTS` con la ruta de la raíz pública solo para el proceso que lo inicia. Desktop utiliza la confianza del sistema mediante HttpClientHandler. Para el SDK de Python, con las variables de URL y CA anteriores, solicita la clave sin guardarla en el historial.

```python
import os, ssl, httpx
from getpass import getpass
from openai import OpenAI
ctx = ssl.create_default_context(cafile=os.environ["ALFRED_CA"])
ctx.minimum_version = ctx.maximum_version = ssl.TLSVersion.TLSv1_3
with OpenAI(base_url=os.environ["ALFRED_URL"] + "/v1", api_key=getpass("Clave de cliente: "),
            http_client=httpx.Client(verify=ctx)) as client:
    print([m.id for m in client.models.list()])
```

## Renovación y vuelta al modo local

La hoja generada dura 90 días. Antes del vencimiento o si cambia la IP del servidor, repite `Issue` con la misma CA en una carpeta nueva. Valida la hoja con `openssl verify -purpose sslserver -verify_ip 10.20.30.10 -CAfile ca.crt server.crt` para una CA que firme directamente. Detén el servicio, conserva el conjunto vigente como respaldo protegido, sustituye los archivos y comprueba los permisos. Actualiza la IP de escucha y las URL si cambió. Reinicia y repite las pruebas. Si la CA sigue siendo la misma, los clientes conservan su raíz.

Para volver a loopback, selecciona **Desactivar HTTPS al reiniciar** y reinicia Server. Si no arranca, con el proceso detenido guarda `{"enabled":false}` como valor de `network.https` en el archivo de configuración, conservando los demás campos. Detén también cualquier proxy externo y comprueba los puertos. Revoca por separado las claves que hayan dejado de utilizarse.

## Alternativa con Caddy

Desactiva el listener HTTPS nativo antes de utilizar el mismo puerto con Caddy. Alfred mantiene el HTTP local y comprueba Bearer, permisos y cuotas. Caddy termina TLS y filtra el origen. La plantilla tiene su propia política de protocolo. Verifica la negociación por separado. Si el proxy recibe tráfico remoto, bloquea la ruta de administración de red antes de desplegarlo.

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

## Contexto y salida en conexiones Custom

En Server 1.0.9 consulta `/v1/models` después de cargar el modelo. Si Studio conserva una ventana anterior, vuelve a consultar la lista de la conexión y comprueba el contexto mostrado. Un valor de 4096 con origen `auto_floor` indica que todavía falta una referencia mejor. Al liberar el modelo, `previous_allocation` conserva la última ventana de esa sesión para la misma configuración.

Si recibes `output_limit_exceeded`, comprueba `max_output_tokens` del modelo y fija un máximo de salida compatible en la conexión o el chat. Deja espacio para la entrada y la plantilla. Con 32768 de contexto y 8192 de salida quedan como máximo 24576 para la entrada ya formateada. El campo vacío en Studio puede usar la ventana completa para calcular el rango del control.
