"""Simulated adapter contracts, not LiteRT execution or real model validation."""
from dataclasses import replace
import unittest
from experiments.litert_lm_contract import Identity, Observation, READINESS, REQUIRED_SYMBOLS, StreamMailbox, negotiate


class Negotiation(unittest.TestCase):
    def setUp(self):
        self.identity = Identity('litertlm', 'a'*64, 'b'*64, 'c'*64, 'fixture-driver', 'npu', 1, 2)
        self.proofs = [Observation(self.identity, key, True, 'd'*64) for key in READINESS]

    def test_absent_model_or_gguf_cannot_advertise_runtime(self):
        for identity in (None, replace(self.identity, model_format='gguf')):
            result = negotiate(identity, REQUIRED_SYMBOLS, self.proofs)
            self.assertFalse(result['available'])
            self.assertTrue(all(value is None for value in result['capabilities'].values()))

    def test_headers_and_symbols_alone_are_not_validation(self):
        self.assertFalse(negotiate(self.identity, REQUIRED_SYMBOLS)['available'])
        for identity, symbols in ((replace(self.identity, api_major=2), REQUIRED_SYMBOLS),
                (replace(self.identity, api_minor=1), REQUIRED_SYMBOLS), (self.identity, set())):
            self.assertEqual(negotiate(identity, symbols, self.proofs)['reason'], 'required_abi_unavailable')

    def test_exact_simulated_evidence_does_not_invent_tools_or_streaming(self):
        result = negotiate(self.identity, REQUIRED_SYMBOLS, self.proofs)
        self.assertTrue(result['available'])
        for key in ('tools', 'json_schema', 'streaming', 'reasoning_xhigh'):
            self.assertIsNone(result['capabilities'][key])

    def test_identity_changes_invalidate_every_proof(self):
        for field, value in dict(model_sha256='e'*64, runtime_sha256='f'*64, hardware_sha256='0'*64,
                driver='different', backend='gpu', api_minor=3).items():
            with self.subTest(field=field):
                self.assertFalse(negotiate(replace(self.identity, **{field: value}), REQUIRED_SYMBOLS, self.proofs)['available'])

    def test_conflicting_negative_evidence_is_preserved(self):
        negative = Observation(self.identity, 'text', False, 'e'*64)
        for observations in (self.proofs+[negative], [negative]+self.proofs):
            result = negotiate(self.identity, REQUIRED_SYMBOLS, observations)
            self.assertFalse(result['available'])
            self.assertIs(result['capabilities']['text'], False)

    def test_deferred_speculation_is_rejected(self):
        self.assertEqual(negotiate(replace(self.identity, speculation='adaptive'), REQUIRED_SYMBOLS, self.proofs)['reason'],
                         'deferred_feature_requested')


class Mailbox(unittest.TestCase):
    def test_bounds_are_finite_integers(self):
        for value in (0, -1, True, 1.5, float('inf'), float('nan'), 67108865):
            with self.subTest(value=value):
                with self.assertRaises(ValueError): StreamMailbox(max_bytes=value)

    def test_full_queue_requests_cancel_without_waiting_and_invalidates_session(self):
        box = StreamMailbox(max_chunks=1)
        self.assertTrue(box.push(b'first'))
        self.assertFalse(box.push(b'overflow'))
        self.assertTrue(box.cancel_requested)
        self.assertFalse(box.session_reusable)
        self.assertEqual(box.pop(), b'first')

    def test_byte_budget_is_restored_by_consumption(self):
        box = StreamMailbox(max_bytes=3)
        self.assertTrue(box.push(b'123'))
        self.assertEqual(box.pop(), b'123')
        self.assertTrue(box.push(b'45'))
        self.assertFalse(box.push(b'67'))

    def test_cancel_does_not_destroy_callback_context_or_allow_session_reuse(self):
        box = StreamMailbox()
        box.cancel()
        with self.assertRaises(RuntimeError): box.assert_deletable()
        self.assertFalse(box.push(b'late'))
        box.finish()
        box.assert_deletable()
        self.assertFalse(box.session_reusable)

    def test_successful_terminal_callback_rejects_late_chunks(self):
        box = StreamMailbox()
        box.finish()
        self.assertFalse(box.push(b'late'))
        self.assertTrue(box.session_reusable)
        with self.assertRaises(TypeError): box.push(bytearray(b'mutable'))


if __name__ == '__main__':
    unittest.main()
