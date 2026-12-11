"""Optional loopback integration check using an installed Unsloth Studio transport."""

import argparse
import asyncio
import json
import os
from pathlib import Path
import sys
from urllib.parse import urlsplit


async def validate(url, key, backend, model, style):
    """Exercise the real client against an isolated Alfred with a 2048..32767 output cap."""
    if urlsplit(url).hostname not in {"127.0.0.1", "::1", "localhost"}:
        raise ValueError("Expected a loopback QA server")
    sys.dont_write_bytecode = True
    sys.path.insert(0, str(Path(backend).resolve()))
    from core.inference.external_provider import ExternalProviderClient

    client = ExternalProviderClient(
        "custom", url, key, request_usage=True,
        reasoning_config={"enabled": True, "style": style},
    )
    listed = await client.list_models()
    if model not in {row.get("id") for row in listed}:
        raise AssertionError("Model missing from the authorized catalog")
    messages = [{"role": "user", "content": "Responde con una sola palabra: Hola."}]
    effort = style == "reasoning_effort"
    controls = {"reasoning_effort": "low"} if effort else {"enable_thinking": False}
    report = {}
    cases = [("studio_unknown_window", 32768, controls), ("studio_connection_limit", 2048, controls),
             ("transport_omitted", None, controls)]
    if not effort:
        cases.append(("native_thinking_enabled", 512, {"enable_thinking": True}))
    for label, limit, overrides in cases:
        sent = {}
        result = {"done": False, "finish": None, "visible": False, "reasoning": False}
        async for line in client.stream_chat_completion(
            messages, model, temperature=0.7, top_p=None, max_tokens=limit,
            on_prompt=sent.update, **overrides,
        ):
            if not line.startswith("data:"):
                continue
            data = line[5:].strip()
            if data == "[DONE]":
                result["done"] = True
                continue
            event = json.loads(data)
            if event.get("error"):
                result["error"] = event["error"]
            if event.get("usage") is not None:
                result["usage"] = event["usage"]
            if event.get("timings"):
                result["timings"] = {k: event["timings"].get(k) for k in
                                     ("prompt_n", "predicted_n", "predicted_per_second")}
            for choice in event.get("choices", []):
                delta = choice.get("delta", {})
                result["visible"] |= bool(delta.get("content"))
                result["reasoning"] |= bool(delta.get("reasoning_content"))
                if choice.get("finish_reason"):
                    result["finish"] = choice["finish_reason"]
        if limit is None and "max_tokens" in sent or sent.get("max_tokens") != limit:
            raise AssertionError(f"Unexpected transport budget in {label}")
        if effort and sent.get("reasoning_effort") != overrides["reasoning_effort"]:
            raise AssertionError("Missing effort override")
        if not effort and sent.get("chat_template_kwargs") != overrides:
            raise AssertionError("Missing native thinking override")
        if limit == 32768:
            error = result.get("error", {})
            if str(error.get("code")) != "400" or "max_tokens" not in error.get("message", ""):
                raise AssertionError(f"Expected descriptive budget rejection from Studio: {error}")
        else:
            usage = result.get("usage", {})
            if ("error" in result or not result["done"] or not result["finish"]
                    or not usage.get("completion_tokens")
                    or result.get("timings", {}).get("predicted_n") != usage["completion_tokens"]):
                raise AssertionError(f"Incomplete stream in {label}: {result}")
            if not effort and result["reasoning"] != overrides["enable_thinking"]:
                raise AssertionError(f"Native thinking override disagreed with response in {label}: {result}")
        report[label] = {"sent": {k: v for k, v in sent.items() if k != "messages"}, **result}
    await client.close()
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--url", required=True)
    parser.add_argument("--backend", type=Path, required=True)
    parser.add_argument("--model", required=True)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--style", choices=["reasoning_effort", "chat_template_kwargs.enable_thinking"],
                        required=True)
    args = parser.parse_args()
    result = asyncio.run(validate(args.url, os.environ["ALFRED_API_KEY"], args.backend, args.model, args.style))
    payload = json.dumps(result, ensure_ascii=False, indent=2)
    if args.output:
        args.output.write_text(payload + "\n", encoding="utf8")
    else:
        print(payload)
