import importlib.util
import sqlite3
import unittest
from pathlib import Path

spec=importlib.util.spec_from_file_location('trace_analysis',Path(__file__).resolve().parents[1]/'scripts/analyze-inference-trace.py')
analysis=importlib.util.module_from_spec(spec);spec.loader.exec_module(analysis)

class PhaseAttribution(unittest.TestCase):
    def setUp(self):
        self.db=sqlite3.connect(':memory:')
        self.db.executescript('''
            CREATE TABLE StringIds(id INTEGER,value TEXT);
            CREATE TABLE NVTX_EVENTS(start INTEGER,end INTEGER,text TEXT,textId INTEGER,globalTid INTEGER);
            CREATE TABLE CUPTI_ACTIVITY_KIND_RUNTIME(start INTEGER,end INTEGER,globalTid INTEGER,correlationId INTEGER,nameId INTEGER);
            CREATE TABLE CUPTI_ACTIVITY_KIND_KERNEL(start INTEGER,end INTEGER,globalPid INTEGER,correlationId INTEGER,demangledName INTEGER);
            CREATE TABLE CUPTI_ACTIVITY_KIND_MEMCPY(start INTEGER,end INTEGER,globalPid INTEGER,correlationId INTEGER,bytes INTEGER,copyKind INTEGER);
            INSERT INTO StringIds VALUES(1,'cudaMemcpyAsync'),(2,'kernel');
            INSERT INTO NVTX_EVENTS VALUES(0,10,'alfred.prefill',NULL,16777217),(10,20,'alfred.decode',NULL,16777217);
            INSERT INTO CUPTI_ACTIVITY_KIND_RUNTIME VALUES(5,6,16777217,7,1),(12,13,16777217,8,1);
            INSERT INTO CUPTI_ACTIVITY_KIND_MEMCPY VALUES(15,25,16777216,7,1024,1);
            INSERT INTO CUPTI_ACTIVITY_KIND_KERNEL VALUES(21,30,16777216,8,2);
        ''')
    def tearDown(self): self.db.close()
    def test_async_work_follows_launch_not_execution_window(self):
        phases=analysis.analyze(self.db)['phases']
        self.assertEqual(phases[0]['copies']['1']['bytes'],1024)
        self.assertEqual(phases[1]['copies'],{})
        self.assertEqual(phases[1]['kernels']['kernel']['gpu_duration_sum_ns'],9)
    def test_other_process_with_same_correlation_is_not_attributed(self):
        self.db.execute('INSERT INTO CUPTI_ACTIVITY_KIND_KERNEL VALUES(12,15,33554432,8,2)')
        result=analysis.analyze(self.db)
        self.assertEqual(result['unattributed']['kernel_events'],1)
        self.assertEqual(result['phases'][1]['kernels']['kernel']['instances'],1)
    def test_global_trace_without_phase_markers_is_rejected(self):
        self.db.execute('DELETE FROM NVTX_EVENTS')
        with self.assertRaisesRegex(ValueError,'cannot infer decode'): analysis.analyze(self.db)
    def test_graph_replay_is_reported_separately_from_internal_nodes(self):
        self.db.execute('CREATE TABLE CUPTI_ACTIVITY_KIND_GRAPH_TRACE(start INTEGER,end INTEGER,globalPid INTEGER,correlationId INTEGER)')
        self.db.execute('INSERT INTO CUPTI_ACTIVITY_KIND_GRAPH_TRACE VALUES(20,35,16777216,8)')
        result=analysis.analyze(self.db)['phases'][1]
        self.assertEqual(result['graphs'],dict(instances=1,gpu_duration_sum_ns=15))
        self.assertEqual(result['kernels']['kernel']['gpu_duration_sum_ns'],9)
    def test_flash_attention_requires_executed_kernel_evidence(self):
        self.assertIsNone(analysis.analyze(self.db)['phases'][1]['flash_attention_kernel_observed'])
        self.db.execute("UPDATE StringIds SET value='flash_attn_ext_vec<float>' WHERE id=2")
        self.assertTrue(analysis.analyze(self.db)['phases'][1]['flash_attention_kernel_observed'])

if __name__=='__main__': unittest.main()
