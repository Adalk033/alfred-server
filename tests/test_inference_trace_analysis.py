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
    def test_overlap_union_preserves_gaps_and_rejects_invalid_intervals(self):
        self.assertEqual(analysis.interval_union_ns([(0,4),(2,6),(3,4),(9,12),(12,14)]),11)
        self.assertEqual(analysis.interval_union_ns([]),0)
        with self.assertRaises(ValueError): analysis.interval_union_ns([(4,3)])
    def test_host_coverage_is_clipped_and_gpu_coverage_follows_async_launch(self):
        self.db.execute('INSERT INTO CUPTI_ACTIVITY_KIND_RUNTIME VALUES(8,15,16777217,9,1)')
        result=analysis.analyze(self.db)['phases']
        self.assertEqual(result[0]['timeline_coverage']['host_cuda_api_union_ns'],3)
        self.assertEqual(result[0]['timeline_coverage']['host_range_outside_cuda_api_ns'],7)
        self.assertEqual(result[0]['timeline_coverage']['attributed_copy_gpu_union_ns'],10)
        self.assertEqual(result[1]['timeline_coverage']['attributed_kernel_gpu_union_ns'],9)
    def test_node_coverage_never_adds_overlapping_graph_ranges(self):
        self.db.execute('CREATE TABLE CUPTI_ACTIVITY_KIND_GRAPH_TRACE(start INTEGER,end INTEGER,globalPid INTEGER,correlationId INTEGER)')
        self.db.execute('INSERT INTO CUPTI_ACTIVITY_KIND_GRAPH_TRACE VALUES(20,35,16777216,8)')
        self.db.execute('INSERT INTO CUPTI_ACTIVITY_KIND_MEMCPY VALUES(25,32,16777216,8,1024,1)')
        result=analysis.analyze(self.db)['phases'][1]['timeline_coverage']
        self.assertEqual(result['attributed_kernel_or_copy_gpu_union_ns'],11)
    def test_host_synchronization_coverage_is_a_subset_not_an_additional_duration(self):
        self.db.execute("INSERT INTO StringIds VALUES(3,'cudaStreamSynchronize_ptsz')")
        self.db.execute('INSERT INTO CUPTI_ACTIVITY_KIND_RUNTIME VALUES(12,16,16777217,9,3)')
        result=analysis.analyze(self.db)['phases'][1]['timeline_coverage']
        self.assertEqual(result['host_cuda_api_union_ns'],4)
        self.assertEqual(result['host_synchronization_api_union_ns'],4)
        self.assertEqual(result['host_range_outside_cuda_api_ns'],6)

    def cpu_marks(self, values, at=19, thread=16777217):
        if 'uint64Value' not in {r[1] for r in self.db.execute('PRAGMA table_info(NVTX_EVENTS)')}:
            self.db.execute('ALTER TABLE NVTX_EVENTS ADD COLUMN uint64Value INTEGER')
        for name,value in values.items():
            self.db.execute('INSERT INTO NVTX_EVENTS(start,text,globalTid,uint64Value) VALUES(?,?,?,?)',
                            (at,name,thread,value))

    def test_old_trace_cpu_time_stays_unknown_instead_of_becoming_a_gap_estimate(self):
        for p in analysis.analyze(self.db)['phases']:
            self.assertEqual(p['host_cpu_accounting']['status'],'unknown')
            self.assertTrue(all(v is None for v in p['host_cpu_accounting']['counters_ns'].values()))

    def test_cpu_counters_convert_units_and_may_exceed_wall_time(self):
        self.cpu_marks({name:i+1 for i,name in enumerate(analysis.CPU_COUNTERS)})
        result=analysis.analyze(self.db)['phases'][1]['host_cpu_accounting']
        self.assertEqual(result['status'],'observed')
        self.assertEqual(list(result['counters_ns'].values()),[100,200,300,400])
        self.assertGreater(result['counters_ns']['process_user_ns'],10)

    def test_partial_cpu_counters_preserve_missing_as_unknown(self):
        self.cpu_marks({'alfred.cpu.process.user_100ns':0})
        result=analysis.analyze(self.db)['phases'][1]['host_cpu_accounting']
        self.assertEqual(result['status'],'partial')
        self.assertEqual(result['counters_ns']['process_user_ns'],0)
        self.assertIsNone(result['counters_ns']['launch_thread_user_ns'])

    def test_duplicate_and_invalid_cpu_payloads_are_rejected_without_summing(self):
        self.cpu_marks({'alfred.cpu.process.user_100ns':3,'alfred.cpu.process.kernel_100ns':-1})
        self.cpu_marks({'alfred.cpu.process.user_100ns':4,'alfred.cpu.thread.user_100ns':'invalid'})
        result=analysis.analyze(self.db)['phases'][1]['host_cpu_accounting']
        self.assertEqual(result['status'],'unknown')
        self.assertEqual(len(result['rejected_metrics']),3)

    def test_cpu_marks_follow_their_thread_and_innermost_range(self):
        self.cpu_marks({'alfred.cpu.process.user_100ns':7},thread=33554433)
        self.db.execute("INSERT INTO NVTX_EVENTS(start,end,text,globalTid) VALUES(11,19,'alfred.prefill',16777217)")
        self.cpu_marks({'alfred.cpu.process.user_100ns':9},at=18)
        phases=analysis.analyze(self.db)['phases']
        self.assertEqual(phases[1]['host_cpu_accounting']['status'],'unknown')
        self.assertEqual(phases[2]['host_cpu_accounting']['counters_ns']['process_user_ns'],900)

if __name__=='__main__': unittest.main()
