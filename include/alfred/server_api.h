#pragma once
#include "alfred/inference_service.h"
namespace alfred {
void register_key_endpoints(httplib::Server &http, ServerStore &store, const Authorizer &authorize);
}
