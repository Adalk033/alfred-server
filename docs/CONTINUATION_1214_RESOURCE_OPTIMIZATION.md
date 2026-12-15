# Continuación de recursos · 14 de diciembre de 2026

Estado global `PARTIAL`; Server actualizado de 1.0.11 a 1.0.12 y Desktop permanece en 1.0.9. Un agente, sin despliegue ni push; sin cambios en pesos, instalación habitual, credenciales o Unsloth. Las evidencias anteriores se conservan como resultados históricos.

## Política vigente de estabilidad

Por instrucción expresa del usuario, los criterios de 8 y 24 horas son `DEFERRED_BY_USER` hasta la consolidación final. Se mantienen `tests/endurance.py` y sus instrucciones históricas. No ejecutar pruebas de varias horas durante estas optimizaciones. Mantener pruebas cortas, ciclos de carga/descarga, liberación de recursos, detección de fugas y regresiones CPU/CUDA. El aplazamiento no bloquea fases ni instaladores y no acredita estabilidad prolongada.

## Validación real reportada por el usuario

OpenCode en macOS, Qwen4 xhigh: descubrimiento, `/effort`, razonamiento histórico, inspección del proyecto, lecturas y herramientas, continuación tras herramientas, compactación y análisis posterior satisfactorios; sin `Unsupported parameter`. La interfaz informó 4 pensamientos, 10 lecturas, 2 herramientas, compactación de 19.3K de entrada/1.1K de salida y 3m33s. Son observaciones reportadas por el usuario, sin repetir ni inspeccionar remotamente su proyecto. La afirmación del agente de no modificar archivos no se comprobó con git. El defecto original de `reasoning_content` queda validado en esta ruta. Otros esfuerzos, escritura/pruebas, umbral de compactación y overlay siguen fuera de esta evidencia. Las tasas del cliente 802.1/78.1/294.8 no se interpretan como decode del servidor; la duplicación de texto copiado es incierta.

## Alcance técnico

Prioridad: Inkling, Qwen4, Plan Cache, Calibration Registry, selección automática y prefix caching convencional. Runtime integrado conservado en `1579b02545274244eb159d204218d8dfab37baf0`; no se establece 1024 como política global de offload. Una asignación o estimación no valida calidad a ocupación alta.

## Investigación de Inkling

La sonda `test_resource_planner` admite el argumento optativo final `trace`. Activa `GGML_SCHED_DEBUG=2` antes de inicializar el backend, filtra líneas en memoria y conserva únicamente metadatos técnicos acotados. Descarta el resto del log. No modifica el runtime fijado ni introduce diagnóstico en producción. El proceso de sonda debe ser nuevo para cada valor de `GGML_OP_OFFLOAD_MIN_BATCH`: CUDA lee esa variable una vez al inicializar el backend; no es un control seguro por etapa o solicitud. Cambiarla durante generación no implementa prefill/decode independientes.

En replay de 10498342912 bytes libres, F16, SWA compacto, contexto 98304, batch 512/microbatch 256, umbral 32 reproduce unos 3480 MiB de cómputo GPU frente a unos 394 MiB con 1024. Se observan entradas CUDA de expertos `blk.*.ffn_gate_up_exps.weight` y `ffn_down_exps.weight`. Por ejemplo `blk.5.ffn_gate_up_exps.weight` tiene dimensiones GGUF `[2304,2304,128,1]`, tipo IQ2_XXS y **175177728 bytes exactos**. El tamaño mostrado por scheduler para ese tensor es redondeado (167 MiB). `output.weight` mide 246053376 bytes y `[2304,201024,1,1]` IQ4_XS. El trace incluye probes intermedios del fitter: no sumar sus entradas únicas como si fueran simultáneamente el pico del grafo final.

