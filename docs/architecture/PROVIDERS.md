# Proveedores internos

`InferenceRouter` valida una vez el DTO público y resuelve el prefijo exacto del modelo. `InferenceProvider` expone catálogo, consulta de modelo y preparación de una ejecución tipada. `ProviderExecution` posee la solicitud y genera un `ChatResult`, con callback de texto y señal de conexión/cancelación; incluye usage real del motor. No tiene operaciones de almacenamiento ni ejecuta herramientas. LocalProvider delega al motor existente; ModelManager conserva la administración física.

Solo LocalProvider se registra en producción. MockProvider vive en tests, usa conteos de fixture declarados y cero red. Añadir un proveedor requiere namespace único, catálogo consistente, capacidades verificadas y traducción explícita de errores; no modifica clientes. OpenRouter completo queda aplazado por instrucción del usuario.

Los parámetros presentes se validan antes de encolar; los omitidos se resuelven con defaults del modelo sin volver a interpretar mensajes/herramientas. Capacidad GGUF desconocida se verifica al cargar, antes de generar. Una solicitud incompatible no llega a inferencia. IDs desconocidos, OOM, errores y timeout nunca seleccionan otro proveedor. Autorización/modelos permitidos se verifican en HTTP antes de preparar.

Una única ejecución local ocupa GPU. Cola FIFO acotada, sin reintentos; lease RAII libera el turno también con excepciones y desconexión. Espera, carga y generación comparten el deadline. La carga recibe cancelación observada por watchdog; la generación comprueba conexión y cierre global. La cancelación es cooperativa: una llamada nativa CUDA en curso puede retrasar su observación. Administración de carga/descarga usa el mismo mutex del motor y no interrumpe inferencias activas. Los proveedores futuros deben tener límites independientes; no deben ocupar slots locales.

El servidor asigna IDs únicos de llamadas a herramientas. Rechaza resultados que incumplen `required`, herramienta nombrada o `parallel_tool_calls=false`; truncamiento se conserva como `length` sin inventar llamadas. No ejecuta efectos del cliente.
