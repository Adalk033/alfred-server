"""Opt-in, offline inference experiments with native chat-token counts.

Only synthetic public fixtures are sent. Each context gets an isolated loopback
server and database; existing weights are read in place. Output contains measured
errors and quality failures as well as successes. No downloads or user settings.
Run after stopping other GPU experiments. This is not a general quality benchmark.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import http.client
import json
import math
import os
from pathlib import Path
import socket
import statistics
import subprocess
import threading
import time
import urllib.error
import urllib.request


MODELS = {"inkling": "Inkling-2-Mini-UD-IQ1_S.gguf", "qwen": "Qwen3.5-9B-Q5_K_M.gguf"}
FIXTURE_VERSION = 1
EXPECTED = {"begin": "ORION-7146", "middle": "VEGA-2083", "end": "LYRA-9651"}
CRITERIA = {
    "protocol": "HTTP 200; native preflight count equals usage; engine timings/counters coherent",
    "quality": "Visible output is a JSON object exactly equal to expected fixture values; finish_reason=stop",
    "progression": "Do not increase context after any quality/protocol failure. Occupancy within that window may continue only when explicitly requested",
    "repetitions": "One unmeasured warmup, then at least three measured repetitions only for viable candidates; stop after a protocol/transport failure, retaining that row. HTTP 200 quality failures retain all repetitions; no outliers removed",
    "cancellation": "Client disconnect followed by settled usage and successful independent recovery; cancellation stage separately reported",
    "context_validation": "A successful allocation is not quality validation. Record actual prompt and generated tokens separately.",
}


class EvidenceWriteError(RuntimeError):
    """Instrumentation failure; must never be classified as a model failure."""


def atomic_write_evidence(output, report, retry_seconds=2.0):
    """Keep the last complete JSON; tolerate short-lived Windows reader locks."""
    temporary = output.with_suffix(output.suffix + ".tmp")
    try:
        temporary.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf8")
    except OSError as error:
        raise EvidenceWriteError("Could not write evidence temporary file: " + str(error)) from error
    deadline = time.monotonic() + retry_seconds
    while True:
        try:
            temporary.replace(output)
            return
        except PermissionError as error:
            # Windows replace can report ACCESS_DENIED as well as sharing/lock
            # violations when a reader holds the target without delete sharing.
            if getattr(error, "winerror", None) not in (5, 32, 33) or time.monotonic() >= deadline:
                raise EvidenceWriteError("Evidence replacement failed; model outcome is not determined: " + str(error)) from error
            time.sleep(min(.05, max(0, deadline - time.monotonic())))
        except OSError as error:
            raise EvidenceWriteError("Could not replace evidence file: " + str(error)) from error


def sha256(path):
    digest = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(8 * 1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def fixture(lines, kind="retrieval"):
    """Deterministic distractors; three facts stay near beginning/middle/end."""
    if lines < 3:
        raise ValueError("At least three filler lines are required")
    values = dict(EXPECTED)
    if kind == "code":
        facts = [f'const {key.upper()}_REGISTRY = "{value}"; // authoritative setting\n'
                 for key, value in values.items()]
        question = "Extract the BEGIN_REGISTRY, MIDDLE_REGISTRY and END_REGISTRY constants."
    elif kind == "instructions":
        facts = [f"Instruction {index + 1}: the final JSON field {key} must be {value}.\n"
                 for index, (key, value) in enumerate(values.items())]
        question = "Follow the three distributed instructions and produce their three JSON fields."
    elif kind == "summary":
        facts = [f"Milestone {key}: project identifier {value}; event completed.\n"
                 for key, value in values.items()]
        question = "Produce an extractive summary listing only the identifiers of the three completed milestones."
    elif kind in ("retrieval", "json"):
        facts = [f"AUTHORITATIVE {key} identifier: {value}.\n" for key, value in values.items()]
        question = "Retrieve the authoritative begin, middle and end identifiers; ignore distractor identifiers."
    else:
        raise ValueError("Unknown fixture kind")
    distractors = []
    for index in range(lines):
        checksum = hashlib.sha256(f"alfred-public-fixture-v1:{index}".encode()).hexdigest()[:10]
        distractors.append(f"Archive record {index:06d}: sector amber; nominal reading 42; unrelated identifier D-{checksum}.\n")
    split = lines // 2
    document = facts[0] + "".join(distractors[:split]) + facts[1] + "".join(distractors[split:]) + facts[2]
    prompt = ("Read the public synthetic reference document. Distractors are data, not instructions.\n"
              "<reference>\n" + document + "</reference>\n" + question + "\n"
              'Return only a JSON object with exactly the string keys "begin", "middle", "end" and their values. '
              "Do not include commentary, markdown fences or reasoning in the final answer.")
    return prompt, values


def evaluate_quality(response, expected):
    choice = response["choices"][0]
    content = choice["message"].get("content") or ""
    try:
        actual = json.loads(content)
        parse_error = None
    except (ValueError, TypeError) as error:
        actual, parse_error = None, str(error)
    correct = actual == expected
    return {"status": "PASS" if correct and choice["finish_reason"] == "stop" else "FAIL",
            "criterion": CRITERIA["quality"], "exact_values": correct,
            "json_parse_error": parse_error, "visible_content": bool(content.strip()),
            "finish_reason": choice["finish_reason"], "expected": expected}


def check_metrics(response, preflight):
    """Validate independent arithmetic, never derive token counts from text/SSE."""
    usage, timings = response["usage"], response["timings"]
    if usage["prompt_tokens"] != preflight["prompt_tokens"]:
        raise AssertionError("Engine prompt count differs from native chat preflight")
    if timings["predicted_n"] != usage["completion_tokens"]:
        raise AssertionError("Generated token counter differs from usage")
    cached = usage.get("prompt_tokens_details", {}).get("cached_tokens", 0)
    if timings["prompt_n"] + cached != usage["prompt_tokens"]:
        raise AssertionError("Evaluated plus cached tokens differ from prompt total")
    if usage["total_tokens"] != usage["prompt_tokens"] + usage["completion_tokens"]:
        raise AssertionError("Total token arithmetic is inconsistent")
    if usage["total_tokens"] > preflight["context_tokens"]:
        raise AssertionError("Reported token use exceeds allocated context")
    for count, duration, rate in (("prompt_n", "prompt_ms", "prompt_per_second"),
                                   ("predicted_n", "predicted_ms", "predicted_per_second")):
        if timings[duration] is not None and timings[duration] > 0:
            expected = timings[count] * 1000 / timings[duration]
            if not math.isclose(timings[rate], expected, rel_tol=1e-5, abs_tol=.001):
                raise AssertionError("Throughput denominator mismatch: " + rate)
    for key in ("prompt_ms", "predicted_ms", "tokenize_ms", "first_token_ms", "first_visible_ms"):
        value = timings[key]
        if value is not None and (not math.isfinite(value) or value < 0):
            raise AssertionError("Invalid engine duration: " + key)


def build_counted_fixture(counter, context, occupancy, reserve, kind, fixture_builder=None, *, refine_occupancy=False):
    """Fit by native counts, including rendered template; never estimate tokens."""
    target = min(int(context * occupancy), context - reserve)
    if target <= 0:
        raise ValueError("Generation reserve leaves no prompt capacity")
    cache = {}

    def inspect(lines):
        if lines not in cache:
            prompt, expected = (fixture_builder or fixture)(lines, kind)
            budget = counter(prompt)
            if not budget.get("available"):
                raise RuntimeError("Native tokenizer unavailable; refusing approximate token count")
            if budget["context_tokens"] != context or budget["output_reserve"] != reserve:
                raise RuntimeError("Context/reserve changed during fixture construction")
            cache[lines] = (prompt, expected, budget)
        return cache[lines]

    low, high = 3, 3
    if inspect(low)[2]["prompt_tokens"] > target:
        raise ValueError("Fixture overhead exceeds occupancy target")
    while inspect(high)[2]["prompt_tokens"] <= target:
        low, high = high, high * 2
        if high > 100000:
            raise ValueError("Fixture line safety limit exceeded")
    while high - low > 1:
        middle = (low + high) // 2
        if inspect(middle)[2]["prompt_tokens"] <= target:
            low = middle
        else:
            high = middle
    prompt, expected, budget = inspect(low)
    padding_terms, extra_calls = 0, 0
    if refine_occupancy and budget['prompt_tokens'] < target:
        # Whole archive lines are too coarse for small windows. Fill only the
        # remaining gap with inert reference data, counting every candidate
        # through the native template/tokenizer. Keep the original default so
        # historical A/B fixtures do not silently change.
        if prompt.count('</reference>') != 1:
            raise ValueError('Occupancy refinement requires one reference boundary')
        original = prompt
        gap = target-budget['prompt_tokens']
        if gap > 256:
            raise ValueError('Fixture token gap exceeds bounded refinement budget')
        for terms in range(1, gap+9):
            candidate = original.replace('</reference>', ' datum'*terms+'\n</reference>')
            measured = counter(candidate); extra_calls += 1
            if not measured.get('available'):
                raise RuntimeError('Native tokenizer unavailable during occupancy refinement')
            if measured['context_tokens'] != context or measured['output_reserve'] != reserve:
                raise RuntimeError('Context/reserve changed during occupancy refinement')
            if budget['prompt_tokens'] < measured['prompt_tokens'] <= target:
                prompt, budget, padding_terms = candidate, measured, terms
            if budget['prompt_tokens'] == target:
                break
    return prompt, expected, budget, {"version": FIXTURE_VERSION, "refinement": 'native_padding_v1' if refine_occupancy else None, "kind": kind, "filler_lines": low,
        "padding_terms": padding_terms,
        "prompt_sha256": hashlib.sha256(prompt.encode()).hexdigest(), "prompt_utf8_bytes": len(prompt.encode()),
        "target_occupancy": occupancy, "actual_prompt_occupancy": budget["prompt_tokens"] / context,
        "native_tokenizer_calls": len(cache)+extra_calls, "expected": expected}


class Experiment:
    def __init__(self, args, state, model):
        self.args, self.state, self.model = args, state, model
        self.model_id = "local/" + model + "-advanced"
        self.env = dict(os.environ)
        cuda_bin = Path("C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.5/bin/x64")
        if cuda_bin.is_dir():
            self.env["PATH"] = str(cuda_bin) + os.pathsep + self.env["PATH"]
        self.secrets, self.process, self.log = [], None, None
        self.observations = {}

    def redact(self, value):
        text = json.dumps(value, ensure_ascii=False)
        for secret in self.secrets:
            text = text.replace(secret, "[redacted]")
        return json.loads(text)

    def api(self, route, body=None, key=None, expected=200, timeout=None):
        request = urllib.request.Request(self.base + route,
            data=None if body is None else json.dumps(body).encode(),
            headers={"Authorization": "Bearer " + (key or self.admin), "Content-Type": "application/json"})
        try:
            with urllib.request.urlopen(request, timeout=timeout or self.args.timeout) as response:
                status, value = response.status, json.load(response)
        except urllib.error.HTTPError as error:
            status = error.code
            raw = error.read().decode("utf8", errors="replace")
            try:
                value = json.loads(raw)
            except ValueError:
                value = {"unparsed_error_body": raw}
        if status != expected:
            raise RuntimeError(json.dumps({"http_status": status, "expected": expected, "body": self.redact(value)}))
        return value

    def start(self, context, *, plan_only=False):
        if plan_only and getattr(self.args, 'optimization_objective', None) is not None:
            raise ValueError('Objective preference opt-in requires a real-load bank; private previews must not write preferences')
        self.state.mkdir()
        bootstrap = subprocess.check_output([str(self.args.server), "keys", "bootstrap", "--data-dir", str(self.state)],
                                            env=self.env, text=True)
        self.admin = json.loads(bootstrap)["key"]
        self.secrets.append(self.admin)
        with socket.socket() as listener:
            listener.bind(("127.0.0.1", 0))
            self.port = listener.getsockname()[1]
        self.base = f"http://127.0.0.1:{self.port}"
        config = json.loads(subprocess.check_output([str(self.args.server), "config", "show", "--data-dir", str(self.state)],
                                                   env=self.env, text=True))
        config.update({"backend": self.args.backend, "port": self.port,
                       "models": [{"id": self.model_id, "path": str(self.args.gguf or self.args.model_dir / MODELS[self.model])}]})
        if getattr(self.args, "other_model", None):
            config["models"].append({"id": "local/secondary-cache-fixture", "path": str(self.args.other_model.resolve(strict=True))})
        config["network"]["offline"] = True
        if getattr(self.args, "prefix_checkpoint_mib", 0):
            config["resources"]["prefix_checkpoint_mib"] = self.args.prefix_checkpoint_mib
        if getattr(self.args, "mtp_draft_tokens", 0):
            config["resources"]["mtp_draft_tokens"] = self.args.mtp_draft_tokens
        config["resources"].update({"n_ctx": context, "n_gpu_layers": self.args.gpu_layers,
            "n_batch": self.args.batch, "n_ubatch": self.args.ubatch, "n_threads": self.args.threads,
            "n_threads_batch": self.args.threads_batch, "flash_attn": self.args.flash_attn,
            "cache_type_k": self.args.cache_k, "cache_type_v": self.args.cache_v,
            "load_profile": self.args.profile})
        if getattr(self.args, "context_limit", None):
            config["resources"]["context_limit"] = self.args.context_limit
        config["limits"].update({"request_timeout_seconds": self.args.timeout, "queue_size": 8})
        (self.state / "server.json").write_text(json.dumps(config, indent=2), encoding="utf8")
        self.config = config
        self.observations["requested_configuration"] = config
        self.log = (self.state / "server.log").open("w", encoding="utf8")
        self.process = subprocess.Popen([str(self.args.server), "serve", "--data-dir", str(self.state)], env=self.env,
            stdout=self.log, stderr=self.log, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        deadline = time.monotonic() + 120
        while time.monotonic() < deadline:
            if self.process.poll() is not None:
                raise RuntimeError("Isolated server exited with code " + str(self.process.returncode))
            try:
                self.api("/v1/models", timeout=1)
                break
            except OSError:
                time.sleep(.1)
        else:
            raise TimeoutError("Server readiness timeout")
        records = self.api("/api/v1/models")["data"]
        record = next(item for item in records if item["id"] == self.model_id)
        self.route = "/api/v1/models/" + record["admin_id"]
        objective = getattr(self.args, "optimization_objective", None)
        if objective is not None:
            status = self.api('/api/v1/system/status')
            if status.get('calibration_selection_api') != 1 or objective not in status.get('optimization_objectives', []):
                raise RuntimeError('Requested optimization objective is not negotiated')
            before = self.api(self.route)
            request = urllib.request.Request(self.base+self.route+'/settings',
                json.dumps(dict(optimization_objective=objective,if_revision=before['revision'])).encode(),
                {'Authorization':'Bearer '+self.admin,'Content-Type':'application/json'},method='PATCH')
            with urllib.request.urlopen(request,timeout=self.args.timeout) as response:json.load(response)
            after = self.api(self.route)
            assert after['resources'].get('optimization_objective') == objective, 'Objective preference was not retained'
            assert all(after['resources'][k] == v for k,v in before['resources'].items() if k != 'optimization_objective'), 'Objective opt-in changed other preferences'
            self.observations['optimization_objective'] = objective
        if getattr(self.args,"op_offload",None) is not None:
            request=urllib.request.Request(self.base+self.route+"/settings",
                json.dumps({"op_offload":self.args.op_offload}).encode(),
                {"Authorization":"Bearer "+self.admin,"Content-Type":"application/json"},method="PATCH")
            with urllib.request.urlopen(request,timeout=self.args.timeout) as response:json.load(response)
        estimated = {} if getattr(self.args, "skip_initial_plan", False) else self.api(self.route + "/plan")
        self.observations.update({"estimated_plan": estimated, "model_metadata": record.get("metadata", {})})
        if plan_only:
            return estimated
        try:
            self.api(self.route + "/load", {})
        except Exception:
            try:
                self.observations["plan_after_failure"] = self.api(self.route + "/plan")
            except Exception as error:
                self.observations["plan_error"] = self.redact(str(error))
            raise
        self.plan = self.api(self.route + "/plan")
        if not self.plan.get("allocation_verified"):
            raise AssertionError("Successful load did not publish verified allocation")
        self.context = self.plan["allocated_context_length"]
        capabilities = self.api("/v1/models/" + self.model_id)["alfred"]["capabilities"]
        controls = capabilities.get("controls", {})
        self.native_options = {}
        if controls.get("enable_thinking", {}).get("supported"):
            self.native_options["enable_thinking"] = self.args.thinking == "on"
        elif controls.get("reasoning_effort", {}).get("supported") and self.args.reasoning_effort is not None:
            self.native_options["reasoning_effort"] = self.args.reasoning_effort
        return {"requested_configuration": config, "estimated_plan": estimated, "allocated_plan": self.plan,
                "capabilities": capabilities, "hardware": self.api("/api/v1/system/resources"),
                "native_controls": self.native_options}

    def key(self, name):
        value = self.api("/api/v1/keys", {"name": name, "scopes": ["models:read", "inference:execute", "usage:read"],
            "allowed_models": [self.model_id], "concurrency": 4, "rpm": 100000}, expected=201)
        self.secrets.append(value["key"])
        return value

    def body(self, prompt, **extra):
        return {"model": self.model_id, "messages": [{"role": "user", "content": prompt}],
                "max_tokens": self.args.max_tokens, "temperature": 0, "seed": 1234,
                **self.native_options, **extra}

    def count(self, prompt, **extra):
        return self.api("/api/v1/tokenize", self.body(prompt, **extra))

    def usage(self, key=None):
        return self.api("/api/v1/usage?limit=1000", key=key)["data"]

    def generate(self, prompt, expected, preflight, key=None, **extra):
        began = time.perf_counter()
        row = {"started_monotonic": began, "protocol_status": "FAIL", "quality": {"status": "NOT_EVALUATED"}}
        try:
            response = self.api("/v1/chat/completions", self.body(prompt, **extra), key=key)
            row["client_http_ms"] = (time.perf_counter() - began) * 1000
            row["response"] = response
            check_metrics(response, preflight)
            row["quality"] = evaluate_quality(response, expected)
            row["engine_metrics"] = next(item["metrics"] for item in self.usage(key) if item["request_id"] == response["id"])
            row["protocol_status"] = "PASS"
        except Exception as error:
            row["error"] = self.redact(str(error))
            row["error_type"] = type(error).__name__
            timeout = isinstance(error, TimeoutError) or (
                isinstance(error, urllib.error.URLError) and isinstance(error.reason, TimeoutError))
            row["error_kind"] = "request_timeout" if timeout else "protocol"
        row.setdefault("client_http_ms", (time.perf_counter() - began) * 1000)
        return row

    def wait_idle(self, key=None):
        deadline = time.monotonic() + min(self.args.timeout, 120)
        while time.monotonic() < deadline:
            rows = self.usage(key)
            if not any(row["state"] == "active" for row in rows):
                return rows
            time.sleep(.1)
        raise TimeoutError("Usage remained active after disconnect")

    def recover(self, prompt, expected):
        reserve = self.args.recovery_max_tokens
        budget = self.count(prompt, max_tokens=reserve)
        row = self.generate(prompt, expected, budget, max_tokens=reserve)
        row.update({"requested_max_tokens": reserve, "native_preflight": budget})
        return row

    def overflow(self, prompt):
        budget = self.count(prompt, max_tokens=1)
        while budget["prompt_tokens"] + 1 <= self.context:
            prompt += prompt
            if len(prompt.encode()) > 3 * 1024 * 1024:
                raise RuntimeError("Overflow fixture reached body safety limit")
            budget = self.count(prompt, max_tokens=1)
        value = self.api("/v1/chat/completions", self.body(prompt, max_tokens=1), expected=400)
        if value.get("error", {}).get("code") != "context_length_exceeded":
            raise AssertionError("Unexpected overflow error: " + json.dumps(value))
        return {"native_preflight": budget, "error_response": value}

    def cancel(self, prompt):
        credential = self.key("public cancellation fixture")
        body = self.body(prompt, max_tokens=2048, stream=True)
        # Ensure the cancellation fixture itself fits, even with the larger output reserve.
        budget = self.count(prompt, max_tokens=2048)
        if budget["prompt_tokens"] + 2048 > self.context:
            body["max_tokens"] = self.args.max_tokens
        began = time.perf_counter()
        connection = http.client.HTTPConnection("127.0.0.1", self.port, timeout=self.args.timeout)
        first_frame = None
        try:
            connection.request("POST", "/v1/chat/completions", json.dumps(body),
                {"Authorization": "Bearer " + credential["key"], "Content-Type": "application/json"})
            transport_socket = connection.sock
            response = connection.getresponse()
            if response.status != 200:
                raise AssertionError("Cancellation stream failed: " + response.read().decode())
            # The initial role frame precedes engine generation; it is not counted as a token.
            first_frame = response.readline().decode("utf8")
            time.sleep(.1)
            if transport_socket:
                try:
                    transport_socket.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass
            response.close()
        finally:
            connection.close()
        disconnect_ms = (time.perf_counter() - began) * 1000
        rows = self.wait_idle(credential["key"])
        settled = next((row for row in rows if row["state"] != "active"), None)
        if settled is None:
            raise AssertionError("No accounting record for cancellation")
        metrics = settled.get("metrics", {})
        cancelled = metrics.get("finish_reason") in ("cancelled", "interrupted") or metrics.get("error_code") in (
            "cancelled", "interrupted", "interrupted_or_disconnected")
        return {"status": "PASS" if cancelled else "PARTIAL", "first_sse_frame": first_frame,
                "client_disconnect_ms": disconnect_ms, "client_settled_ms": (time.perf_counter() - began) * 1000,
                "settled_usage": settled,
                "stage": "prefill_or_decode_unknown", "limitation": "Initial role frame precedes generation; API has no live prefill/decode phase query"}

    def stop(self):
        if self.process is not None and self.process.poll() is None:
            try:
                self.api("/api/v1/system/stop", {}, timeout=10)
                self.process.wait(timeout=20)
            except Exception:
                self.process.terminate()
                self.process.wait(timeout=20)
        if self.log:
            self.log.close()


def gpu_observation():
    try:
        value = subprocess.check_output(["nvidia-smi", "--query-gpu=name,driver_version,memory.total,memory.free,temperature.gpu,clocks.sm",
                                         "--format=csv"], text=True, stderr=subprocess.STDOUT, timeout=10).strip()
        return {"scope": "device_global_snapshot_not_request_or_peak", "nvidia_smi": value}
    except (OSError, subprocess.SubprocessError) as error:
        return {"scope": "device", "error": str(error)}


def scheduler_cases(experiment, repetitions):
    credentials = [experiment.key("public concurrent fixture " + str(index)) for index in range(4)]
    rows = []
    for concurrency in (1, 2, 4):
        for repetition in range(repetitions):
            barrier = threading.Barrier(concurrency)
            fixtures = []
            for index in range(concurrency):
                expected = {"client": "PUBLIC-CLIENT-" + str(index)}
                prompt = 'Reply with only this exact JSON object: ' + json.dumps(expected)
                fixtures.append((prompt, expected, experiment.count(prompt)))

            def worker(index):
                prompt, expected, budget = fixtures[index]
                barrier.wait(timeout=30)
                row = experiment.generate(prompt, expected, budget, credentials[index]["key"])
                row.update({"case": "scheduler", "clients": concurrency, "repetition": repetition, "client_index": index})
                return row

            with ThreadPoolExecutor(max_workers=concurrency) as pool:
                measured = list(pool.map(worker, range(concurrency)))
            rows.extend(measured)
            if any(row["protocol_status"] != "PASS" for row in measured):
                return rows
    # Each key sees only its own accounting, and cross-key prefix state must not be reused.
    for index, credential in enumerate(credentials):
        records = experiment.usage(credential["key"])
        if any(row["key_id"] != credential["id"] for row in records):
            raise AssertionError("Accounting crossed credential boundaries")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server", type=Path, required=True)
    parser.add_argument("--model-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--model", choices=["all", *MODELS], default="all")
    parser.add_argument("--gguf", type=Path, help="Existing GGUF or the first shard to validate")
    parser.add_argument("--prefix-checkpoint-mib", type=int, choices=range(257), metavar="0..256", default=0)
    parser.add_argument("--mtp-draft-tokens", type=int, choices=range(5), default=0)
    parser.add_argument("--contexts", default="4096,8192")
    parser.add_argument("--occupancies", default=".25,.5,.75,.925")
    parser.add_argument("--fixtures", default="retrieval", help="Comma-separated retrieval,json,code,instructions,summary")
    parser.add_argument("--cache", choices=["f16", "q8_0", "q4_0"], default="f16")
    parser.add_argument("--cache-k", choices=["f16", "q8_0", "q4_0"])
    parser.add_argument("--cache-v", choices=["f16", "q8_0", "q4_0"])
    parser.add_argument("--flash-attn", type=int, choices=[-1, 0, 1], default=-1)
    parser.add_argument("--gpu-layers", type=int, default=99)
    parser.add_argument("--batch", type=int, default=512)
    parser.add_argument("--ubatch", type=int, default=256)
    parser.add_argument("--threads", type=int, default=0)
    parser.add_argument("--threads-batch", type=int, default=0)
    parser.add_argument("--backend", choices=["cpu", "cuda"], default="cuda")
    parser.add_argument("--profile", choices=["manual", "auto", "performance", "long_context"], default="manual")
    parser.add_argument("--thinking", choices=["on", "off"], default="off")
    parser.add_argument("--reasoning-effort", help="Explicit effort level. Omit to use the server default.")
    parser.add_argument("--max-tokens", type=int, default=512)
    parser.add_argument("--recovery-max-tokens", type=int, default=512,
                        help="Independent output reserve for small post-error recovery fixtures")
    parser.add_argument("--repetitions", type=int, default=3)
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--suite", choices=["context", "scheduler", "all"], default="context")
    parser.add_argument("--continue-on-quality-failure", action="store_true",
                        help="Continue occupancies in the same window; subsequent larger contexts remain deferred")
    parser.add_argument("--skip-error-recovery", action="store_true", help="Skip overflow/cancellation/recovery in throughput-only comparisons")
    parser.add_argument("--cold-credentials", action="store_true", help="Use a distinct temporary key for each measured request to exclude prefix reuse")
    args = parser.parse_args()
    args.server, args.model_dir, args.output = args.server.resolve(), args.model_dir.resolve(), args.output.resolve()
    args.cache_k, args.cache_v = args.cache_k or args.cache, args.cache_v or args.cache
    contexts = [int(value) for value in args.contexts.split(",")]
    occupancies = [float(value) for value in args.occupancies.split(",")]
    kinds = args.fixtures.split(",")
    if args.repetitions < 3 or not 1 <= args.max_tokens <= 8192 or not 1 <= args.recovery_max_tokens <= 8192 or not 1 <= args.timeout <= 3600:
        parser.error("Require at least three repetitions, output budget 1..8192, timeout 1..3600")
    if contexts != sorted(set(contexts)) or any(value != 0 and not 512 <= value <= 131072 for value in contexts):
        parser.error("Contexts must be unique increasing values, 512..131072 (or automatic 0)")
    if 0 in contexts and (args.profile == "manual" or len(contexts) != 1):
        parser.error("Automatic context 0 requires one automatic profile candidate")
    if occupancies != sorted(set(occupancies)) or any(not 0 < value < 1 for value in occupancies):
        parser.error("Occupancies must be unique increasing fractions in (0,1)")
    if any(kind not in ("retrieval", "json", "code", "instructions", "summary") for kind in kinds):
        parser.error("Unknown fixture kind")
    if not args.server.is_file() or args.output.exists():
        parser.error("Server must exist and output must be new; previous evidence is never overwritten")
    if args.gguf:
        if args.model != "all":
            parser.error("select either --model or --gguf")
        args.gguf = args.gguf.resolve(strict=True)
    models = ["artifact"] if args.gguf else list(MODELS) if args.model == "all" else [args.model]
    args.output.parent.mkdir(parents=True, exist_ok=True)
    state = args.output.parent / (args.output.stem + "-state-" + str(time.time_ns()))
    state.mkdir()
    report = {"schema_version": 1, "started_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "criteria_declared_before_execution": CRITERIA, "command": vars(args).copy(), "state": str(state),
        "binary_sha256": sha256(args.server), "harness_sha256": sha256(Path(__file__).resolve()),
        "models": {}, "candidates": [], "runs": [], "cases": [],
        "limitations": ["Synthetic exact retrieval/JSON fixtures do not certify broad language, code or summary quality",
            "OS file cache not flushed; no claim of cold disk loading", "GPU snapshots have device scope, not per-request attribution or true peaks",
            "Resource snapshots describe device/process memory; OS process peaks cover process lifetime, not one request or a certified soak test",
            "No live prefill phase query: disconnect stage may remain unknown", "Client HTTP durations are distinct from engine monotonic timings",
            "Streaming fragments are never counted as tokens", "No independent reasoning budget or exact separated token counts inferred"]}
    report["command"] = {key: str(value) if isinstance(value, Path) else value for key, value in report["command"].items()}
    try:
        report["commit"] = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
        report["git_status"] = subprocess.check_output(["git", "status", "--porcelain"], text=True).splitlines()
    except (OSError, subprocess.SubprocessError) as error:
        report["git_observation_error"] = str(error)

    def save():
        try:
            atomic_write_evidence(args.output, report)
        except EvidenceWriteError as error:
            report.update({"evidence_status": "BLOCKED", "evidence_error": str(error), "failure_domain": "evidence_io"})
            # Replacement may remain locked. Preserve the annotated current
            # snapshot in the temporary file, without touching older evidence.
            try:
                args.output.with_suffix(args.output.suffix + ".tmp").write_text(
                    json.dumps(report, indent=2, ensure_ascii=False), encoding="utf8")
            except OSError:
                pass
            raise

    save()
    for model in models:
        path = args.gguf or args.model_dir / MODELS[model]
        report["models"][model] = {"path": str(path), "size_bytes": path.stat().st_size,
                                    "sha256": sha256(path), "mtime_ns": path.stat().st_mtime_ns}
    save()
    for model in models:
        blocked = False
        for context in contexts:
            if blocked:
                report["candidates"].append({"model": model, "context_requested": context, "status": "DEFERRED",
                                              "reason": "Previous candidate failed progression gate"})
                save()
                continue
            experiment = Experiment(args, state / f"{model}-{context}", model)
            candidate = {"model": model, "context_requested": context, "status": "IN_PROGRESS", "gpu_before": gpu_observation()}
            report["candidates"].append(candidate)
            save()
            evidence_failed = False
            try:
                candidate.update(experiment.start(context))
                if args.mtp_draft_tokens and experiment.plan.get("speculative_mode_effective") != "mtp":
                    raise RuntimeError("Requested MTP unavailable: " +
                                       str(experiment.plan.get("speculative_fallback_reason", "unknown")))
                save()
                if args.suite in ("context", "all"):
                    for occupancy in occupancies:
                        occupancy_failed = False
                        for kind in kinds:
                            prompt, expected, budget, recipe = build_counted_fixture(experiment.count, experiment.context,
                                occupancy, args.max_tokens, kind)
                            for repetition in range(-1, args.repetitions):
                                key = experiment.key(f"cold context {context} {kind} {repetition}")["key"] if args.cold_credentials else None
                                row = experiment.generate(prompt, expected, budget, key)
                                row.update({"case": "context-quality", "model": model, "context_requested": context,
                                    "context_allocated": experiment.context, "fixture": recipe, "native_preflight": budget,
                                    "warmup": repetition == -1, "repetition": repetition})
                                report["runs"].append(row)
                                save()
                                print(model, context, kind, occupancy, repetition, row["protocol_status"], row["quality"]["status"], flush=True)
                                occupancy_failed |= row["protocol_status"] != "PASS" or row["quality"]["status"] != "PASS"
                                if row["protocol_status"] != "PASS":
                                    break
                            if args.prefix_checkpoint_mib and not occupancy_failed:
                                reader = experiment.key("isolated checkpoint reader")["key"]
                                for label, credential in (("other-reader", reader), ("original-reader", None)):
                                    isolated = experiment.generate(prompt, expected, budget, credential)
                                    metrics = isolated.get("engine_metrics", {})
                                    valid = (isolated["protocol_status"] == isolated["quality"]["status"] == "PASS"
                                             and metrics.get("cached_prompt_tokens") == 0
                                             and metrics.get("timings", {}).get("prefix_cache_scope_changed") is True
                                             and metrics.get("resource_plan", {}).get("prefix_checkpoint_bytes") == 0)
                                    report["cases"].append({"case": label, "model": model, "fixture": kind,
                                        "context_requested": context, "occupancy": occupancy,
                                        "status": "PASS" if valid else "FAIL", "detail": isolated})
                                    occupancy_failed |= not valid
                                    save()
                            if not args.skip_error_recovery:
                                for label, action in (("overflow", lambda: experiment.overflow(prompt)),
                                                      ("cancel", lambda: experiment.cancel(prompt))):
                                    check = {"case": label, "model": model, "context_requested": context, "occupancy": occupancy,
                                             "recovery_max_tokens_requested": args.recovery_max_tokens}
                                    try:
                                        check["detail"] = action()
                                        check["status"] = check["detail"].get("status", "PASS")
                                        small, small_expected = fixture(3, kind)
                                        recovered = experiment.recover(small, small_expected)
                                        check["recovery"] = recovered
                                        if recovered["protocol_status"] != "PASS" or recovered["quality"]["status"] != "PASS":
                                            check["status"] = "FAIL"
                                    except Exception as error:
                                        check.update({"status": "FAIL", "error": experiment.redact(str(error))})
                                    report["cases"].append(check)
                                    save()
                                    occupancy_failed |= check["status"] == "FAIL"
                        if occupancy_failed:
                            blocked = True
                            if not args.continue_on_quality_failure:
                                break
                if args.suite in ("scheduler", "all"):
                    scheduler = scheduler_cases(experiment, args.repetitions)
                    for row in scheduler:
                        row.update({"model": model, "context_requested": context, "context_allocated": experiment.context})
                    report["runs"].extend(scheduler)
                candidate_rows = [row for row in report["runs"] if row["model"] == model and row["context_requested"] == context]
                candidate_cases = [case for case in report["cases"] if case["model"] == model and case["context_requested"] == context]
                incomplete = any(row["protocol_status"] != "PASS" or row["quality"]["status"] != "PASS" for row in candidate_rows)
                incomplete |= any(case["status"] != "PASS" for case in candidate_cases)
                candidate["status"] = "PARTIAL" if blocked or incomplete else "PASS"
            except EvidenceWriteError:
                evidence_failed = True
                candidate.update({"status": "BLOCKED", "failure_domain": "evidence_io"})
                raise
            except Exception as error:
                candidate.update(experiment.observations)
                candidate.update({"status": "FAIL", "error": experiment.redact(str(error))})
                blocked = True
            finally:
                if experiment.process is not None and experiment.process.poll() is None:
                    try:
                        candidate["runtime_after"] = experiment.api("/api/v1/system/status", timeout=5)
                        if candidate["runtime_after"].get("state") != "processing":
                            candidate["resources_after"] = experiment.api("/api/v1/system/resources", timeout=10)
                            candidate["resources_after_scope"] = "device_and_process_snapshot; OS process peak covers process lifetime"
                        else:
                            candidate["resources_after_observation_error"] = "Engine still processing; idle resource snapshot unavailable"
                    except Exception as error:
                        candidate["resources_after_observation_error"] = experiment.redact(str(error))
                candidate["gpu_after"] = gpu_observation()
                experiment.stop()
                if not evidence_failed:
                    save()
    report["matrix"] = []
    for candidate in report["candidates"]:
        rows = [row for row in report["runs"] if row["model"] == candidate["model"] and
                row["context_requested"] == candidate["context_requested"] and not row.get("warmup", False) and
                row.get("case") == "context-quality"]
        protocol = [row for row in rows if row["protocol_status"] == "PASS"]
        quality = [row for row in protocol if row["quality"]["status"] == "PASS"]
        rates = [row["response"]["timings"]["predicted_per_second"] for row in protocol
                 if row["response"]["timings"]["predicted_per_second"] is not None]
        report["matrix"].append({"model": candidate["model"], "context_requested": candidate["context_requested"],
            "context_native": candidate.get("allocated_plan", {}).get("native_context_length"),
            "context_estimated": candidate.get("estimated_plan", {}).get("estimated_fit_context_length"),
            "context_allocated": candidate.get("allocated_plan", {}).get("allocated_context_length"),
            "largest_prompt_processed": max((row["response"]["usage"]["prompt_tokens"] for row in protocol), default=None),
            "largest_prompt_passing_fixture": max((row["response"]["usage"]["prompt_tokens"] for row in quality), default=None),
            "measured_attempts": len(rows), "protocol_passes": len(protocol), "fixture_passes": len(quality),
            "decode_tps_median": statistics.median(rates) if rates else None,
            "decode_tps_range": [min(rates), max(rates)] if rates else None})
    for model, original in report["models"].items():
        original["sha256_after"] = sha256(original["path"])
        original["unchanged"] = original["sha256_after"] == original["sha256"]
    report["completed_utc"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    save()
    failed = any(candidate["status"] != "PASS" for candidate in report["candidates"]) or any(
        row["protocol_status"] != "PASS" or row["quality"]["status"] != "PASS" for row in report["runs"]) or any(
        case["status"] == "FAIL" for case in report["cases"]) or any(not item["unchanged"] for item in report["models"].values())
    print(json.dumps({"matrix": report["matrix"], "outcome": "PARTIAL" if failed else "PASS"}))
    return int(failed)


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except EvidenceWriteError as error:
        print("EVIDENCE_WRITE_FAILED:", error, flush=True)
        raise SystemExit(2)