El scheduler integrado crea copias al consumir en otro backend una entrada cuyo buffer no es compatible (`ggml-backend.cpp`, construcción de splits). Añade dependencias para asignarlas al comienzo del split e intenta permitir reutilización al iniciar otro split por pesos offloaded. La observación de expertos como entradas de splits identifica transferencias concretas que antes faltaban en el diagnóstico. No demuestra todavía los lifetimes exactos de cada copia, memoria reutilizada ni una equivalencia entre la suma de esas entradas y el buffer reservado. No se atribuye el salto únicamente al sesgo posicional. Los valores de nodos y fuentes provenientes del logger pueden estar truncados por el propio runtime; las dimensiones y bytes exactos proceden del directorio GGUF, sin leer valores de tensores.

La referencia local 963971fd8 sigue siendo un binario con DLLs, sin checkout reproducible confirmado de su fuente. Se conservan los hashes y diferencias de compilador de la evidencia 1.0.11. No se atribuye una mejora a un commit/kernel concreto sin esa identidad. No se copió código AGPL de Studio ni se actualizó masivamente la dependencia. La comparación de referencia anterior no es una prueba A/B del mismo runtime.

## Plan Cache

Server 1.0.12 incorpora candidatos de colocación en memoria compartidos entre estimación y **carga real**, ocho entradas/60 segundos, con cadenas de patrones propias. El hit evita `common_fit_params` pero ejecuta `common_fit_measure`, conserva reserva y verifica RAM/VRAM actuales. Fallar esa puerta vuelve al fitter. La identidad, exclusiones y límites se describen en [Resource Planner](architecture/RESOURCE_PLANNER.md). No hay persistencia ni migración de base de datos. La historia de capacidad y la caché de GET continúan siendo mecanismos distintos. El contexto automático no usa esta caché todavía.

## Registry, selección automática y prefijos

La inspección confirma retención actual de **64** calibraciones, prioridad para retirar identidades obsoletas y un frente contexto/latencia/decode acotado cuando se alcanza el límite. La tarea medida sigue siendo `short_identifier_v1_cold_prefix`, cinco repeticiones tras un calentamiento, con calidad exacta. Esto no representa programación, documentos, herramientas ni alta ocupación. No se amplía la retención ni se promueven las sondas del fitter a calibraciones. La futura comparación multidimensional debe separar tarea, ocupación, presupuesto, calidad y variabilidad, conservar fallos y evaluar fixtures de validación diferentes a los de selección; la frontera de tareas distintas no es comparable directamente.

No se cambia silenciosamente KV, batch, hilos o Flash Attention explícitos ni se anuncia óptima la selección conjunta. El siguiente paso de Registry y Automatic Profile Selection depende de ampliar evidencia de carga/calidad; permanece abierto. Los prefijos conservan tokens de la plantilla efectiva, ámbito por credencial/modelo, fallback y límite de checkpoints de 256 MiB, sin persistencia privada. No se introduce una política adaptativa de checkpoints sin medición de restauración/equivalencia.

## Evaluación de las 18 fases

Estado anterior: `PARTIAL` en cada fase según el informe 1.0.11. Se conserva el alcance original y se evalúan los criterios concretos; no se sustituye por un porcentaje. El aplazamiento de 8/24 horas es un criterio independiente `DEFERRED_BY_USER`, sin bloquear los cierres convencionales restantes. MTP/DFlash2 permanecen `DEFERRED_BY_USER`.

