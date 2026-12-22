"""Fail-closed acceptance of interrupted and resumed measurements; no inference is simulated."""
import copy
from pathlib import Path
import unittest
from capacity_evidence_summary import summarize


def bank(held_only=False):
    row = dict(stage='held_out' if held_only else 'measurement', quality='PASS', protocol='PASS',
               finish_reason='stop', exact_values=True, native_preflight=dict(prompt_tokens=16384),
               prompt_sha256='fixture', timings=dict(cached_n=0, prompt_per_second=100,
                   predicted_per_second=10, first_token_ms=1000, predicted_n=73))
    return dict(runtime_identity=dict(binary_sha256='binary', source_revision='source', llama_commit='pin', backend='cuda'),
        binary_sha256='binary', model_identity=dict(sha256='weights', metadata=dict(template_sha256='template')),
        context=32768, plan=dict(allocated_context_length=32768, effective={}, allocated_memory=[]),
        parameters=dict(profile='auto', gpu_layers=-1, batch=512, ubatch=128, cache_k='f16', cache_v='f16',
            threads=12, threads_batch=8, flash=-1, offload_threshold='native', op_offload='native'),
        seed=1234, temperature=0, generation_budget=512, requested_reasoning='low', requested_thinking='on',
        structured=True, status='PASS', cases=[dict(runs=([dict(copy.deepcopy(row), stage='warmup')] if not held_only else []) +
                                                  [copy.deepcopy(row) for _ in range(1 if held_only else 5)])])


class EvidenceAcceptance(unittest.TestCase):
    def summary(self, *banks):
        return summarize([(Path('nonexistent-bank-'+str(i)), b) for i, b in enumerate(banks)], [32768])

    def test_interrupted_held_out_requires_separate_completed_probe(self):
        original = bank()
        original['status'] = 'in_progress'
        original['cases'][0]['runs'].append(dict(stage='held_out', protocol='RUNNING'))
        before = copy.deepcopy(original)
        self.assertEqual(self.summary(original)['status'], 'PARTIAL')
        result = self.summary(original, bank(True))
        self.assertEqual(result['status'], 'COMPLETE_NOT_PROMOTED')
        self.assertEqual(result['windows'][0]['cold_sample_count'], 5)
        self.assertEqual(original, before)

    def test_quality_failure_cannot_be_replaced_by_later_pass(self):
        failed = bank(True)
        failed['cases'][0]['runs'][0]['quality'] = 'FAIL'
        self.assertEqual(self.summary(bank(), failed, bank(True))['status'], 'STOPPED_AT_FAILED_GATE')

    def test_resumed_auto_placement_is_not_same_configuration_validation(self):
        cold, probe = bank(), bank(True)
        cold['plan']['effective']['n_gpu_layers'] = 27
        probe['plan']['effective']['n_gpu_layers'] = 28
        result = self.summary(cold, probe)
        self.assertEqual(result['windows'][0]['status'], 'PASS')
        self.assertFalse(result['windows'][0]['configuration_matched_held_out'])
        self.assertFalse(result['promotion'])

    def test_identity_or_input_changes_rejected(self):
        for changed in ('binary', 'template', 'prompt'):
            with self.subTest(changed=changed):
                data = bank(True)
                if changed == 'binary': data['runtime_identity']['binary_sha256'] = 'other'
                elif changed == 'template': data['model_identity']['metadata']['template_sha256'] = 'other'
                else:
                    data = bank()
                    data['cases'][0]['runs'][-1]['prompt_sha256'] = 'other'
                with self.assertRaises(ValueError): self.summary(bank(), data) if changed != 'prompt' else self.summary(data)

    def test_partial_cold_cohorts_cannot_be_pooled(self):
        data = bank()
        data['cases'][0]['runs'].pop()
        with self.assertRaises(ValueError): self.summary(data)

    def test_warmup_and_unique_cold_cohort_required(self):
        data = bank()
        data['cases'][0]['runs'].pop(0)
        with self.assertRaises(ValueError): self.summary(data)
        with self.assertRaises(ValueError): self.summary(bank(), bank())

    def test_cached_or_over_budget_input_rejected(self):
        for cache, tokens in ((1, 16384), (0, 32700)):
            data = bank(True)
            row = data['cases'][0]['runs'][0]
            row['timings']['cached_n'] = cache
            row['native_preflight']['prompt_tokens'] = tokens
            with self.assertRaises(ValueError): self.summary(data)


if __name__ == '__main__':
    unittest.main()
