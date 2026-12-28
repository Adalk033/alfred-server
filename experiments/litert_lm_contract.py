"""Isolated adapter contracts; never loads LiteRT, models, or production backends.

Proof objects are trusted adapter observations, not claims supplied by clients.
Unit fixtures are simulated evidence and do not make a real runtime available.
"""
from dataclasses import dataclass
import queue
import re
import threading


REQUIRED_SYMBOLS = frozenset(('litert_lm_get_api_version', 'litert_lm_engine_create',
    'litert_lm_engine_create_session', 'litert_lm_session_generate_content_stream',
    'litert_lm_session_cancel_process', 'litert_lm_session_delete', 'litert_lm_engine_delete'))
READINESS = frozenset(('load', 'text', 'cancel_recovery', 'unload'))
CAPABILITIES = READINESS | frozenset(('streaming', 'history', 'tools', 'json_schema',
    'reasoning_low', 'reasoning_medium', 'reasoning_high', 'reasoning_xhigh'))


@dataclass(frozen=True)
class Identity:
    model_format: str
    model_sha256: str
    runtime_sha256: str
    hardware_sha256: str
    driver: str
    backend: str
    api_major: int
    api_minor: int
    speculation: str = 'off'


@dataclass(frozen=True)
class Observation:
    identity: Identity
    capability: str
    passed: bool
    evidence_sha256: str


def is_hash(value):
    return isinstance(value, str) and re.fullmatch('[0-9a-f]{64}', value) is not None


def negotiate(identity, symbols, observations=()):
    """Fail closed before exposing effective capabilities; no inference here."""
    result = dict(available=False, state='BLOCKED', capabilities={key: None for key in sorted(CAPABILITIES)})
    if identity is None or identity.model_format != 'litertlm':
        return dict(result, reason='compatible_local_model_missing')
    if not all(is_hash(value) for value in (identity.model_sha256, identity.runtime_sha256, identity.hardware_sha256)):
        return dict(result, reason='incomplete_exact_identity')
    if not identity.driver or identity.backend not in ('cpu', 'gpu', 'npu'):
        return dict(result, reason='explicit_backend_and_driver_required')
    if identity.speculation != 'off':
        return dict(result, reason='deferred_feature_requested')
    if identity.api_major != 1 or identity.api_minor < 2 or not REQUIRED_SYMBOLS.issubset(symbols):
        return dict(result, reason='required_abi_unavailable')
    # A failed observation wins over a conflicting positive observation. Other
    # models, libraries, hardware, drivers and backends never donate capabilities.
    for observation in observations:
        if observation.identity != identity:
            continue
        if observation.capability not in CAPABILITIES or type(observation.passed) is not bool or not is_hash(observation.evidence_sha256):
            return dict(result, reason='invalid_adapter_observation')
        prior = result['capabilities'][observation.capability]
        result['capabilities'][observation.capability] = observation.passed if prior is None else prior and observation.passed
    ready = all(result['capabilities'][key] is True for key in READINESS)
    return dict(result, available=ready, state='VALIDATED_SCOPED' if ready else 'BLOCKED',
                reason='exact_runtime_model_observations' if ready else 'integral_validation_missing')


class StreamMailbox:
    """Bounded callback handoff without waiting for queue capacity.

    push() returns False when the adapter must request cancellation. The real
    adapter may call only the native cancellation API from that callback. It
    must retain this object until the native final callback, even after cancel.
    """
    def __init__(self, max_chunks=64, max_bytes=1048576):
        if type(max_chunks) is not int or not 1 <= max_chunks <= 4096 or type(max_bytes) is not int or not 1 <= max_bytes <= 67108864:
            raise ValueError('Finite integer mailbox bounds required (4096 chunks / 64MiB maximum)')
        self._queue = queue.Queue(maxsize=max_chunks)
        self._lock = threading.Lock()
        self._bytes = 0
        self._limit = max_bytes
        self.cancel_requested = False
        self.final_observed = False
        self.session_reusable = True

    def push(self, chunk):
        if not isinstance(chunk, bytes):
            raise TypeError('Copy native chunk to immutable bytes before handoff')
        with self._lock:
            if self.final_observed or self.cancel_requested:
                return False
            if self._bytes + len(chunk) > self._limit:
                self._cancel()
                return False
            try:
                self._queue.put_nowait(chunk)
            except queue.Full:
                self._cancel()
                return False
            self._bytes += len(chunk)
            return True

    def pop(self):
        with self._lock:
            chunk = self._queue.get_nowait()
            self._bytes -= len(chunk)
            return chunk

    def _cancel(self):
        self.cancel_requested = True
        self.session_reusable = False

    def cancel(self):
        with self._lock:
            self._cancel()

    def finish(self, failed=False):
        with self._lock:
            self.final_observed = True
            if failed:
                self._cancel()

    def assert_deletable(self):
        if not self.final_observed:
            raise RuntimeError('Callback context must survive until native completion')
