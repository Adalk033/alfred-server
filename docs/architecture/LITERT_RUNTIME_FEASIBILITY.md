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
