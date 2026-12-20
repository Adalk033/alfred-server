# Acceso a datos de Server en Windows

## Causa y corrección

`secure_data_directory()` sustituía la DACL heredada por
`D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;OW)`. `OW` es OWNER RIGHTS: evalúa el
propietario del objeto, no identifica permanentemente la cuenta que usa Alfred.
Un objeto creado por un proceso elevado puede tener como propietario
Administradores. El token normal de esa cuenta no obtiene entonces el acceso
concedido al propietario Administradores. La descarga se ejecuta en Server;
Desktop no asigna un modo administrativo al registro del modelo.

La corrección usa el SID `TokenUser` del proceso y SYSTEM, con Control total
heredable en archivos y subcarpetas y DACL protegida. No concede acceso a Everyone,
Users o Administrators. No cambia permisos de los GGUF importados externos.
El instalador ya declara `PrivilegesRequired=lowest`; no se modifica.

La misma función se llama desde `ServerDataLock` y `ServerStore`, por lo que
el ejecutable anterior puede volver a poner la ACL defectuosa al arrancar.
Una reparación duradera exige usar el ejecutable corregido.

`Cannot read server configuration` ocurre al abrir `server.json`, antes de
crear el almacén y proteger el directorio. Por eso una actualización no puede
reparar automáticamente ese bloqueo al iniciar. Asimismo, `safe_model_path`
rechaza errores de acceso al inspeccionar componentes y devuelve un mensaje
genérico que también menciona raíces/enlaces; ese mensaje no prueba un enlace.

## Recuperación explícita de un perfil existente

No se cambian automáticamente las ACL del perfil habitual. Cerrar Server y no
ejecutar versiones anteriores contra ese perfil después de repararlo. No borrar
la configuración, base, claves ni modelos; no volver a descargar pesos.

`scripts/repair-data-access.ps1` permite preparar una reparación sin aplicarla.
Requiere ruta explícita de datos, SID de la cuenta normal y destino nuevo de
backup fuera de los datos. El backup contiene únicamente rutas y descriptores
de seguridad. Rechaza enlaces/reparse points. No cambia propietarios, contenido,
claves ni reglas de denegación. Conserva reglas existentes y añade a esa cuenta
una concesión explícita, también en descendientes protegidos.

Obtener `whoami /user` desde la sesión habitual; si se eleva usando otra cuenta,
no utilizar el SID de esa otra cuenta. Ejemplo desde PowerShell, en este checkout:

```powershell
$accountSid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
.\scripts\repair-data-access.ps1 `
  -DataDirectory 'C:\Users\adal_\AppData\Local\AlfredServer' `
  -UserSid $accountSid `
  -BackupPath 'H:\Projects\Alfreds\alfred-server\out\data-acl-before-repair.json'
```

Sin `-Apply` solo enumera y prepara el plan. La enumeración puede necesitar
elevación si ya se ha perdido acceso. Agregar `-Apply` solicita confirmación
antes de guardar el backup y cambiar permisos. Si no puede leer **todas** las
ACL o guardar el backup, no inicia cambios. Un fallo durante la aplicación se
detiene, puede dejar una reparación parcial y conserva el backup. Una regla
explícita de denegación puede seguir bloqueando el acceso y requiere diagnóstico.

El backup permite restaurar las DACL con `SetSecurityDescriptorSddlForm` y
`AccessControlSections.Access`; no restaurar propietarios ni ACL ajenas al perfil.
No ejecutar esa restauración con Server activo. No se ha aplicado la reparación
al perfil habitual durante el desarrollo.

## Verificación

`data_directory_acl`, registrado en CTest Windows, comprueba configuración,
subcarpetas y modelo: acceso efectivo con Administrators deshabilitado y un
descriptor cuyo propietario es Administrators; concesiones limitadas a la cuenta
y SYSTEM; creación, publicación por rename y reapertura con token restringido;
reinicialización del directorio. Solo usa archivos sintéticos en el build.
No descarga modelos ni modifica el perfil habitual. El token de prueba se debe
ejecutar fuera de la restricción adicional del sandbox del agente.

La validación de generación de un GGUF real y el uso del perfil habitual deben
registrarse por separado; esta prueba no certifica Muse ni rendimiento de CUDA.

### Resultado de esta corrección (20 diciembre 2026)

- CPU Release nuevo en `out/aclfix1220-cpu`: CTest **16/16 PASS**.
- La misma regresión aislada falla con `security.cpp` original y pasa corregida.
- Qwen3.5-9B-Q5_K_M existente: carga a 8192, generación JSON exacta con fin `stop`
  y descarga por HTTP **PASS** en el ejecutable corregido; token administrativo
  deshabilitado, perfil temporal. No se ha probado Muse después de una reparación.
- Recuperación: PLAN_ONLY, aplicación sobre cinco objetos sintéticos, backup,
  conservación de contenido, WhatIf sin escritura y rechazo de SID amplio PASS.
- Primera ejecución de la prueba ACL dentro del sandbox: FAIL por restricciones
  adicionales del token; repetición fuera del sandbox con token normal PASS.
  No se confunde con el control negativo intencionado de la fuente original.
- Identidades y límites en [evidencia](evidence/windows-data-access-1220.json).
  Build CPU, no validación de CUDA ni nueva versión/instalador. Perfil habitual
  sin cambios: su reparación y uso del ejecutable corregido siguen pendientes.
