# Configuración híbrida e inferencia · 16 diciembre 2026

**Entrega de prueba con criterios pendientes explícitos.** No se instaló ni se
publicó. Las 18 fases conservan estado PARTIAL; la QA visual sigue BLOCKED.

## 1. Resumen ejecutivo

Server 1.0.16 y Desktop 1.0.11 añaden configuración granular con herencia real,
opciones automáticas soportadas y valores manuales independientes del perfil.
Se preserva el comportamiento de clientes anteriores. No cambia el runtime
fijado ni se aumenta el presupuesto de checkpoints. Las 18 fases siguen
**PARTIAL** y se conservan los criterios históricos del
[informe anterior](CONTINUATION_1215_LONG_CONTEXT_CONSOLIDATION.md).

La serie uniforme de Inkling 98304/95% pasó calentamiento, medición y held-out
en un proceso. Es exploratoria: no cumple cinco repeticiones para promoción.
La fixture nueva `tool_roundtrip` sí exige cinco muestras y held-out, argumentos
semánticos y una respuesta posterior basada en un resultado sintético nuevo,
sin ejecutar herramientas. Los controles experimentales no cambian defaults.

## 2. Repositorios y entorno

Server final: fuente nativa `ae546cec3daf19e70b0c4d1ea5f49f01e57310d96427ce2bd1a77825508402f4`,
salidas `out/interop116-final-{cpu,cuda}`. Las sondas largas principales pertenecen
a `228456e`, conservada aparte; Inkling95 usa `e8333d9`, identificado en9. Desktop: fuente compilada `410eb51`,
con contrato C# de producción. CLI y Unsloth permanecen sin cambios;
Unsloth se consultó exclusivamente en lectura, sin copiar código. El pin nativo
sigue en `1579b02545274244eb159d204218d8dfab37baf0`.

Host i5-14400F, 32 GiB nominales de RAM y RTX 5070 12 GiB, CUDA 13.5, sm120a.
Un solo agente; commits locales, sin push, despliegue ni instalación. Todos los
servidores, claves, puertos y perfiles de QA son temporales. No se modifican
GGUF, credenciales, certificados, red, firewall ni bases habituales.

## 3. Arquitectura híbrida

Ver [contrato completo](architecture/HYBRID_CONFIGURATION.md). API de
configuración 2 describe quince parámetros. Predeterminado elimina solo el
override; Automático es un opt-in real del planificador o Registry; Manual es
una restricción explícita. Contexto/capas usan sentinelas existentes, las seis
dimensiones medidas conservan fallback y los demás campos no reciben un modo
automático inventado. Manual admite herencia de otros campos, pero requiere
contexto positivo y capas no negativas resueltos.

La lectura de configuración no asigna pesos ni ejecuta planificación. Solo
publica efectivos para el modelo/revisión cargados y observables. Las escrituras
usan CAS y un flag transitorio de compatibilidad; nunca reintentan un conflicto
sobrescribiendo cambios ajenos. Los cambios se aplican en la próxima carga.

## 4. Desktop y evidencia visual

El editor utiliza rangos y modos publicados por Server, borradores vinculados a
modelo/conexión, restablecimiento individual/todos y envío de campos editados.
Muestra contexto declarado, administrativo, anunciado, histórico, estimado y
efectivo por revisión, con calidad desconocida cuando falta evidencia. La
estimación explícita corresponde a la configuración **guardada**. Previsualizar
el borrador sin guardar continúa pendiente, sin presentar un resultado obsoleto
como si correspondiera al borrador.

La QA visual está **BLOCKED**: Computer Use devuelve `window id … no longer
belongs to …; current owner is …` incluso tras recuperar el objeto de ventana
y reintentar una vez. No se obtuvo captura ni se hicieron acciones de UI. Los
procesos temporales propios se cerraron. No se certifican DPI, tamaños de
ventana, accesibilidad visual, persistencia visual ni estados visuales de error.
La compilación y los contratos HTTP no sustituyen esos criterios.
El último reintento con helper26.1212.42035 repite el mismo error de propietario
tras recuperar una ventana nueva. Se cerraron el perfil y servidor temporales;
no se capturaron imágenes ni se ejecutaron inputs.