| Fase | Evidencia/criterio convencional de esta intervención | Pendiente para cierre y dependencia | Estado |
|---|---|---|---|
| 1 Auditoría | Fuente final, binarios, runtime y restricciones de la referencia identificados | Inventario final en segundo host; no se reconstruyó la fuente de referencia | PARTIAL |
| 2 Model Manager/split | Identidad de candidatos incluye todas las partes GGUF hermanas; validación del registro conservada | Matriz original de importación/recuperación completa | PARTIAL |
| 3 Compatibilidad | Regresiones dirigidas de las familias existentes | Limitaciones Llama/Mistral/Gemma y tareas adicionales por familia | PARTIAL |
| 4 Ciclo de vida | Cargas reales con revalidación, descarga y estabilidad corta | Presión progresiva y alternancia de familias; 8/24 h aplazadas, no bloqueantes | PARTIAL |
| 5 Calibration Registry | Retención/frontier de 64 registros auditada; no se promocionan estimaciones | Tareas/ocupación, validación independiente y selección multidimensional | PARTIAL |
| 6 Automatic Profile Selection | Candidatos reutilizados respetando controles explícitos | Selección conjunta basada en calidad y carga; depende de 5 y 16 | PARTIAL |
| 7 Contexto/planificación | Puerta no_alloc actual antes de asignar; TTL y fallback acotados | Auto-contexto persistente y calidad ocupada 96/128K | PARTIAL |
| 8 Prefijos/checkpoints | Ámbitos y representación efectiva conservados | Política adaptativa y equivalencia tras edición/error; depende de medidas de restauración | PARTIAL |
| 9 Razonamiento | OpenCode Qwen4 xhigh real reportado con compactación y continuación | Otros esfuerzos/familias y presupuestos largos; no repetir la ruta ya acreditada | PARTIAL |
| 10 Memoria/rendimiento | Tensores de expertos/transferencias identificados sin valores privados | Lifetimes/pico exacto y política mejor equilibrada; no hay paridad con referencia | PARTIAL |
| 11 API diagnóstica | Métricas aditivas de hit, elegibilidad y revalidación de colocación | Cierre de matriz diagnóstica original y coste por entorno | PARTIAL |
| 12 Catálogo Desktop | Contrato aditivo compatible; Desktop permanece 1.0.9 | Validación visual/catálogo completo remotos | PARTIAL |
| 13 Diagnósticos Desktop | Sin duplicación de políticas ni controles experimentales nuevos | Representación de evidencia/limitaciones conforme al contrato | PARTIAL |
| 14 Seguridad | No se modifica autenticación, cuotas, ámbitos ni persistencia | Completar criterios originales por rol además de regresiones locales | PARTIAL |
| 15 Acceso privado | OpenCode macOS reportado con generación/herramientas/compactación | Generación/SSE real desde Studio; no se exige repetir TLS ya acreditado | PARTIAL |
| 16 Benchmarks | Replay causal y mediciones separadas de planificación/asignación | Ampliar repeticiones/tareas ocupadas y comparación reproducible de referencia | PARTIAL |
| 17 Estabilidad/interoperabilidad | Pruebas cortas y ruta OpenCode diferenciada del simulador | Alternancia/errores y clientes restantes; 8/24 h DEFERRED_BY_USER | PARTIAL |
| 18 Documentación/cierre | README, arquitectura, seguimiento, versión y entrega de prueba | Criterios abiertos arriba impiden cierre global; no depende de ejecutar ahora 8/24 h | PARTIAL |

## Reproducción y límites de esta entrega

Usar las salidas `out/resource112-final-{cpu,cuda}`; las salidas sin `final` son compilaciones intermedias. No instalar automáticamente. El binario final debe publicar `source_revision=f3dee7abd9310d2117b790e7c29dd264e212c5735fe2b3ba77174f1b0ddc1614`. Los commits posteriores de documentación/evidencia no cambian esa revisión compilada. Todas las pruebas reales usan estado temporal, puerto loopback y claves ficticias independientes del entorno habitual.

```powershell
$s = 'out/resource112-final-cuda/alfred-server.exe'
$m = 'C:/Users/adal_/AppData/Local/AlfredServer/models'
$i = Join-Path $m 'Inkling-2-Mini-UD-IQ1_S.gguf'
$l = (Get-ChildItem $m -Recurse -Filter 'Llama*.gguf').FullName
python tests/placement_cache_contract.py $s $i out/re-placement112.json --context 98304 --ubatch 32 --samples 5
$env:PATH = 'C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64;' + $env:PATH
out/resource112-final-cuda/test_resource_planner.exe $i cuda 0 -1 10498342912B 98304 f16 256 -1 1 trace
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 300 --interval 10 --output out/re-short112.json
# DEFERRED_BY_USER: ejecutar solo en consolidación final, no ahora:
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 28800 --interval 30 --output out/re-8h112.json
python tests/endurance.py --server $s --gguf $l --backend cuda --seconds 86400 --interval 30 --output out/re-24h112.json
```

