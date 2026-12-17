# Auditoría Unsloth 0.1.935 · 2026-12-16

## Identidad y alcance

La referencia oficial encontrada es **v0.1.935-beta**, no un tag estable
v0.1.935. Resuelve a `d199f17f0726e43e6d13a9ca5d0a3f5a09fa619c` en
`https://github.com/unslothai/unsloth`. La [release oficial](https://github.com/unslothai/unsloth/releases/tag/v0.1.935-beta)
describe una distribución beta de Studio/ecosistema. No identifica la versión
de libllama: `unsloth/_version.py` declara `2026.12.9` y Studio incorpora metadatos
de release durante el empaquetado. La versión del motor debe identificarse
independientemente por ejecutable, repositorio y commit; sus tests de procedencia
contemplan `unslothai/llama.cpp`, distinto del upstream utilizado por Alfred.
El runtime histórico `963971fd8` sigue sin procedencia inequívoca.

Se estudió un clon separado en `out/dependencies/unsloth-0.1.935`, detached en
el commit anterior. El repositorio habitual no se modificó. Comparación contra
la revisión estudiada anteriormente `c7e65d0455`: el subárbol
`studio/backend/core/inference` cambia 21 archivos, 1010 inserciones y 192
eliminaciones. Evidencia reproducible: `git diff c7e65d0455 HEAD --
studio/backend/core/inference` dentro del clon. No se ejecutó Studio ni se
certificó su rendimiento en esta máquina.

## Hallazgos utilizables

| Área y evidencia de fuente | Comparación con Alfred | Categoría y decisión |
|---|---|---|
| Contexto nativo en catálogo descargado, `f4472efffa` | Alfred ya distingue declarado, anunciado, estimado, histórico y asignado | 1, ya disponible; conservar distinción y no certificar memoria desde GGUF |
| Auto de Strata sin imponer 4096, `cf37634e90` | Alfred usa `common_fit_params` y grafo no_alloc de la arquitectura | 1/5; ninguna regla de Strata se traslada a GGUF arbitrarios |
| Qwen4 residente: microlote mayor y estimación QSA corregida, `f21fe8970b` | La sonda nativa de Alfred mide el grafo en vez de mantener una fórmula de máscara | 2/4; aprovechar kernels upstream y comparar candidatos propios antes de cambiar defaults |
| Qwen4 con expertos host y enlace PCIe lento, mismo commit | Importa la tasa de fallos de caché y el coste de transferencias, no solo capas GPU | 4/5; requiere profiling y medición en RTX5070; cifras de Ada48GB/3090 no son evidencia local |
| Tabla de lookup en coste de expertos ROCm, `073a9841b9` | Alfred Windows usa CUDA, no ROCm | 5/6 en este backend; idea de contabilizar todos los buffers sí es relevante |
| MTP+Ngram con expertos derramados, `ef7c705b77` | Especulación aplazada por el usuario | 7, DEFERRED_BY_USER; no habilitar ni cambiar defaults |
| Caché de recuperación de razonamiento por cuenta/hilo, `34246d38f0` | Alfred separa estado por credencial/modelo/configuración | 1/4; conservar aislamiento, sin importar conversaciones ni cachés de Studio |
| Importación de imágenes Hermes, `6d564198b8` | Alfred mantiene contrato textual y alias reasoning | 6 para inferencia multimodal actual; no anunciar soporte de imágenes |
| Herramientas que piden autorización, `68630d53b3` | Alfred produce tool calls pero no ejecuta herramientas | 1/6; la política del agente pertenece al cliente |
| ChatML/BOS y exportación GGUF, commit de la release | Tokenización y plantillas de Alfred pertenecen al runtime nativo | 3/5; validar modelos Mistral existentes, no reescribir pesos originales |

La release también anuncia DeepSeek-V4.1-Flash, offload de Engram, asistentes,
grupos de modelos y cambios de interfaz. Esos anuncios no demuestran mejoras
en Qwen3.5, Inkling, GPT-OSS o Gemma del usuario. No se añade Engram/SSD como
sustituto de RAM ni se presupone que un modelo de otra escala cabe en este host.

## Contexto, memoria y controles

Los módulos `llama_server_args.py`, `llama_admission.py`, `local_model_resolver.py`
y `llama_cpp.py` separan overrides de contexto, fallback, capacidad del modelo,
slots, presupuesto de salida y disposición de KV. Un cache unificado puede
anunciar capacidad por slot que no equivale a memoria independiente para cada
solicitud. Alfred conserva un slot y su admisión actual; no anuncia concurrencia
del motor por adoptar una biblioteca más reciente.

Studio reconoce capacidades de ciertos binarios mediante marcadores y versiones,
incluidas variantes de Inkling banded y caché de expertos pageable. Esa detección
es específica de sus builds. Alfred puede consultar su propia API enlazada y
medir buffers reales; no debe inferir capacidades mediante una versión comercial
de Studio. Contexto pedido manualmente no equivale a contexto seguro: Alfred
conserva reservas de salida, RAM/VRAM y el rechazo explícito si no cabe.

Batch, microbatch, hilos, Flash Attention, KV y offload siguen siendo dimensiones
distintas. No hay evidencia nueva aquí que justifique seleccionar automáticamente
FA, cambiar el umbral estático de CUDA por petición o promover una recomendación
sin cinco medidas y held-out. Prefill/decode/TTFT y colocación real deben medirse
por separado. Prefix caching y checkpoints de Studio no sustituyen las garantías
de aislamiento, cancelación y retención de Alfred por analogía.

## Licencias y límites

`studio/LICENSE.AGPL-3.0` y cabeceras de Studio declaran AGPL-3.0-only; el árbol
contiene además componentes Apache y dependencias con licencias independientes.
Categoría 8: estudiar comportamiento no autoriza copiar Studio a Alfred.
No se copió código, no se añadió dependencia Studio y no se trasladaron sus
heurísticas. Las adaptaciones de Alfred son propias y reutilizan APIs de
llama.cpp. Ningún resultado de esta auditoría es un benchmark A/B de Studio.
