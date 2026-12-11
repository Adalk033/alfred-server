# Interoperabilidad con proveedores OpenAI Chat Completions

El punto de partida de Alfred Server fue `a278f9021d49` en `main`. Se consultó Unsloth `8834b2273e44da47ceecf70f6517fd62e99cea2d` en solo lectura. La raíz emplea Apache-2.0 y los módulos Studio relevantes declaran AGPL-3.0-only. La investigación se aplicó al contrato HTTP sin incorporar código de Studio.

| Campo o comportamiento | Flujo de Studio | Contrato de Alfred | Responsable |
|---|---|---|---|
| `id`, `display_name` | Descubre modelos con `GET /v1/models` y usa el nombre visible si está presente | El catálogo ofrece un ID público por modelo y resuelve los IDs anteriores hacia la misma identidad | Alfred |
| `meta.n_ctx`, `context_length` | Usa indicadores de ventana reportada o listada y conserva configuración manual | Extensiones con contexto efectivo verificado. El contexto nativo se informa en `alfred.metadata` | Contrato compartido |
| `max_tokens` | La ruta externa serializa un entero aun cuando el campo de la interfaz queda vacío. Sin ventana conocida usa 32768. Con ventana estima el espacio restante y resta un margen. El límite manual tiene precedencia | Alias de `max_completion_tokens`. Un valor explícito que excede el techo administrativo recibe 400. Omitir el campo permite reserva automática | Studio genera el valor y Alfred aplica su techo |
| `max_output_tokens` | Puede existir como concepto en otros contratos | No es alias de Chat Completions | Contrato compartido |
| `reasoning_effort`, `chat_template_kwargs.enable_thinking` | Selección manual por conexión en Custom. Effort muestra none, low, medium y high | Inkling y Qwen validan sus respectivos controles nativos. El catálogo describe capacidades y overrides | Cada cliente decide cómo presentar los controles |
| `reasoning_content`, `content` | Lee extensiones de razonamiento y el contenido de `delta` | Entrega contenido separado. El campo de razonamiento en SSE se emite al finalizar el análisis de la salida | Contrato compartido |
| `stream_options.include_usage`, `usage`, `timings` | Custom omite la solicitud de uso por defecto. El transporte admite habilitarla y ajusta métricas disponibles durante el stream | Uso estándar y tiempos de motor como extensión. Puede faltar un desglose exacto de razonamiento | Contrato compartido |
| `tools`, `tool_choice`, `tool_calls`, `tool_call_id` | Studio acumula deltas e incorpora resultados ejecutados por el cliente | Alfred valida el soporte de plantilla, devuelve llamadas indexadas y consume mensajes de resultado. Los argumentos llegan completos en deltas finales | Cada extremo valida su parte |
| `error.message`, `error.param` | El transporte de Studio usa mensaje y estado HTTP para presentar el fallo | Se conserva la estructura OpenAI y se explicita el techo. `X-Request-ID` vincula chat y contabilidad | Alfred |

Los puntos de entrada de Studio se encuentran en `studio/backend/routes/providers.py`, `studio/backend/routes/inference.py` y `studio/backend/core/inference/external_provider.py`. La función `_window_room_max_tokens` aplica al espacio estimado un margen de la ventana dividida entre 32, sujeto a los límites de la propia función. Para la compatibilidad de los nombres estándar se consultó la [referencia de Chat Completions](https://developers.openai.com/api/reference/resources/chat/subresources/completions/methods/create). Los campos de uso forman parte de esa API. Los tiempos `prompt_per_second` y `predicted_per_second` siguen la [convención de llama.cpp](https://github.com/ggml-org/llama.cpp/blob/master/tools/server/README.md).

## Incidente y reproducciones

Los registros históricos de Studio identifican seis HTTP 400 con `error.param=max_tokens`. Los metadatos locales de esas solicitudes carecen de ventana o presupuesto manual. El siguiente caso completado tiene `max_tokens=2048`. El código instalado de Studio 2026.12.3 contiene el mismo fallback de 32768 que la revisión consultada. El cuerpo upstream histórico no se conservó en esta evidencia. El valor se reconstruyó del código y fue confirmado en una reproducción HTTP contra el binario anterior con los dos GGUF reales.

```json
{"model":"local/desktop-111111111111111111111111","messages":[{"role":"user","content":"Hola"}],"stream":true,"max_tokens":32768}
```

El parser anterior rechazaba 32768 por rango contra el límite de 8192, configurado también en la instalación local, antes de preparar la generación. El rechazo se reprodujo como `invalid_request` con el mensaje `Invalid or unsupported value`. La corrección devuelve `output_limit_exceeded` y el techo aplicado. La prueba anterior también generó con 2048 y con el presupuesto omitido para ambos modelos.

```json
{"error":{"type":"invalid_request_error","code":"output_limit_exceeded","param":"max_tokens","message":"max_tokens exceeds the configured output limit of 8192 tokens"}}
```

```json
{"model":"local/inkling-2-mini-ud-iq1-s","messages":[{"role":"user","content":"Hola"}],"stream":true}
```

| Variante de reproducción | Presupuesto transmitido |
|---|---|
| Custom sin ventana ni límite | 32768 |
| Custom con límite configurado | 2048 |
| Ventana efectiva 4096 y estimación de 64 tokens | 3904 |
| Ventana efectiva 16384 y estimación de 64 tokens | 15808, superior al techo de 8192 |
| Más historial | Cambia la estimación del prompt y puede activar compactación |
| Control de razonamiento configurado | Añade `reasoning_effort` o `chat_template_kwargs.enable_thinking`. La plantilla puede cambiar el prompt contado por Alfred |
| Cliente que omite el campo en la solicitud HTTP | Reserva automática de Alfred |

En Studio, configurar un límite que quepa tanto en el contexto útil como bajo el techo del servidor evita el rechazo explícito cuando la ventana es desconocida o cuando la heurística supera el techo. El límite adecuado depende de la conversación y es independiente de un valor fijo como 2048.

La estrategia de identidad depende del registro y de la variante distribuida. Los controles dependen de las capacidades de la plantilla y del perfil que reconoce sus metadatos. Una familia nueva conserva el contrato común de autorización, presupuesto y streaming. Las capacidades específicas quedan sujetas a detección y validación con su GGUF.

El servidor de llama.cpp de la revisión fijada por Alfred (`171527522610`) admite el sentinel `n_predict: -1` para utilizar la política configurada del servidor. En `server-context.cpp`, el contexto puede detener la generación cuando se desactiva el desplazamiento. Alfred conserva el contrato de enteros positivos en su API Chat Completions y verifica el presupuesto explícito antes de empezar a generar. El comportamiento documentado de llama.cpp pertenece a su servidor HTTP, no a los campos estándar de Chat Completions. [Referencia de llama.cpp para la revisión utilizada](https://github.com/ggml-org/llama.cpp/blob/171527522610996f5f0acf12334e185156ca8f44/tools/server/README.md)