Para comparar umbrales, ejecutar cada proceso con su entorno propio y restaurarlo al terminar. No mutar el entorno global de un servidor activo. Rollback: conservar el instalador/binarios 1.0.11 documentados; 1.0.12 no migra la base de datos ni crea una caché persistente que deba revertirse.

## Resultados 1.0.12

### Barrida dirigida, presupuesto fijo

Contexto 98304, batch 512, SWA compacto, reserva 1 GiB, snapshot independiente 10498342912 bytes; todos son **estimados no_alloc**, no presión física ni inferencia. Las cifras son MiB truncados. No se ejecutó el producto cartesiano ni batch 256 en esta intervención.

| Umbral | Microbatch | KV | Pesos GPU | Cómputo GPU |
|---|---:|---|---:|---:|
| 32, 48, 64, 96, 128, 256 | 256 | F16 | 2187 | 3480 |
| 512, 1024 | 256 | F16 | 5269 | 393 |
| 96 | 32 | F16 | 5527 | 49 |
| 96 | 64 | F16 | 5527 | 98 |
| 96 | 128 | F16 | 3640 | 1999 |
| 96 | 64 | Q8 | 6620 | 438 |
| 96 | 64 | Q4 | 7158 | 438 |

El umbral 96/microbatch 64 es candidato experimental, no un nuevo default. Q8/Q4 no se promocionan por liberar pesos: falta su calidad real en esta configuración. La no monotonía de cómputo frente a microbatch/KV queda conservada. Los cambios de residencia de pesos no equivalen a una reducción física total de VRAM.

### Inkling, inferencia real del candidato

F16, contexto 98304, batch 512, microbatch 64, umbral 96 estable durante el proceso, seed 1234/temperatura 0, fixture de 1528 tokens, reserva de salida 512. Un calentamiento y cinco mediciones: **6/6 PASS**, JSON exacto y `stop`, sin prefijo reutilizado. Cada ejecución generó 208 tokens. Medianas posteriores al calentamiento: prefill **225.83 tokens/s**, decode **60.22 tokens/s** (59.60–60.51), TTFT **6.768 s**, HTTP **10.227 s**. Asignación nativa observada: GPU pesos 5437 MiB, contexto 3275 MiB, cómputo 98 MiB; host pesos 1955 MiB y cómputo 37 MiB. No confundir estos buffers con un pico físico.

Frente a las series históricas 1.0.11, este candidato resulta prometedor respecto de 1024/256 en prefill y decode, pero conserva TTFT más lento que 32/256. Son diferentes microbatches, colocaciones y longitudes generadas (208 frente a 217/275); no atribuir toda la mejora a una sola variable ni comparar HTTP como trabajo idéntico. No se proclama superioridad universal ni paridad con el binario de referencia.

### Plan Cache en asignaciones reales

Inkling 98304/microbatch 32, política de offload nativa: estimación inicial 15.757 s; seis cargas reales, cinco después del calentamiento. Las dos primeras no reutilizaron candidato por invalidación de identidad de memoria; planificaron 16.047 y 15.378 s. Las cuatro siguientes fueron hits revalidados de 398/404/411/386 ms, con cero llamadas al fitter y una medida independiente por hit. Mediana de las cinco cargas posteriores al calentamiento **404 ms**, frente a 15.757 s de la estimación inicial (reducción orientativa del 97.4 %). Es evidencia de cargas reales, no de GET repetido; la referencia inicial es una muestra y la comparación no constituye cinco pares independientes de arranques fríos. Calidad exacta y protocolo pasaron en la primera y última carga. Los misses son parte del resultado, no se excluyen de la mediana de cinco cargas.

