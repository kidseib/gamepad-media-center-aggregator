#pragma once

// L0-only: enough of curl's ABI for api/http.hpp declarations. The routing test
// never performs an HTTP request.
typedef long long curl_off_t;
struct curl_slist;