## 5. Ejemplos individuales

```json
{"if_revision":7,"preserve_resource_overrides":true,"load_profile":"auto","n_ctx":98304,"n_batch":512,"n_ubatch":256}
```

```json
{"if_revision":8,"preserve_resource_overrides":true,"n_ctx":null}
```

El segundo ejemplo hereda contexto y conserva lote/microlote. Para seleccionar
evidencia en una dimensión medida se añade su nombre a `automatic_parameters`,
sin enviar simultáneamente un valor manual de ese mismo campo. FA Auto nativo
no equivale a FA activa observada ni a selección calibrada.

## 6. Compatibilidad, migración y rollback

No hay migración SQLite. Los flags de PATCH son transitorios y la API nueva es
aditiva. Sin el flag de conservación, un cambio de perfil mantiene el reset
histórico de contexto/capas para clientes anteriores. Desktop detecta la API y
conserva su editor anterior al conectarse a Server antiguo.

`op_offload` es una preferencia opcional de modelo; no añade una clave a
server.json. Server 1.0.15 la ignora y usa su default nativo. Restablecerla a null
antes del rollback si se requiere la misma política efectiva. Conservar el
estado y las credenciales; no restaurar bases antiguas de producción para
simular una reversión. Los artefactos 1.0.15/1.0.10 anteriores se preservan.

## 7. Contextos realmente asignados

La serie Inkling asignó exactamente 98304 tokens, con Q8 K/V y microlote64,
umbral96 exclusivo del proceso. Las pruebas híbridas cargan contextos explícitos
cortos y comprueban que una revisión pendiente no reutiliza efectivos obsoletos.
El techo administrativo sigue en 131072 por defecto, configurable hasta1048576;
no es una certificación de memoria, posicionamiento ni calidad. Los límites de
repeat_last_n y del tamaño del documento Plan Cache son límites distintos.

## 8. Ocupación realmente evaluada

Inkling: 93377 tokens nativos en calentamiento/medición y93381 en held-out,
aproximadamente94.988%. Se incluye overhead de plantilla y reserva de salida512.
Cada solicitud utiliza una credencial fría; el held-out cambia hechos,
posiciones y corrección. No hay truncado silencioso ni mezcla de procesos.

## 9. Rendimiento y comparación

Inkling uniforme95%: prefill310.83/304.58/302.73 tokens/s para
calentamiento/medición/held-out; decode51.72/53.51/52.32 tokens/s. Serie965.953s.
Fuente de esta sonda: `e8333d9`, binario experimental previo a la fixture nueva.
La colocación difiere de1.0.15; no se atribuye el cambio a una optimización causal
del motor ni se mezclan tiempos entre identidades.

## 10. RAM, VRAM y offload

En esa carga Inkling: pesos GPU6671703424bytes, pesos host1080654336,
contextoGPU1830453248 y cómputoGPU459776768; cómputohost39422752.
Son buffers del runtime, distintos de RSS y memoria global libre.

El umbral `GGML_OP_OFFLOAD_MIN_BATCH` es estático por proceso en el pin vigente;
no se cambia entre peticiones. Se añade `op_offload`, permiso nativo por contexto
para operaciones host, con defaulttrue y trazabilidad `runtime_input_only`.
No garantiza dónde se ejecuta cada kernel ni se selecciona automáticamente.
La procedencia del binario histórico Unsloth963971fd8 sigue sin identificarse;
no se afirma reproducción exacta. FA activa conserva unknown por falta de getter.

La pareja op_offload on/off pasa los tres estadios de calidad, pero asigna
6358506624/6671703424bytes de pesos GPU respectivamente, pese a49 capas en ambos.
No es colocación equivalente: la diferencia de tasas no demuestra causalidad.
Se conserva el defaulttrue y no se promociona una política. Ver [estudio y límites](architecture/OFFLOAD_POLICY_STUDY_116.md).

## 11. Automatic Profile Selection

Las seis dimensiones conservan precedencia manual, fallback, frente Pareto por
tarea/presupuesto/fixture e identidad. El contexto fijo no se reduce por cambiar
perfil. No se inventa Low Memory ni una política de colocación óptima universal.
Colocación adaptativa, objetivos adicionales y Low Memory medido siguen pendientes.

