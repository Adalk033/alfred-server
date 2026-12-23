"""Reject timing provenance when actual execution differs despite equal inputs."""
import copy
import unittest
from joint_optimization_contract import measured_execution_matches


class ExecutionIdentity(unittest.TestCase):
    def setUp(self):
        self.plan = dict(allocation_verified=True,
            effective=dict(n_ctx=8192, n_gpu_layers=42, n_ubatch=256),
            allocated_memory=[dict(kind='device', name='CUDA0', model_bytes=100,
                context_bytes=20, compute_bytes=30, free_bytes=500),
                dict(kind='host', name='CPU', model_bytes=200, context_bytes=0, compute_bytes=0)],
            tensor_placement_overrides=[dict(pattern='blk.0.ffn.*', buffer='CPU')],
            tensor_split=[1.0, 0.0], checkpoint_budget_bytes=0)
        self.record = dict(allocation=copy.deepcopy(self.plan))

    def test_observational_snapshots_and_row_order_do_not_change_execution(self):
        self.plan['allocated_memory'].reverse()
        self.plan['allocated_memory'][1]['free_bytes'] = 100
        self.plan['planning_metrics'] = dict(total_ms=999)
        self.assertTrue(measured_execution_matches(self.record, self.plan))

    def test_equal_layer_count_does_not_prove_equal_execution(self):
        changes = (
            lambda p: p['allocated_memory'][0].update(model_bytes=101),
            lambda p: p['allocated_memory'][0].update(context_bytes=21),
            lambda p: p['allocated_memory'][0].update(compute_bytes=31),
            lambda p: p['tensor_placement_overrides'][0].update(buffer='CUDA0'),
            lambda p: p.update(tensor_split=[0.9, 0.1]),
            lambda p: p.update(checkpoint_budget_bytes=1048576),
            lambda p: p['effective'].update(n_ubatch=128),
        )
        for change in changes:
            with self.subTest(change=changes.index(change)):
                plan = copy.deepcopy(self.plan)
                change(plan)
                self.assertFalse(measured_execution_matches(self.record, plan))

    def test_estimates_are_not_actual_execution_proof(self):
        for target in ('record', 'plan', 'both'):
            with self.subTest(target=target):
                record, plan = copy.deepcopy(self.record), copy.deepcopy(self.plan)
                if target in ('record', 'both'): record['allocation']['allocation_verified'] = False
                if target in ('plan', 'both'): plan['allocation_verified'] = False
                self.assertFalse(measured_execution_matches(record, plan))


if __name__ == '__main__':
    unittest.main()
