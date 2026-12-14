# Planificación de recursos

Este documento describe el contrato y las políticas del planificador. Los resultados de cada ejecución se conservan por separado.

El motor conserva llama.cpp `1579b02545274244eb159d204218d8dfab37baf0`. Su biblioteca `llama-common` expone `common_fit_params`, `common_fit_measure` y `common_memory_breakdown_rows` en `common/fit.h`; no es necesario ejecutar llama-server ni trasladar sus argumentos a Alfred por analogía.

`plan_model_resources(LLMConfig)` crea un modelo y contexto con `no_alloc`: llama.cpp construye el grafo específico de la arquitectura y desglosa pesos, contexto y cómputo por dispositivo/host. El componente de contexto incluye la memoria recurrente cuando el modelo la utiliza. No se aplica una fórmula universal de bytes KV por token ni se asignan pesos para esta estimación. La simulación sí consume memoria de metadatos y trabajo del planificador.

La medición se repite para la configuración final. Alfred verifica memoria libre por dispositivo y RAM disponible, con la reserva configurada. Esto complementa el ajuste de llama.cpp, que declara asumir RAM ilimitada. La comprobación es conservadora con pesos en mmap y no garantiza una carga si otros procesos consumen memoria entre la estimación y la asignación. No se suman RAM y VRAM como una capacidad intercambiable. El estado `estimated_fit` siempre tiene `allocated_context_length: null` y `allocation_verified: false`.

La carga realiza primero su propio plan con los recursos presentes, una única asignación de pesos y contexto, y ninguna secuencia ilimitada de recuperación. Si no cabe, devuelve error con alternativas explícitas. No reduce un contexto positivo ni cambia una selección GPU a CPU total. Al finalizar una carga real se consultan `llama_n_ctx`, `llama_n_ctx_seq`, `llama_n_batch`, `llama_n_ubatch`, `llama_n_threads`, `llama_n_threads_batch`, `llama_n_seq_max` y el desglose de buffers del contexto real. Solo entonces el estado pasa a `allocated` y `allocation_verified: true`. Descargar el modelo invalida esos campos. Un plan consultado mientras existe otro modelo en memoria es conservador: esa ocupación continúa incluida en la memoria disponible.

## Perfiles y parámetros

Desde 1.0.11, `tensor_placement_overrides` enumera patrones de tensores y buffers elegidos por el fitter nativo. Un `n_gpu_layers` de 49 puede coexistir con expertos en CPU; no significa que todos los pesos estén en GPU. La lista es diagnóstica, no una preferencia adicional ni contenido de solicitudes. Los bytes estimados y asignados siguen separados.

`tests/context_estimates.py` permite barridas dirigidas de contexto/microlote/KV/Flash Attention. `--reuse-process` usa un registro aislado y PATCH de preferencias antes de volver a planificar. `--planner ... --free-bytes ...` reproduce un snapshot del controlador con la sonda nativa, SWA compacto y sin asignar pesos: no representa presión física ni prueba de carga. Conservar parámetros, hash de la sonda, hash del ejecutable y resultados no monótonos. Ninguna de estas sondas promociona calibraciones ni cambia defaults del usuario.

`load_profile` es `manual` por defecto, preservando la configuración existente. `n_ctx: 0` y `n_gpu_layers: -1` son valores auto que requieren un perfil automático. Un contexto positivo y capas GPU no negativas son restricciones del usuario en todos los perfiles. `n_gpu_layers: 0` selecciona CPU explícitamente.

| Perfil | Política cuando los parámetros son auto |
|---|---|
| `manual` | No ajusta contexto ni ubicación. Rechaza los valores auto. |
| `auto` | Ajuste de llama.cpp según memoria actual, contexto nativo y reserva. Con contexto y capas automáticos, sin MTP, si el primer candidato cabe justo en el mínimo configurado se intenta mejorar probando 32768, 16384 y 8192 en ese orden, solo por encima del resultado inicial y dentro del contexto nativo. Se acepta el primer ajuste exacto con RAM verificada y reserva disponible. El resultado inicial sigue disponible si todos fallan. Las ventanas iniciales superiores se conservan. |
| `performance` | Exige offload GPU completo y ajusta contexto; falla si el conjunto no cabe. |
| `long_context` | Intenta contexto nativo con offload parcial si hace falta; si no cabe, busca el mayor contexto viable verificado por debajo del nativo. |

Los perfiles pueden producir el mismo resultado cuando todas las restricciones caben. El resultado cambia con arquitectura, cuantización, caché, batch, microbatch y hardware; no son tablas de tamaños idénticos para todos los modelos. `fit_min_context` (4096 por defecto) es el mínimo para contexto auto y `fit_margin_bytes` (1 GiB por defecto) reserva memoria en cada dispositivo y en el host. El primer intento Long Context solicita contexto nativo mediante el mecanismo oficial `UINT32_MAX` de fit.

Estos son objetivos de ubicación y ajuste, no una optimización experimental de throughput. Auto y Performance aún pueden elegir la misma ventana; no se afirma que maximizar contexto maximice rendimiento. Una recomendación medida debe conservar modelo/hash, revisión del motor, backend/hardware, configuración efectiva, fixture, calidad y repeticiones. Cambiar cualquiera de esas condiciones exige volver a validarla. No se ejecutan benchmarks durante cada carga ni se sustituyen controles explícitos por resultados históricos. Long Context puede pagar un coste considerable de prefill y offload CPU; una asignación exitosa no certifica calidad ni latencia a esa ocupación.

## Prefijos en arquitecturas híbridas

