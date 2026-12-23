# Continuación22dic · selección conjunta y objetivos · PARTIAL

Continúa el plan original de18 fases. La evidencia18/13 y el control causal
OpenMP permanecen en [la continuación anterior](CONTINUATION_1221_OPENMP_PHASES_AND_MUSE.md).
No se importan sus experimentos al Registry de otro ejecutable.

## Fuente y alcance implementado

Server1.0.19, fuente funcional1879fc2b826ee94b1899a6cc99ad92684dfca9f5f4c61aced1328c377b29175e.
Pin llama.cpp7b923e60af99239b876f33c192b736623ab573cf. Desktop1.0.14,
fuente aba78235ba25ed07c4b3e6aacb9e19408e690ed802b0b2d2620c3f330d6d4925.

IMPLEMENTED: siete objetivos opt-in entre calibraciones compatibles: equilibrado,
máximo contexto, latencia, decode, prefill, menor memoria GPU/RAM como desempate
y calidad conservadora. Conservadora exige F16 solo en los campos KV automáticos;
KV explícita sigue siendo una restricción. Elegir objetivo no dispara calibración.
Se conservan las seis dimensiones medidas y el fitter nativo para contexto/GPU;
esto no cierra selección de todas las dimensiones, FA efectiva ni Low Memory.

El desempate equilibrado fija el intervalo5% respecto del candidato más rápido
compatible. El algoritmo anterior comparaba pares sucesivos y podía encadenar
latencias cada vez mayores. Se comprueban todas las permutaciones del contraejemplo.
Cambiar objetivo reutiliza mediciones compatibles, sin invalidarlas por una
preferencia que no cambia la inferencia. Contexto positivo y recursos Manual
siguen siendo restricciones. Registros sin held-out o fixture actual no se usan.

La búsqueda administrativa propone como máximo ocho combinaciones acopladas,
usa arquitectura GGUF y nunca nombre de archivo, mantiene campos fijos y prueba
preview privado/no_alloc antes de calibrar. Descarta inviables y equivalentes.
Cada registro requiere warmup, cinco muestras frías y held-out. El cliente rechaza
evidencia incompleta antes de activar; un fallo de calidad de referencia detiene
la búsqueda. Solo una activación explícita/CAS modifica opt-ins y objetivo.

Desktop negocia Selection API1, edita el objetivo en el borrador ligado a modelo/
conexión y permite Auto en campos heredados, manteniendo todos los campos Manual.
El control se oculta en servidores que no lo anuncian. Reset de objetivo hereda
equilibrado; preview y edición no guardan preferencias por sí solos.

## Validación nueva

CPU/CUDA CTest17/17; Desktop nueve contratos C# contra CPU19 PASS.
Payload CPU y CUDA/Muse, inferencia y reinicio, VCOMP app-local PASS.
Rollback CPU18→19→18 con misma base/clave temporales PASS; no incluyó persistir
primero la preferencia nueva de objetivo. Tres instaladores verificados, sin instalar.
[Identidades y alcance de entrega](architecture/evidence/release119-delivery.json).

La configuración CUDA fallida quedó aislada: helper anterior inicializa dos veces
el entorno VS en el mismo proceso; primer configure PASS y segundo FAILED.
El helper corregido reutiliza únicamente el entorno de la misma instalación VS,
anfitrión/objetivo x64. Dos configure consecutivos CPU y CUDA PASS, recuperando
OpenMP ON, trace OFF y tests ON desde caché obsoleta. Son pruebas configure-only;
los binarios entregados siguen siendo fuente1879fc2, no este HEAD documental.
[Evidencia del control VS](architecture/evidence/build-vs-reentry-1222.json).
Correcciones y banco real registrados en ba8bcfd. El cliente también hereda
el objetivo guardado cuando se omite --objective (0832f28, nueve unitarias PASS);
los bancos GPU previos conservan el hash de su cliente original.

Selección conjunta real: Inkling cinco candidatos y Muse cuatro, cada uno warmup,
cinco muestras frías y un held-out independiente, calidad exacta. Quince contratos
por modelo PASS: preview privado, CAS, objetivos, aplicación, Manual, conversación
sin calibración, persistencia y aplicación tras reinicio. No se importó Registry18.
[Resultados y recursos efectivos](architecture/evidence/joint-optimization-1222.json).

![Prefill y decode por candidato medido](architecture/evidence/joint-optimization-1222.png)

u=microbatch; h=hilos/hilos de batch. Barras verticales min–max de cinco
repeticiones, no intervalos de confianza. Paneles con escalas y tareas propias;
no comparar entre modelos como una clasificación de rendimiento universal.

Inkling: prefill855,87→1491,57t/s, +74,27% dentro de esta cohorte; objetivo prefill
elige u256/12/8 y menor memoria u64/12/8. Entrada2243 tokens; las longitudes de
salida difieren, por lo que HTTP no aísla velocidad de recursos. No comparar ese
porcentaje con la cohorte18 de entrada4096.