## 12. Calibration Registry

Se mantiene schema6/API3, aislamiento, cancelación, plazos, exclusión frente a
inferencia, cuotas y retención. `tool_roundtrip` divide el presupuesto entre dos
inferencias frías; verifica argumentos exactos y continuación a un resultado
nuevo, con cinco muestras y held-out. No ejecuta herramientas. Latencia/tasas
abarcan ambas vueltas; TTFT es el primer token de la primera y ocupación el mínimo
de ambas. La evidencia se limita a su fixture, sin certificar toda la ventana.

Desktop ofrece tareas publicadas, presupuestos96/192/256/512 y un candidato
opcional de seis recursos. No modifica preferencias ni activa opt-ins. Contexto,
ocupación arbitraria y objetivos no soportados por API3 no se simulan en la UI.

## 13. Bancos de pruebas

Se conservan los bancos de contexto largo, costes de checkpoint, estabilidad,
seguridad, TLS, modelos, clientes y calibración. El nuevo banco híbrido usa HTTP
real, revisión, reinicio, carga/descarga e identidad Plan Cache. El cliente de
contratos vincula los servicios reales de Desktop y utiliza un perfil temporal.
No se repite la sesión OpenCode Qwen4 xhigh ya acreditada sin cambios relevantes.

## 14. Validaciones aprobadas

CTest15/15 CPU y15/15 CUDA de la compilación nueva. Compilación WinUI y contrato
C# sin errores ni advertencias. Contrato local de cliente y aserciones del borrador
aprobados. Calibración semántica CPU/CUDA: cinco medidas y held-out, argumentos y
continuación correctos,33tokens de salida combinada por muestra medida, sin
ejecución de herramientas. Los 26 casos del contrato híbrido pasan en cada backend, y el cliente real pasa cuatro grupos de edición, conflictos, reapertura y permisos con un techo temporal de 131K. La medición privada de structured_output/256 pasa; code_analysis/256 termina normalmente, con formato válido pero sin coincidencia exacta (217 tokens), y se conserva rechazada sin modificar preferencias. La identidad final obtiene 13/13 grupos aprobados; los resultados externos opcionales se detallan abajo, sin presentarlos como requisitos del motor. Ver la [matriz de los 27 criterios](architecture/HYBRID_ACCEPTANCE_MATRIX.md), que conserva los límites de pruebas de servicios frente a UI y de rechazo NoAlloc frente a presión física.

## 15. Fallos conservados

La primera expectativa del test CAS esperaba400; el contrato devuelve409 y se
corrigió la expectativa. El sandbox rechazó la fixture junction de Windows; el
mismo banco completo pasó con permisos adecuados, sin retirar esa prueba.
El primer banco Desktop intentó 96K bajo un techo de 16K y fue rechazado correctamente; se corrigió el techo de la fixture. Seguridad buscó pesos bajo AppData del sandbox y levantó un catálogo vacío; con ruta explícita pasa18/18 por backend. OpenSSL falló al iniciar en sandbox; TLS temporal pasa36/36 con ejecución adecuada. El banco de modelos recibió erróneamente un binario CPU aunque exige CUDA; se conserva el rechazo y se repite con el backend correcto. El primer build Desktop falló por usar `FrameworkElement.IsEnabled`; el editor
se tipó como `Control` y los builds siguientes pasaron. Fallo visual descrito en4.

## 16. Limitaciones y clasificación

Implementado no equivale a validado. Las sondas largas y la comparación
`op_offload` son exploratorias, no cinco réplicas ni una política óptima universal. Previsualización de borradores y QA
visual permanecen pendientes/bloqueadas. Checkpoints adaptativos tienen un
[diseño](architecture/CHECKPOINT_ADAPTIVE_DESIGN.md), sin activación automática;
default0/cap256MiB se conservan. Presión física y equivalencia bit a bit general
no se acreditan mediante estimaciones de memoria.

## 17. Estado individual de las 18 fases

Todas parten de **PARTIAL** y conservan ese estado. Las columnas de pendientes
se añaden a los criterios acumulados en MASTER_PROGRESS y los informes previos.

