# Clientes y validación de red

Contrato soportado: Server 1.0 / Desktop 1.0 / CLI 0.5.0 / SDK Python OpenAI 3.63.0. El SDK usa únicamente `OpenAI(base_url=..., api_key=...)` y Chat Completions, sin SDK Alfred. Cada cliente debe tener su propia clave y modelo del catálogo autorizado. Desktop/CLI construyen personalidad, historial, documentos y herramientas; Server conserva inferencia, GGUF, claves y contabilidad.

## Prueba reproducible desde un segundo host

Esta prueba NO se ejecutó: el entorno solo dispone de un host, sin terminador TLS remoto preparado. Las pruebas localhost son locales. No se desactiva validación TLS ni se inventa un resultado remoto.

1. Requisito previo: disponer de un segundo equipo y una entrada HTTPS ya autorizada, con certificado de una CA confiable y upstream al listener loopback. En el host del servidor, iniciar el binario independiente con `serve --host 127.0.0.1 --port 8080 --data-dir <directorio-privado>`, modelos ya importados y modo offline si se requiere. Mantener el puerto 8080 sin exposición de red. Este plan no instala/configura proxies, VPN ni firewall; si no existe esa infraestructura, la comprobación queda pendiente y requiere preparación independiente autorizada.
2. Crear tres claves separadas con `inference:execute,models:read,usage:read`, limitadas a los modelos de prueba. Guardarlas en los almacenes del cliente, sin comandos/logs con secretos. Usar un FQDN válido y `https://<FQDN>/v1`; si hay prefijo, preservarlo en proxy y base URL. No confiar en cabeceras reenviadas para autorización.
3. Desde el segundo host, probar Desktop, CLI y SDK con JSON y SSE, mensajes en español/UTF-8 y parámetros distintos. Comparar usage exacto por request y asegurar que cada clave ve solo su consumo. Intentar una operación administrativa con clave de inferencia: debe devolver 403.
4. Interrumpir la conexión durante SSE: el cliente debe informar interrupción, sin éxito sintético ni ejecución de tool parcial. Restaurar red y reanudar explícitamente la sesión; verificar ausencia de efectos duplicados. Reiniciar Server, comprobar persistencia y reconectar.
5. Probar certificado no confiable/nombre incorrecto y HTTP remoto: clientes deben rechazar. Revocar una clave de prueba y comprobar 401 sin afectar las otras. Registrar versiones, host, CA usada (sin clave privada), tiempos, request IDs, códigos y resultados, sin prompts privados ni credenciales.

No hay instalador/servicio/Docker nuevo del servidor. La integración Docker del CLI permanece: inicialmente el daemon Linux no estaba disponible; en la continuación se verificó y ambos tests reales pasaron con la imagen Node 22 existente. OpenRouter y fase 12 no se ejecutaron.

## Procedimiento Mac/laptop y clientes gráficos

La fase 12 del plan de estabilización actual sí incluye interoperabilidad; no debe confundirse con la distribución excluida del roadmap anterior. Localhost prueba solo un cliente en el mismo equipo. Si no hay segundo dispositivo y HTTPS confiable disponible, su estado continúa pendiente, aunque HTTP/SDK/CLI locales pasen.

En una terminal privada de la Mac, cargar una clave restringida desde su almacén seguro a `ALFRED_API_KEY`, sin guardarla en el historial. Usar el FQDN real con certificado válido; nunca `-k` ni desactivar verificación TLS:

```sh
curl --fail-with-body --config - <<EOF
url = "https://<FQDN>/v1/models"
header = "Authorization: Bearer ${ALFRED_API_KEY}"
EOF
curl --no-buffer --fail-with-body --config - <<EOF
url = "https://<FQDN>/v1/chat/completions"
header = "Authorization: Bearer ${ALFRED_API_KEY}"
header = "Content-Type: application/json"
data = "{\"model\":\"<ID-del-catalogo>\",\"messages\":[{\"role\":\"user\",\"content\":\"Responde hola.\"}],\"max_tokens\":512,\"stream\":true,\"stream_options\":{\"include_usage\":true}}"
EOF
```

La configuración stdin evita poner la clave en los argumentos de curl. No habilitar trazas del shell/HTTP. Para medir, añadir al bloque config `write-out = "\nconnect=%{time_connect}s tls=%{time_appconnect}s first_byte=%{time_starttransfer}s total=%{time_total}s\n"`. Conexión/TLS describen el establecimiento del transporte; primer byte incluye preparación del servidor y el frame de role inicial, no equivale al primer token generado. Comparar con `alfred.telemetry` y `timings` sin llamar a esa diferencia latencia de red pura. Cortar el segundo comando durante el stream, verificar asentamiento administrativo y volver a pedir una respuesta. Intentar acceso administrativo con esa clave debe devolver 403. Revocarla al finalizar y conservar solo resultados saneados.

Las ventanas largas requieren un timeout de cliente y servidor coherente: el ensayo Inkling32K usó límite180s y unos143s por solicitud; el default del servidor120s no cubre esa configuración. Ajustar ese límite en un perfil de prueba autorizado y el cliente por encima de él, nunca cambiar el perfil real automáticamente. La cola comparte ese presupuesto, porque existe un solo slot.

Un cliente gráfico compatible debe permitir base URL `https://<FQDN>/v1`, Bearer y el ID exacto del catálogo, sin depender de extensiones Alfred. Probar catálogo, JSON, SSE, cancelación y tool calling únicamente si el cliente transmite tools y el modelo lo admite. La revisión local de Studio documenta servidores externos en `studio/INFERENCE_ENGINES.md`, sección Settings > Connections; esa capacidad documentada no equivale a una prueba de su UI instalada. No instalar ni cambiar la configuración real de un cliente para convertir una prueba pendiente en PASS.
