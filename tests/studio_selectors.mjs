/** Evaluate the checked-out Studio selectors in memory. No UI, provider or credential access. */
import { readFileSync } from "node:fs";
import { pathToFileURL } from "node:url";
import { join } from "node:path";
import { stripTypeScriptTypes } from "node:module";
import { strict as assert } from "node:assert";

const dir = join(process.argv[2], "studio/frontend/src/features/chat");
const read = name => readFileSync(join(dir, name + ".ts"), "utf8").replaceAll("\r", "");
const providers = read("external-providers");
const normalize = providers.match(/export const PROVIDER_MAX_OUTPUT_TOKENS_MIN[^]*?export function normalizeProviderMaxOutputTokens[^]*?\n}/)[0];
const caps = read("provider-capabilities");
const start = caps.indexOf("export interface ProviderCapabilities");
assert(start > 0);
const moduleText = [
  'const REMOTE_UNSLOTH_PROVIDER_TYPE="unsloth_remote";',
  'const resolveModelCatalogEntry=()=>null;', // synthetic model absent from public catalogs
  read("served-windows"), read("custom-reasoning"), normalize, caps.slice(start)
].join("\n");
const studio = await import("data:text/javascript;base64,"+
  Buffer.from(stripTypeScriptTypes(moduleText)).toString("base64"));
const target = {id:"fixture",baseUrl:"http://127.0.0.1"};
const model = "local/qwen4";
const learn = context_length => studio.learnServedWindows(target,[{
  id:model, context_length, max_output_tokens:8192,
  alfred:{capabilities:{reasoning_effort_levels:["low","high","xhigh"]}}
}]);
const cases = [];
function check(label,id,cap,requested,expected) {
  const value = studio.externalRequestMaxTokens("custom",id,cap,requested,target);
  assert.equal(value,expected,label);
  cases.push({label,id,cap,requested,body:value==null ? {} : {max_tokens:value}});
}
learn(32768);
for (const n of [512,4096,8192,8193,16384,32768])
  check("empty connection limit",model,null,n,n===32768?null:n);
check("connection limit",model,8192,16384,8192);
learn(4096);
check("refreshed",model,null,4096,null);
check("other model","local/other",null,4096,4096);
const custom = studio.getExternalReasoningCapabilities("custom",model);
const enabled = studio.getExternalReasoningCapabilities("custom",model,
  {reasoningConfig:{enabled:true,style:"reasoning_effort"}});
assert.deepEqual(enabled.reasoningEffortLevels,["none","low","medium","high"]);
assert.equal(custom.supportsReasoning,false);
const memory = await import(pathToFileURL(join(dir,"lib/per-model-params.ts")));
const checkpoint = "external::fixture::"+encodeURIComponent(model);
const changed = memory.pickRememberedChanges({temperature:0.2,maxTokens:16384,maxSeqLength:1,
  reasoningEffort:"high",enableThinking:true});
assert.deepEqual(changed,{temperature:0.2,maxTokens:16384});
const saved = memory.getRememberedParamsPatch(true,{},checkpoint,changed,changed);
const restored = JSON.parse(JSON.stringify(saved));
const current = {temperature:0.7,maxTokens:512};
const replay = memory.getReplayedParams(true,restored,current,checkpoint,true,8192);
assert.deepEqual(replay,{temperature:0.2,maxTokens:8192});
assert.deepEqual(memory.getReplayedParams(true,restored,current,"other",true),current);
assert.deepEqual(memory.getReplayedParams(false,restored,current,checkpoint,true),current);
assert.deepEqual(memory.getReplayedParams(true,restored,current,checkpoint,true,32768),changed);
const sampling = studio.getProviderCapabilities("custom","chat_completions",model);
assert.deepEqual(sampling,{temperature:true,topP:true,topK:false,minP:false,
  repetitionPenalty:false,presencePenalty:true});
console.log(JSON.stringify({cases,custom,enabled,changed,replay,sampling},null,2));