| Fase | Cambio y criterio acotado | Evidencia nueva | Limitación y próxima acción |
|---|---|---|---|
|1 Auditoría|Contratos, pin y límites revisados|Código/documentación de configuración|Referencia Unsloth histórica sin procedencia; identificar fuente y flags|
|2 Model Manager|Null individual, CAS y compatibilidad|CTest y banco híbrido|Mantener matriz de shards/fallos/publicación y ampliar recuperación|
|3 Familias|Fixture genérica de herramientas|Calibración CPU Llama|No certifica siete familias; ampliar cobertura dirigida|
|4 Ciclo de vida|Revisión pendiente no fabrica efectivos|Recarga y restart híbridos|Presión física y escenarios extendidos siguen pendientes|
|5 Registry|Argumentos semánticos y continuación|Cinco medidas+held-out CPU/CUDA|Otras familias y ocupación alta por tarea pendientes|
|6 Selección automática|Restricciones manuales independientes|Borrador y HTTP|Low Memory/colocación/FA medidos pendientes|
|7 Contexto|Serie uniforme Inkling95%|Tres respuestas correctas|Exploratoria; faltan réplicas/tareas y ventanas de otras familias|
|8 Prefix/checkpoints|Diseño de activación por beneficio medido|Documento de diseño y bancos preservados|Sin política adaptativa activada ni equivalencia general|
|9 Razonamiento|Contratos nativos preservados|CTest y antecedentes|Más tareas/budgets y familias pendientes|
|10 Memoria/rendimiento|Control op_offload por contexto|Aplicación nativa e identidad|Comparativa y profiling antes de recomendar|
|11 Diagnósticos Server|Snapshot sin asignación y por revisión|API2 y banco híbrido|Memoria instantánea no es pico por solicitud|
|12 Catálogo Desktop|Editor con quince parámetros|Build y contratos C#|QA visual bloqueada; probar tamaños/DPI/roles|
|13 Diagnósticos Desktop|Tarea, presupuesto, candidato, procedencia|Servicios de producción|Preview del borrador pendiente; resolver helper visual|
|14 Seguridad|Scopes/ACL/CAS en operaciones nuevas|Contratos administrativos|Completar matriz final de cuotas/concurrencia/roles|
|15 Acceso privado|Contrato TLS conservado|Seguridad18 y TLS36 por backend|Segundo host/certificados reales pendientes; no tocar existentes|
|16 Benchmarks|Ocupación nativa, frío y held-out|Serie Inkling completa|No promoción exploratoria; ampliar comparaciones controladas|
|17 Estabilidad/interoperabilidad|Bancos cortos preservados|Regresión final y estabilidad corta|8/24h aplazados; segundo host pendiente|
|18 Documentación/cierre|Contrato híbrido, OpenAPI y diseño|Commits locales|Instaladores/manifiestos verificados; QA visual pendiente|

## 18. Pendientes conservados y aplazamientos

MTP, DFlash2, especulación y estabilidad8/24h: **DEFERRED_BY_USER**. Sus bancos,
implementaciones, instrucciones y criterios se conservan. No bloquean instaladores
de prueba ni certifican estabilidad prolongada. Los demás pendientes siguen
activos: QA visual, preview de borradores, presión física, perfiles medidos,
amortización de checkpoints, familias/tareas/ocupaciones, clientes y segundo host.

## 19. Commits

Server: e8333d9, cccb147,228456e,321d55f,9642ac3,759013e,a9d113a,ae546ce,18a121f.
Desktop:09cf0d9,1ee5c30,9583860,723574c,410eb51.
El HEAD documental final puede diferir de la fuente embebida; los manifiestos
deben conservar ambos valores. No hay push ni despliegue.

## 20. Instaladores

Se generaron instaladores de prueba, sin instalación ni push. El manifiesto de
cada payload se verificó completo; el binario Server coincide con el probado.
Desktop es self-contained y excluye los hosts de QA. Inferencia y reinicio reales
del payload Server pasan con PATH limitado al payload y Windows, sin toolkit.

