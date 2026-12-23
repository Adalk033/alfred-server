"""Fast fixture/acceptance checks; these do not execute or simulate inference."""
import json
from argparse import Namespace
from pathlib import Path
import tempfile
import unittest
import urllib.error
from unittest.mock import Mock, patch
from sustained_decode import verify_drafts

from advanced_inference_validation import (EXPECTED, EvidenceWriteError, Experiment, atomic_write_evidence,
                                           build_counted_fixture, check_metrics, evaluate_quality, fixture)


class AcceptanceCriteriaTests(unittest.TestCase):
    def test_private_plan_cannot_opt_in_by_writing_preferences(self):
        experiment=object.__new__(Experiment)
        experiment.args=Namespace(optimization_objective='low_memory')
        experiment.state=Mock();experiment.api=Mock()
        with self.assertRaises(ValueError):experiment.start(8192,plan_only=True)
        experiment.state.mkdir.assert_not_called()
        experiment.api.assert_not_called()

    def test_transport_timeout_is_not_a_model_quality_failure(self):
        for error in (TimeoutError('private-test-token'),
                      urllib.error.URLError(TimeoutError('private-test-token')),
                      AssertionError('private-test-token')):
            with self.subTest(error=type(error).__name__):
                experiment=object.__new__(Experiment)
                experiment.api=Mock(side_effect=error)
                experiment.body=Mock(return_value={})
                experiment.redact=lambda value:value.replace('private-test-token','[redacted]')
                row=experiment.generate('public fixture',EXPECTED,{})
                self.assertEqual(row['protocol_status'],'FAIL')
                self.assertEqual(row['quality']['status'],'NOT_EVALUATED')
                self.assertEqual(row['error_type'],type(error).__name__)
                self.assertEqual(row['error_kind'],'protocol' if isinstance(error,AssertionError) else 'request_timeout')
                self.assertNotIn('private-test-token',row['error'])

    def test_draft_accounting_requires_evidence(self):
        self.assertTrue(verify_drafts(None, 0, 128))
        self.assertFalse(verify_drafts(None, 3, 128))
        metrics = dict(draft_tokens_generated=12, draft_tokens_accepted=9, draft_tokens_unused=3,
                       draft_iterations=4, draft_acceptance_rate=.75)
        self.assertTrue(verify_drafts(metrics, 3, 128))
        self.assertFalse(verify_drafts(metrics, 0, 128))
        self.assertFalse(verify_drafts(metrics, 2, 128))
        self.assertFalse(verify_drafts(metrics, 3, 8))
        for field in metrics:
            self.assertFalse(verify_drafts({**metrics, field: 0}, 3, 128))

    def response(self, content=None, finish="stop"):
        return {"choices": [{"message": {"content": json.dumps(EXPECTED) if content is None else content},
                              "finish_reason": finish}]}

    def test_http_success_and_visible_text_are_not_quality(self):
        self.assertEqual(evaluate_quality(self.response("A plausible answer"), EXPECTED)["status"], "FAIL")
        self.assertEqual(evaluate_quality(self.response(""), EXPECTED)["status"], "FAIL")

    def test_exact_json_with_length_finish_is_truncation(self):
        self.assertEqual(evaluate_quality(self.response(finish="length"), EXPECTED)["status"], "FAIL")
        self.assertEqual(evaluate_quality(self.response(), EXPECTED)["status"], "PASS")

    def test_wrong_values_and_unrequested_fields_fail(self):
        self.assertEqual(evaluate_quality(self.response(json.dumps({**EXPECTED, "extra": 1})), EXPECTED)["status"], "FAIL")
        self.assertEqual(evaluate_quality(self.response(json.dumps({**EXPECTED, "end": "wrong"})), EXPECTED)["status"], "FAIL")

    def test_public_fixture_positions_and_reproducibility(self):
        for kind in ("retrieval", "json", "code", "instructions", "summary"):
            prompt, expected = fixture(100, kind)
            self.assertEqual((prompt, expected), fixture(100, kind))
            begin, middle, end = (prompt.index(value) for value in EXPECTED.values())
            self.assertLess(begin, len(prompt) * .1)
            self.assertTrue(len(prompt) * .4 < middle < len(prompt) * .6)
            self.assertGreater(end, len(prompt) * .85)
            self.assertEqual(expected, EXPECTED)

    def test_counted_builder_requires_native_availability(self):
        with self.assertRaisesRegex(RuntimeError, "refusing approximate"):
            build_counted_fixture(lambda _: {"available": False}, 4096, .5, 512, "retrieval")

    def test_builder_preserves_reserve_and_template_count_contract(self):
        # A deliberately artificial counter verifies the caller contract only.
        # Its arithmetic is never used by real experiments.
        calls = []

        def artificial_counter(prompt):
            calls.append(prompt)
            return {"available": True, "context_tokens": 10000, "output_reserve": 512,
                    "prompt_tokens": len(prompt) + 123}

        prompt, expected, budget, recipe = build_counted_fixture(artificial_counter, 10000, .5, 512, "retrieval")
        self.assertEqual(budget["prompt_tokens"], len(prompt) + 123)
        self.assertLessEqual(budget["prompt_tokens"], 5000)
        self.assertGreater(budget["prompt_tokens"], 4800)
        self.assertEqual(recipe["native_tokenizer_calls"], len(calls))
        self.assertEqual(expected, EXPECTED)

    def test_engine_counter_and_timing_inconsistency_is_detected(self):
        usage = {"prompt_tokens": 100, "completion_tokens": 20, "total_tokens": 120,
                 "prompt_tokens_details": {"cached_tokens": 30}}
        timings = {"prompt_n": 70, "prompt_ms": 100, "prompt_per_second": 700,
                   "predicted_n": 20, "predicted_ms": 200, "predicted_per_second": 100,
                   "tokenize_ms": 1, "first_token_ms": 110, "first_visible_ms": 110}
        response = {"usage": usage, "timings": timings}
        preflight = {"prompt_tokens": 100, "context_tokens": 4096}
        check_metrics(response, preflight)
        timings["prompt_per_second"] = 1000
        with self.assertRaisesRegex(AssertionError, "denominator mismatch"):
            check_metrics(response, preflight)
        timings["prompt_per_second"] = 700
        preflight["prompt_tokens"] = 99
        with self.assertRaisesRegex(AssertionError, "differs from native"):
            check_metrics(response, preflight)

    def test_native_refinement_reaches_target_without_altering_answers(self):
        def counter(prompt):
            return dict(available=True,context_tokens=10000,output_reserve=512,prompt_tokens=len(prompt)+123)
        old,expected,old_budget,_=build_counted_fixture(counter,10000,.5,512,'retrieval')
        prompt,actual,budget,recipe=build_counted_fixture(counter,10000,.5,512,'retrieval',refine_occupancy=True)
        self.assertEqual(actual,expected)
        self.assertGreaterEqual(budget['prompt_tokens'],old_budget['prompt_tokens'])
        self.assertLessEqual(budget['prompt_tokens'],5000)
        self.assertLess(5000-budget['prompt_tokens'],len(' datum')+1)
        self.assertGreater(recipe['padding_terms'],0)
        for value in expected.values():self.assertEqual(prompt.count(value),old.count(value))

    def test_windows_reader_lock_retries_without_rewriting_previous_result(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "evidence.json"
            output.write_text('{"previous": true}', encoding="utf8")
            original_replace = Path.replace
            calls = []

            def transient_lock(source, target):
                calls.append(source)
                if len(calls) < 3:
                    self.assertEqual(json.loads(output.read_text(encoding="utf8")), {"previous": True})
                    error = PermissionError("reader holds delete sharing")
                    error.winerror = 5
                    raise error
                return original_replace(source, target)

            with patch.object(Path, "replace", autospec=True, side_effect=transient_lock):
                atomic_write_evidence(output, {"current": True})
            self.assertEqual(len(calls), 3)
            self.assertEqual(json.loads(output.read_text(encoding="utf8")), {"current": True})

    def test_persistent_lock_is_evidence_failure_and_preserves_previous_result(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "evidence.json"
            output.write_text('{"previous": true}', encoding="utf8")
            error = PermissionError("persistent lock")
            error.winerror = 32
            with patch.object(Path, "replace", side_effect=error):
                with self.assertRaises(EvidenceWriteError):
                    atomic_write_evidence(output, {"current": True}, retry_seconds=0)
            self.assertEqual(json.loads(output.read_text(encoding="utf8")), {"previous": True})
            self.assertEqual(json.loads(output.with_suffix(".json.tmp").read_text(encoding="utf8")), {"current": True})

    def test_non_windows_permission_error_does_not_retry(self):
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / "evidence.json"
            with patch.object(Path, "replace", side_effect=PermissionError("not a sharing violation")) as replace:
                with self.assertRaises(EvidenceWriteError):
                    atomic_write_evidence(output, {})
            self.assertEqual(replace.call_count, 1)

    def test_recovery_uses_independent_native_budget_consistently(self):
        experiment = object.__new__(Experiment)
        experiment.args = Namespace(max_tokens=256, recovery_max_tokens=512)
        budget = {"available": True, "prompt_tokens": 350, "context_tokens": 4096, "output_reserve": 512}
        experiment.count = Mock(return_value=budget)
        experiment.generate = Mock(return_value={"protocol_status": "PASS"})
        row = experiment.recover("public recovery fixture", EXPECTED)
        experiment.count.assert_called_once_with("public recovery fixture", max_tokens=512)
        experiment.generate.assert_called_once_with("public recovery fixture", EXPECTED, budget, max_tokens=512)
        self.assertEqual(row["requested_max_tokens"], 512)
        self.assertEqual(row["native_preflight"]["output_reserve"], 512)


if __name__ == "__main__":
    unittest.main()
