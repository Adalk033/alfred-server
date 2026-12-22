#include "alfred/calibration_policy.h"
#include <iostream>
#include <cstdlib>
using namespace alfred;
static void check(bool ok, const char* label) {
    if (!ok) { std::cerr << label << '\n'; std::exit(1); }
}
int main() {
    json a = {{"identity",{{"model","test"}}},{"workload","reasoning"},
        {"fixture_version","v3"},{"generation_budget",256},{"quality","exact_match"},
        {"validation_status","held_out_pass"},{"allocated_context",8192},
        {"decode_tps_median",50},{"prefill_tps_median",500},{"latency_ms_median",100},
        {"ttft_ms_median",10},{"allocation",{{"allocated_memory",json::array({
            {{"kind","device"},{"model_bytes",100},{"context_bytes",50},{"compute_bytes",20}},
            {{"kind","host"},{"model_bytes",80},{"context_bytes",10},{"compute_bytes",5}}})}}}};
    auto b=a;
    check(!calibration_policy::dominates(a,b),"equal candidates do not dominate");
    b["latency_ms_median"]=120;
    check(calibration_policy::dominates(a,b),"same task, strictly better latency");
    b["workload"]="long_chat";
    check(!calibration_policy::dominates(a,b),"no cross-task dominance");
    b=a; b["generation_budget"]=96;
    check(!calibration_policy::dominates(a,b),"no cross-budget dominance");
    b=a; b["fixture_version"]="v4";
    check(!calibration_policy::dominates(a,b),"no cross-fixture dominance");
    b=a; b["identity"]["model"]="other";
    check(!calibration_policy::dominates(a,b),"no cross-environment dominance");
    b=a; b["quality"]="fail";
    check(!calibration_policy::dominates(a,b),"failed quality is not comparable");
    b=a; b["allocated_context"]=16384; b["latency_ms_median"]=120;
    check(!calibration_policy::dominates(a,b),"preserve larger context frontier");
    b=a; b["allocation"]["allocated_memory"][0]["model_bytes"]=200;
    b["allocation"]["allocated_memory"][1]["model_bytes"]=10;
    check(!calibration_policy::dominates(a,b),"host/device tradeoff is not interchangeable capacity");
    check(calibration_policy::bytes(a,"device")==170 && calibration_policy::bytes(a,"host")==95,"separate domains");
    check(calibration_policy::fixture_version("code",96)=="public_code_v2","legacy fixture version preserved");
    check(calibration_policy::fixture_version("code",256)=="public_code_v3_budget_256","new budget versioned");
    check(calibration_policy::contains(calibration_policy::workloads,"tool_roundtrip") &&
          calibration_policy::fixture_version("tool_roundtrip",256)=="public_tool_roundtrip_v1_total_budget_256",
          "semantic tool fixture and total budget have an independent identity");
    const json expected={{"parcel","ALFA120"},{"zone","SOUTH"}};
    std::vector<ToolCall> calls={{"public-call","lookup_parcel",expected}};
    check(calibration_policy::tool_roundtrip_arguments(calls,expected),"semantic arguments accepted");
    calls[0].arguments["zone"]="EAST";
    check(!calibration_policy::tool_roundtrip_arguments(calls,expected),"valid JSON with wrong semantic zone rejected");
    calls[0].arguments=expected;calls[0].arguments["extra"]=true;
    check(!calibration_policy::tool_roundtrip_arguments(calls,expected),"extra arguments rejected");
    calls[0].arguments=expected;calls[0].id.clear();
    check(!calibration_policy::tool_roundtrip_arguments(calls,expected),"empty call identity rejected");
    calls[0].id="public-call";calls.push_back(calls[0]);
    check(!calibration_policy::tool_roundtrip_arguments(calls,expected),"multiple tool calls rejected");
    json fast=a, near=a, chained=a;
    fast["test_id"]="fast";near["test_id"]="near";chained["test_id"]="chained";
    near["latency_ms_median"]=104;near["allocation"]["allocated_memory"][0]["model_bytes"]=90;
    chained["latency_ms_median"]=108;chained["allocation"]["allocated_memory"][0]["model_bytes"]=1;
    std::vector<json> rows={fast,near,chained};
    std::vector<int> order={0,1,2};
    do {
        json pool=json::array();for(int i:order) pool.push_back(rows[i]);
        check(calibration_policy::select(pool,"balanced","auto",false)["test_id"]=="near","balanced interval anchored to fastest, independent of record order");
        check(calibration_policy::select(pool,"low_latency","auto",false)["test_id"]=="fast","latency objective independent from memory tie");
        check(calibration_policy::select(pool,"low_memory","auto",false)["test_id"]=="chained","memory objective preserves separate device axis");
    } while(std::next_permutation(order.begin(),order.end()));
    near["prefill_tps_median"]=900;near["decode_tps_median"]=80;near["allocated_context"]=16384;
    check(calibration_policy::select(json::array({fast,near}),"prompt_throughput","auto",false)["test_id"]=="near","prefill objective");
    check(calibration_policy::select(json::array({fast,near}),"generation_throughput","auto",false)["test_id"]=="near","decode objective");
    check(calibration_policy::select(json::array({fast,near}),"max_context","auto",false)["test_id"]=="near","context objective");
    check(calibration_policy::select(json::array(),"balanced","auto",false).is_null(),"no evidence has no fabricated choice");
    check(!calibration_policy::conservative_resources({{"cache_type_k","q8_0"}},{"cache_type_k"}),"conservative automatic KV requires F16");
    check(calibration_policy::conservative_resources({{"cache_type_k","q8_0"}},{"n_ubatch"}),"conservative objective preserves explicit quantization");
    std::cout << "calibration policy PASS\n";
}
