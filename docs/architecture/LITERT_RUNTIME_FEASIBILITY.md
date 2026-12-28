# LiteRT-LM · viabilidad inicial

20 diciembre2026. Estado **PARTIAL**; backend Alfred no implementado ni anunciado.
No sustituye llama.cpp. Sin instalación de dependencias ni descarga de pesos.

## Versiones y contratos comprobados

La API oficial de releases identifica [v0.21.0](https://github.com/google-ai-edge/LiteRT-LM/releases/tag/v0.21.0),
publicada17dic2026, tag resuelto por `git ls-remote` a
`a38b9962f8f24a65b23d2d870770e43d7da2c8f6`. Separar ese tag estable de los
paquetes nightly del acelerador NVIDIA. El repositorio declara licencia Apache2.0
y API C++ estable; también mantiene API C. No se infiere compatibilidad ABI con
las dependencias CMake de Alfred por compartir lenguaje.
[Fuentes y guías](https://github.com/google-ai-edge/LiteRT-LM).

La [guía NVIDIA](https://developers.google.com/edge/litert/next/nvidia) requiere
Windows11 x64/Linux x86_64, RTX30 o posterior y Python>=3.11. La combinación
Gemma4 26B-A4B/TensorRT RTX requiere16GB de VRAM y queda **BLOCKED** en este host
de12GB. TensorRT RTX se selecciona como `npu`; `gpu` identifica ML Drift/WebGPU
en Windows/Linux. El acelerador usa paquetes nightly y sus librerías se cargan
desde el entorno Python. No cambiar CUDA global, PATH o driver.

Los paquetes `.litertlm` son específicos del runtime/backend. La variante GPU
del26B no es la variante indicada para TensorRT RTX. Un GGUF Gemma local no
constituye un modelo LiteRT-LM ni permite ejecutar esta PoC sin conversión y
validación adicionales.

## Modelos pequeños

La [visión general oficial](https://developers.google.com/edge/litert-lm/overview)
presenta E2B y resultados CPU Windows; esto evita descartar todo LiteRT por el
límite del26B. El README oficial presenta E4B mediante backend GPU en Windows,
pero su ejemplo activa especulación: no ejecutarlo tal cual en esta iteración.
Ninguna de esas referencias certifica E2B/E4B sobre TensorRT RTX en la RTX5070.
La matriz modelo/formato/backend debe validarse por separado.

Se enumeró el directorio local de modelos: no hay `.litertlm`. Por la prohibición
de descargar otros pesos, la PoC de carga e inferencia permanece **BLOCKED por
modelo compatible local**, no por demostrar incompatibilidad general del hardware.
No se descargan artefactos ni se instala un runtime incapaz de probarse aquí.

## Arquitectura propuesta, sin activar capacidades

Mantener el servidor público, autenticación, cuotas, scheduler y Registry únicos.
Un adaptador de motor debe ofrecer identidad, inspección de formatos, estimación,
carga/descarga, generación/cancelación y capacidades observadas. Los parámetros
exclusivos de llama.cpp no se pasan a otro motor. Selección automática solo con
evidencia del mismo runtime/backend/modelo/hardware y preferencias compatibles.

Un auxiliar local privado es candidato para aislar dependencias Python/nightly
del proceso C++; no debe publicar otro servidor de inferencia ni aceptar
proveedores remotos. Su contrato debe limitar mensajes, streaming, cancelación,
timeouts y cierre del hijo. Evaluar costes y empaquetado antes de implementarlo.

El catálogo deberá distinguir GGUF y LiteRT-LM. Los registros incluirán formato,
backend, versión, cuantización, hardware, ocupación/tarea y caché compilada por
identidad. No reusar calibraciones ni snapshots de llama.cpp. Desktop no ofrecerá
un runtime disponible hasta validar instalación, carga e inferencia reales.

Apple Metal/Core AI/Neural Engine, OpenVINO, NPU específicas, XNNPACK y demás
rutas requieren una auditoría de versión/plataforma independiente; no se declaran
efectivas en este Windows. No se ha validado distribución híbrida de pesos con
TensorRT RTX. Continúan pendientes las APIs concretas de integración, tool use,
estructurado, liberación y comparación de rendimiento con modelos compatibles.

## Contrato de integración comprobado el 21 de diciembre

El checkout aislado `out/dependencies/litert-lm-0.21`, SHA completo indicado
arriba, permite avanzar sin pesos ni dependencias binarias. Su API C pública
`c/engine.h` declara ABI **1.2.0**, distinta de la versión del producto 0.21.0.
`tests/litert_api_headers_contract.cpp` compila contra esas cabeceras y comprueba
las firmas de versión, creación de motor/sesión, streaming, cancelación y cierre.
Compilación MSVC C++20 PASS; no enlaza ni ejecuta LiteRT. El target opcional
`litert_api_headers_contract`, excluido del build normal, recibe la ruta mediante
`ALFRED_LITERT_API_HEADERS`. No incorpora el runtime al instalador.

La negociación del futuro adaptador deberá seguir estas puertas, en orden:

| Puerta | Condición exigida | Resultado actual |
|---|---|---|
| Formato | Archivo local `.litertlm`, identidad exacta y backend explícito | BLOCKED: no existe modelo local compatible |
| ABI | Consultar `litert_lm_get_api_version` de la biblioteca cargada; major compatible y símbolos requeridos | Cabeceras comprobadas; biblioteca no cargada |
| Motor | Crear settings para backend explícito y comprobar cada status; no usar default implícito | Sin ejecución |
| Especulación | Configuración Off explícita tanto en motor como sesión | DEFERRED_BY_USER; no activar variantes On/Adaptive |
| Capacidades | Evidencia por modelo/backend de texto, SSE, historial, tools y esquema | Unknown; ninguna capacidad publicada |
| Disponibilidad | Carga e inferencia integral, cancelación y recuperación correctas | No disponible para producción |

La cabecera exige serializar llamadas que comparten un handle. Los callbacks de
streaming pueden ejecutarse en hilos de la biblioteca: copiar sus datos a una
cola acotada y retornar rápidamente; no bloquearlos esperando una operación del
motor. La única llamada de ese motor permitida desde un callback no final es
cancelar. Después de cancelar, **la sesión o conversación no se puede reutilizar**;
solo eliminarla y crear otra. El adaptador debe invalidar su historial nativo y
reconstruir la siguiente sesión desde el historial autorizado del servidor.
Leer el error local en el mismo hilo que recibió el status; errores posteriores
al inicio llegan por el chunk. Cerrar sesiones/conversaciones antes del motor y
mantener vivo el contexto del callback hasta finalizar el stream.

Estas reglas definen el trabajo de implementación y evitan trasladar la
semántica de cancelación de llama.cpp a LiteRT. No demuestran soporte de tools,
JSON Schema, KV cuantizada, colocación híbrida ni niveles de razonamiento.
La prueba real continúa pendiente por el modelo local; no requiere que el usuario
descargue pesos mientras siga vigente su restricción.

## Prototipo aislado de contratos · 27 diciembre

`experiments/litert_lm_contract.py` convierte parte de esas obligaciones en código
ejecutable independiente, sin importar/cargar LiteRT ni abrir modelos. No se
incluye en el motor, sus dependencias ni el instalador. Estado **EXPERIMENTAL**.
Negocia formato separado de GGUF, ABI1.2/símbolos mínimos, backend explícito y
evidencia exacta por modelo/runtime/hardware/controlador. Cabeceras o símbolos
solos no demuestran disponibilidad. Datos de clientes no son observaciones de
validación; solo el futuro adaptador confiable podrá producirlas. Conflictos con
evidencia negativa no promueven capacidades; tools/Schema/streaming/esfuerzos
sin prueba quedan unknown. Especulación distinta de Off se rechaza.

Mailbox acotado por chunks y bytes, sin espera por espacio: saturación pide
cancelación e invalida la sesión. Conserva el contexto del callback hasta el
evento final; no permite reutilizar sesión cancelada ni aceptar chunks tardíos.
Sus mutexes son breves; no se afirma implementación lock-free ni callback nativo
probado. El adaptador C real, serialización de handles, errores por hilo y ciclo
de vida del motor siguen pendientes.

`tests/test_litert_adapter_contract.py`:11 contratos simulados PASS. Incluyen
identidades distintas, prueba integral ausente, conflictos, cola llena, límites
finitos y cancelación. **No constituyen inferencia, streaming ni negociación con
una biblioteca LiteRT real.** La prueba real sigue BLOCKED por modelo compatible
local; no se descargó nada ni se anunció capacidad de producción.
