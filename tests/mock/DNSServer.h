#pragma once
#include "IPAddress.h"
enum class DNSReplyCode { NoError };
struct DNSServer { bool on = false; void setErrorReplyCode(DNSReplyCode) {} bool start(int, const char*, IPAddress) { on = true; return true; } void stop() { on = false; } void processNextRequest() {} };
