# Clientes y validación de red

Contrato soportado: Server 1.0 / Desktop 1.0 / CLI 0.5.0 / SDK Python OpenAI 3.63.0. El SDK usa únicamente `OpenAI(base_url=..., api_key=...)` y Chat Completions, sin SDK Alfred. Cada cliente debe tener su propia clave y modelo del catálogo autorizado. Desktop/CLI construyen personalidad, historial, documentos y herramientas; Server conserva inferencia, GGUF, claves y contabilidad.

## Prueba reproducible desde un segundo host

Esta prueba NO se ejecutó: el entorno solo dispone de un host, sin terminador TLS remoto preparado. Las pruebas localhost son locales. No se desactiva validación TLS ni se inventa un resultado remoto.

1. En el host del servidor, iniciar el binario independiente con `serve --host 127.0.0.1 --port 8080 --data-dir <directorio-privado>`, modelos ya importados y modo offline si se requiere. Instalar/configurar separadamente un reverse proxy TLS autorizado en ese host, con certificado de una CA confiable y upstream loopback. Mantener el puerto 8080 sin exposición de red.
2. Crear tres claves separadas con `inference:execute,models:read,usage:read`, limitadas a los modelos de prueba. Guardarlas en los almacenes del cliente, sin comandos/logs con secretos. Usar un FQDN válido y `https://<FQDN>/v1`; si hay prefijo, preservarlo en proxy y base URL. No confiar en cabeceras reenviadas para autorización.
3. Desde el segundo host, probar Desktop, CLI y SDK con JSON y SSE, mensajes en español/UTF-8 y parámetros distintos. Comparar usage exacto por request y asegurar que cada clave ve solo su consumo. Intentar una operación administrativa con clave de inferencia: debe devolver 403.
4. Interrumpir la conexión durante SSE: el cliente debe informar interrupción, sin éxito sintético ni ejecución de tool parcial. Restaurar red y reanudar explícitamente la sesión; verificar ausencia de efectos duplicados. Reiniciar Server, comprobar persistencia y reconectar.
5. Probar certificado no confiable/nombre incorrecto y HTTP remoto: clientes deben rechazar. Revocar una clave de prueba y comprobar 401 sin afectar las otras. Registrar versiones, host, CA usada (sin clave privada), tiempos, request IDs, códigos y resultados, sin prompts privados ni credenciales.

No hay instalador/servicio/Docker nuevo del servidor. La integración Docker del CLI permanece: inicialmente el daemon Linux no estaba disponible; en la continuación se verificó y ambos tests reales pasaron con la imagen Node 22 existente. OpenRouter y fase 12 no se ejecutaron.