CPU/Llama 4096: seis cargas reales, seis hits; planificación inicial 376 ms frente a mediana posterior cercana a 190 ms. No se garantiza un 50 % en todos los modelos/entornos. La caché solo acelera casos compatibles: reiniciar el proceso, cambiar preferencias o buckets de memoria obliga a recomputar.

### Qwen4 ocupado

Contexto 98304 F16/microbatch 256: fixture **49136 tokens**, aproximadamente 50 %, sin tokens reutilizados; calentamiento y medición **2/2 PASS**, JSON exacto y `stop`, 36 tokens generados. Medición: prefill 789.96 tokens/s, decode 48.26 tokens/s, TTFT 62.203 s y HTTP 62.977 s. GPU nativa: pesos 6019 MiB, contexto 2463 MiB, cómputo 269 MiB; host pesos 15818 MiB y cómputo 23 MiB. No valida todavía 75/90/95 %, herramientas largas ni otras tareas.

### Regresiones y estabilidad corta

CTest final CPU **14/14**, CUDA **14/14**. Pasaron las cinco familias con historial/continuación SSE; seguridad CPU/CUDA, administración, uso/cuotas, streaming y rotación en ambos backends, calibración con persistencia/cancelación/invalidez, TLS nativo en ambos backends y descubrimiento/ciclo de los siete modelos. La prueba corta CUDA pasó **30/30** solicitudes durante **300.297 s**, alternando credenciales sin reutilizar tokens entre ellas. Esto no prueba ausencia de fugas a largo plazo ni sustituye 8/24 horas.

La sonda nativa inicial CUDA falló en una aserción que exigía hit en toda carga aun cuando la memoria externa había cambiado de bucket. El servidor había realizado correctamente un ajuste completo y una asignación verificada. La prueba se corrigió para permitir ese fallback seguro y verificar fit=0/measure=1 cuando sí hay hit; las sondas corregidas de carga CPU y CUDA pasaron. También pasó el contrato nativo de prefijos/errores/cancelación en CPU y CUDA. No fue necesario cambiar el ejecutable de producción por esa corrección de prueba.

### Entrega

Instalador generado y **no instalado**: `out/installers/20261214-142929-dc8d4b/Alfred-Server-v1.0.12-win-x64-cuda-sm120a-setup.exe`. SHA256 `4f4c2d535355464d640b3ae2043ebc4cc07a34ab9177d6431bd65e043de43698`. Los **43 archivos** del manifiesto coinciden en tamaño/hash; el ejecutable empaquetado coincide con el probado. CUDA: `c5759b8646466e326660d31e7014a1ddaf962f0e8bca837b791fc65c50be25f7`; CPU: `93145cc09efa3b7aab58e800ff6c839a1d228c84398af58e59eb1ed7140c8a36`. Licencias, runtime VC y tres DLL CUDA incluidos; sin pesos. Véase [manifiesto verificado](architecture/evidence/release112-delivery.json).

El límite temporal de revisión automática impidió dos recompilaciones auxiliares inicialmente; después de continuar la sesión la revisión volvió a permitir la compilación. No queda un bloqueo de aprobación pendiente ni se eludió la revisión. No hubo push ni despliegue.

### Liberación observada en ciclos cortos

En las seis cargas/descargas de Inkling, VRAM libre tras descargar fue **9864 MiB en las seis observaciones**, frente a 930–1030 MiB con el modelo cargado. Memoria privada descargada pasó de aproximadamente 1455 a 1464 MiB y working set de 989 a 997 MiB; se conserva esa variación de unos 9 MiB, sin declararla fuga ni demostrar ausencia de fugas con seis ciclos. CPU/Llama tras descargar: privados 10–13 MiB y working set 21–23 MiB. Las muestras completas y el contador OS de pico de vida del proceso quedan en la evidencia; no son picos físicos de VRAM por solicitud. No se hizo presión física destructiva ni alternancia prolongada de siete familias.

### Continuación prioritaria

