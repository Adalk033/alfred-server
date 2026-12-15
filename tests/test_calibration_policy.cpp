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
    std::cout << "calibration policy PASS\n";
}