Muse: prefill246,64→727,28t/s con u256/8/8; decode10,35→8,71t/s y HTTP7777→8059ms.
Auto también mueve aproximadamente143MiB adicionales de pesos a RAM al crecer
el buffer de cómputo. Objetivo prefill selecciona ese intercambio; menor memoria
elige u64/8/8. No se anuncia u256 como mejora universal ni como cambio causal
exclusivo de microbatch. Contexto8192, F16, batch512, presupuesto512 constantes.

Plan Cache persistente revalidado después de reiniciar: Inkling481,36ms y Muse
424,56ms de planificación; observaciones individuales, no comparación causal
ni una optimización nueva del algoritmo de caché.

## Contextos y trabajo en curso

Wrapper out/run_auto119_contexts.ps1 continúa Muse98304/131072 con ocupaciones
50/75/90/95, una sonda held-out por ocupación. No promueve Registry ni clasifica
rendimiento. Qwen32768 no llegó a inferir por expansión PowerShell de un array
unitario de --fill; conservar log negativo. Reintento preparado en
out/run_auto119_contexts_qwen_retry.ps1 con string[] explícito, ejecutar después
de Muse, nunca en paralelo. Encadenado por out/run_auto119_followup.ps1;
primero espera estado terminal y restaurado. Después ejecuta rollback CPU con
objetivo persistido y re-upgrade, y manifiesto Desktop tras la sesión visual.
Ambos wrappers restauran SU pausa de Wallpaper Engine
solo al mismo PID/fecha; verificar restore_required=false antes de terminar.

## Instrumentación CPU en preparación

Contadores Windows por fase en checkout diagnóstico767df72, no paquetes19.
Analizador schema3 y14 unitarias PASS; compilación/captura real PENDING en
sesión43922, tras finalizar followup6620. No confundir tiempo de CPU acumulado
con tiempo fuera de CUDA o GPU; [contrato y límites](architecture/INFERENCE_PHASE_TRACING.md).

## Bloqueos y pendientes verificables

QA visual Desktop14 BLOCKED: selección de ventana Sky, inventario nuevo y un
reintento; alternativa documentada CUA devuelve el mismo error de propietario,
aunque ambas rutas informadas coinciden. Cero capturas e inputs, sesión temporal
cerrada. [Evidencia](architecture/evidence/visual-desktop114-1222.json).
Se aplicó la recuperación de [computer-use SKILL.md](C:/Users/adal_/.codex/plugins/cache/openai-bundled/computer-use/26.1218.42203/skills/computer-use/SKILL.md)
y su guía de recuperación: “Refresh the app/window selection and retry once;
report the exact error if recovery fails.” No se eludió la comprobación de propietario.
Los contratos C# no sustituyen interacción visual.

Hermes: diagnóstico acotado de su log cuenta niveles y códigos permitidos sin
copiar contenido privado; invalid_request_error26 no establece causa ni valida
CLI/gateway. Interoperabilidad completa, Unsloth como cliente, Low Memory físico,
prefix/checkpoints adaptativos y selección de todas las dimensiones siguen PARTIAL.
LiteRT real BLOCKED por ausencia de modelo compatible local; no nuevo backend.
Las18 fases conservan los criterios del histórico. MTP/DFlash2/especulación y8/24h
siguen DEFERRED_BY_USER. Sin descargas de modelos ni instalación automática.

## Recuperación22:13 tras interrupción

Las tres sesiones anteriores terminaron sin cerrar su secuencia; se marcan
INTERRUPTED en out. No hay procesos propios vivos. Wallpaper original26744 ya
terminó; la nueva instancia9244 no se toca. Las referencias a sesiones activas
más arriba describen el estado anterior, no trabajo actualmente vivo.

Muse98304: held-out frío con49152,73728 y88473 tokens PASS, JSON exacto y stop.
95% sin resultado queda INTERRUPTED_NOT_EVALUATED. No se promovió Registry.
[Evidencia conservada](architecture/evidence/muse-context119-1222.json).
Reanudar solo95% con salida nueva y configuración registrada; un ajuste Auto
nuevo puede cambiar colocación, por lo que no fusionar tiempos automáticamente.

Rollback adicional18→19→18→19 con low_memory guardado PASS:18 no promueve los
registros stale y genera JSON exacto;19 vuelve a seleccionar el registro
compatible y conserva el objetivo. Recuperación del job interrumpido PASS.
Manifiesto Desktop post-UI PASS,595 archivos. Evidencia añadida a entrega119.

Compilación diagnóstica reiniciada en checkout767df72 y directorio nuevo
cmake-build-cpuaccount-cuda-r2, sesión35341. Luego CTest y captura real obligatoria
de cuatro contadores CPU por fase. Sigue pendiente hasta comprobar el resultado.
No se solapa con ninguna inferencia. Los binarios de entrega siguen1879fc2.