Completar ocupación 50/75/90/95 % del candidato Inkling y 75/90/95 % de Qwen4, ampliando también tareas y muestras frías independientes al 50 %; después Qwen3.5 largo y GPT-OSS con distribución/presupuesto controlados. La nueva evidencia 25/50 % no cierra ventanas completas. Probar batch 256 y KV cuantizado real solo donde la barrida lo justifique. Estudiar lifetimes/copias exactos antes de proponer backport alguno. Continuar Registry multidimensional (retención 64, tareas/ocupación/calidad), selección conjunta y checkpoints adaptativos sin sustituir preferencias explícitas. Plan Cache persistente/Auto-contexto continúa pendiente. Mantener los bancos 8/24 h aplazados hasta consolidación final. Los casos Mistral/Gemma/Llama siguen secundarios y con sus límites históricos; no se investigaron nuevos comportamientos de esas familias en esta intervención.

### Inkling, ampliación de ocupación del candidato

Umbral 96/microbatch 64, contexto 98304 F16: **24573 tokens de entrada**, 234 generados, cero tokens reutilizados, un calentamiento y una medición, **2/2 PASS** con JSON exacto y `stop`. Medición: prefill 227.15 tokens/s, decode 55.99 tokens/s, TTFT 108.183 s. Esta es evidencia al 25 % para el candidato nuevo; no acredita 50/75/90/95 % ni estabilidad prolongada. Las dos muestras y su variación se conservan, sin mezclarlas con la serie corta de cinco repeticiones.

### Qwen4, ampliación 128K

Ventana **131072**, fixture **65511 tokens** (aproximadamente 50 %), F16/microbatch 256, 36 tokens generados y cero reutilizados. Calentamiento y medición: **2/2 PASS**, JSON exacto y `stop`; sin errores de descarga observados. Medición: prefill **694.22 tokens/s**, decode **44.01 tokens/s**, TTFT **94.369 s**. El calentamiento obtuvo 683.91/39.50 tokens/s y 95.792 s de TTFT. La colocación cambió respecto de 98K: GPU pesos 5331 MiB, contexto 3263 MiB, cómputo 274 MiB; host pesos 16506 MiB y cómputo 27 MiB. No combinar esas colocaciones como si fueran el mismo punto de rendimiento. Falta 75/90/95 %, tareas de código/herramientas/razonamiento largas y más repeticiones independientes. Qwen3.5 larga y GPT-OSS ocupado no se repitieron en esta intervención.

## Evidencias y revisiones

[Resultados curados de recursos](architecture/evidence/resource-optimization-1214.json) conserva parámetros, hashes, asignaciones, calidad, tiempos, muestras de recursos y fallos; excluye cuerpos de conversación y razonamiento. [Entrega](architecture/evidence/release112-delivery.json) separa fuente compilada de commits auxiliares. Los campos de HEAD recogidos por bancos identifican el repositorio al ejecutar la prueba, no sustituyen `system/status.source_revision` ni el hash binario. La sonda final registra además hashes de su ejecutable y fuentes. Las primeras trazas tuvieron nombres de fuente incompletos en el parser; se repiten con el parser corregido. No se suman probes como un pico simultáneo.

| Commit | Alcance |
|---|---|
| f07659b | Caché de colocación para cargas reales, límites e identidad efímera, versión 1.0.12. |
| f3dee7a | TTL desde almacenamiento del candidato, traza optativa y banco de cargas reales; fuente compilada final. |
| f8fb83e | Presupuesto descendente en sonda, nombres de fuentes y OpenAPI aditiva; no cambia producción. |
| b196831 | Aserciones de sonda compatibles con invalidación legítima por memoria externa; validada CPU/CUDA. |

No se conserva un porcentaje global nuevo ni se cierran fases por añadir una función. Los criterios convencionales pendientes están enumerados arriba; las 8/24 horas y MTP/DFlash2 permanecen aplazados por decisión del usuario y no bloquean estos avances ni el instalador de prueba.