- server: `H:\Projects\Alfreds\alfred-server\out\installers\20261216-205446-05805f\Alfred-Server-v1.0.16-win-x64-cuda-sm120a-setup.exe`; SHA256 `cfd883ba666eb05a1dc0e6b1aaf5483dcd58d14e1d10498e1b03ec9af23797ae`; 43 archivos verificados.
- desktop: `H:\Projects\Alfreds\alfred-desktop\out\installers\20261216-205556-d60029\Alfred-Desktop-v1.0.11-win-x64-setup.exe`; SHA256 `cfbc1480c9ecce897c764f244975cc868eade373f687079d0d65cae106e7db6c`; 595 archivos verificados.

[Identidades y entrega](architecture/evidence/release116-delivery.json).

## 21. Próximas acciones fundamentadas

Conseguir cinco réplicas antes de promover las sondas largas, ampliar tareas y
familias, medir Low Memory/FA/colocación, presión física y amortización adaptativa
de checkpoints. Completar preview del borrador, UI/DPI y persistencia visual,
cliente Hermes completo, compaction/cancelación/herramientas de clientes y segundo
host. Mantener los resultados negativos y los bancos 8/24h aplazados.

## Complemento de interoperabilidad recibido el 16 de diciembre

La ampliación complementa el prompt principal. La auditoría read-only identificó
OpenCode1.19.6/V1 frente al pluginV2>=2.0.21; V1 omite xhigh en la petición.
La configuración generada envía low/medium/high/on/off en transporte sintético.
Hermes1.0.4 duplica el carrier de historial; el adaptador explícito normaliza una
sola vez, rechaza conflictos y conserva reasoning_content canónico. Se verifican
parser y HTTP/SSE. El componente instalado de Hermes reenvía dos turnos de
inferencia real con ambos carriers iguales y recibe HTTP200; su criterio de
salida visible figura en la matriz de interoperabilidad. OpenCode CLI instalado completa su control nativo low
contra un Server temporal. Esto no acredita herramientas, compaction/cancelación,
todos los modelos ni la CLI/gateway completa de Hermes. Ningún perfil habitual,
clave o instalación se modificó. Ver [matriz y límites](architecture/CLIENT_INTEROPERABILITY.md).

### Sondas largas acotadas

Una medida por punto más warmup/held-out; no promoción Registry. Se preserva
la identidad exacta de cada serie y los buffers reales en la evidencia.

| Modelo / contexto | Ocupación | Prefill medida tokens/s | Decode medida tokens/s | Calidad de los tres estadios |
|---|---|---|---|---|
|Inkling-2-Mini-UD-IQ1_S.gguf / 98304|95%|304.58|53.51|PASS/PASS/PASS|
|Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf / 98304|90%|848.29|40.75|PASS/PASS/PASS|
|Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf / 98304|95%|849.35|40.84|PASS/PASS/PASS|
|Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf / 131072|90%|746.47|35.55|PASS/PASS/PASS|
|Qwen4-35B-A3B-UD-IQ2_XXS-00001-of-00002.gguf / 131072|95%|752.84|34.48|PASS/PASS/PASS|
|Qwen3.5-9B-Q5_K_M.gguf / 65536|90%|3341.78|63.09|PASS/PASS/PASS|
|Qwen3.5-9B-Q5_K_M.gguf / 98304|95%|2874.69|53.31|PASS/PASS/PASS|
|Qwen3.5-9B-Q5_K_M.gguf / 131072|95%|2592.81|50.01|PASS/PASS/PASS|
|gpt-oss-20b-Q4_K_M.gguf / 65536 libre|90%|664.58|32.20|PASS/PASS/PASS|
|gpt-oss-20b-Q4_K_M.gguf / 65536 schema|90%|722.57|32.44|PASS/PASS/PASS|
|gpt-oss-20b-Q4_K_M.gguf / 98304 schema|95%|656.13|22.36|PASS/PASS/PASS|
|Inkling-2-Mini-UD-IQ1_S.gguf / 98304 op=on|25%|319.00|57.40|PASS/PASS/PASS|
|Inkling-2-Mini-UD-IQ1_S.gguf / 98304 op=off|25%|326.06|58.59|PASS/PASS/PASS|