La coincidencia de tokens permite intentar reutilización, pero la atención y el estado recurrente deben admitir el mismo retroceso. Alfred llama `llama_memory_seq_rm`; si el runtime lo rechaza, realiza como máximo un prefill completo. En la revisión fijada, `src/llama-memory-recurrent.cpp` rechaza retrocesos sin un snapshot compatible, y `src/llama-memory-hybrid.cpp` propaga esa condición. Alfred no configura `n_rs_seq` ni conserva checkpoints recurrentes. Esto explica cero reutilización para solicitudes idénticas que necesitan retroceder sobre la generación previa; no demuestra una imposibilidad universal de los modelos híbridos.

Las APIs públicas `llama_state_seq_*_ext` con `LLAMA_STATE_SEQ_FLAGS_PARTIAL_ONLY` existen en esta revisión, pero introducir checkpoints requiere validar memoria, restauración e aislamiento. Los snapshots recurrentes se consideran experimentales upstream y no se activan implícitamente. Un prefijo que continúa todo el estado ya evaluado puede reutilizarse sin ese retroceso; el contrato opt-in del motor registra ambas condiciones. El ámbito de caché incluye credencial y modelo; cambiar de ámbito limpia el estado antes de comparar tokens. Los detalles públicos muestran solo un booleano de cambio de ámbito, nunca su identificador ni los tokens privados.

Múltiples secuencias existen en llama.cpp, pero continuous batching exigiría cambiar scheduler, batches, contabilidad y aislamiento. Alfred mantiene un slot exclusivo y una cola FIFO acotada. La capacidad del runtime no se publica como múltiples inferencias simultáneas ya implementadas.

Si ese intento falla, o un ajuste Auto/Performance cabe en los dispositivos pero supera RAM, se buscan contextos menores sin asignar pesos. Cada candidato vuelve a resolver capas auto y verifica el grafo frente a RAM, VRAM y reserva. La búsqueda binaria utiliza múltiplos de 256, respeta `fit_min_context` (o el contexto nativo si fuera menor), conserva todos los candidatos y fallos y permite como máximo doce evaluaciones incluyendo el intento inicial. Los contextos positivos nunca entran en esta búsqueda. Tampoco se autoriza CPU total implícita. El resultado es el mayor candidato viable efectivamente verificado bajo el presupuesto; no se promete un óptimo global sobre ubicaciones no exploradas ni sobre memoria cambiante. Cada llamada de fit de llama.cpp puede hacer probes `no_alloc` internos adicionales: el límite de doce aplica candidatos y medidas explícitas de Alfred, no los pasos privados del algoritmo de llama.cpp.

El plan registra contexto nativo, solicitado y estimado; contexto asignado, por slot, utilizado y disponible; configuración enviada al motor; cambios del ajuste y su causa; memoria simulada y buffers asignados. Solo existe un slot de ejecución en esta versión. El número utilizado se basa en el prefijo que el motor realmente decodificó; el último token emitido puede no haberse evaluado aún para producir logits.

La selección efectiva de Flash Attention no tiene getter en la API pública de contexto de esta revisión. Se registra el parámetro enviado y el campo `flash_attention_active` permanece `null`, sin convertir `auto` en una afirmación de activación. La compatibilidad de caché se verifica mediante la construcción del grafo; V cuantizada con Flash Attention explícitamente desactivada se rechaza antes de llamar al motor. La antigua desactivación global basada en `head_dim > 256` se elimina: no representa las capacidades de todos los kernels de esta revisión.

## Concurrencia y observabilidad

Las funciones fit cambian temporalmente el logger global de llama.cpp. Un mutex compartido serializa planificación, carga, limpieza y decode en todas las instancias Alfred del proceso. La consulta de planificación puede esperar a una generación; no implica múltiples contextos simultáneos.

`engine_capabilities()` enumera dispositivos y propiedades reales de ggml, revisión y compilador del runtime, offload, mmap/mlock y tipos de caché aceptados por Alfred. Distingue memoria dedicada, compartida/unificada y de sistema. Disponibilidad de Flash Attention y compatibilidad de formatos requieren un modelo concreto; tensor split existe en el motor pero aún no es configurable por Alfred. No se anuncian estas funciones como verificadas universalmente.

El reporte de hardware conserva aliases existentes y añade sistema/arquitectura, CPU, hilos y núcleos físicos observados, RAM total/disponible, working set/privados/pico del proceso en Windows, VRAM dedicada y compute capability obtenida del runtime CUDA. La memoria compartida no consultada se devuelve como `null`. El pico del proceso es un contador OS de toda su vida; no es un pico por solicitud ni la memoria global de GPU.

## Validación

`test_resource_planner` sin argumentos prueba errores controlados, ausencia de asignaciones inventadas y búsqueda sintética (límite de intentos, alineación, brackets, mayor contexto válido, mínimos y agotamiento de presupuesto) sin pesos. Su variante opt-in `test_resource_planner <modelo.gguf> cuda|cpu` compara plan y asignación real, incluyendo invalidación al descargar. Los resultados y tiempos de los modelos locales deben conservarse en evidencia del plan; una prueba unitaria o compilación satisfactoria no demuestra un perfil de rendimiento.

El helper compatible `estimate_model_fit` acepta únicamente tamaño de archivo y contexto; devuelve `assessment: unknown`, sin fórmula KV, elección de GPU ni suma de RAM/VRAM. Su campo histórico `estimated_memory_bytes` contiene únicamente el tamaño serializado de pesos, etiquetado explícitamente como insuficiente para calcular memoria total. No representa un mínimo de RAM residente cuando se usa mmap. Las solicitudes con identidad de modelo pueden utilizar el nuevo planificador con metadatos.
