// Port 805: rex/switch_forwarder_rule.h, banjo_forwarder_program_id = "auto" (tekken6-nx).
//  - a forwarder's id (05..., 0x00..., any outside 01...) is its own target; a retail or system id (01...) and 0 are not;
//  - only the exact setting "auto" is the automatic one.
//
// Build: clang++ -std=c++20 -O2 -static -I sdk/include tools/tests/forwarder_rule_test.cpp -o frt && ./frt
#include "rex/switch_forwarder_rule.h"

#include <cstdio>

using namespace rex::switchrt;

namespace {
int failures = 0;
void Check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}
}  // namespace

int main() {
  Check(AutomaticForwarderTarget(0x05D6EA1333487000ull) == 0x05D6EA1333487000ull, "a 05... forwarder is its own target");
  Check(AutomaticForwarderTarget(0x0100000000001000ull) == 0, "a system / retail 01... id is not");
  Check(AutomaticForwarderTarget(0x01FFFFFFFFFFFFFFull) == 0, "the top of the 01 range is not");
  Check(AutomaticForwarderTarget(0) == 0 && !IsAutomaticForwarderId(0), "id 0 is never a forwarder (it would name a folder of zeros)");
  Check(AutomaticForwarderTarget(0x0200000000000001ull) == 0x0200000000000001ull, "02... is outside the 01 range");
  Check(IsAutoSetting("auto") && !IsAutoSetting("Auto") && !IsAutoSetting("") && !IsAutoSetting("05D6EA1333487000"),
        "only 'auto' is automatic");
  if (failures == 0) std::printf("forwarder_rule_test: ok\n");
  return failures ? 1 : 0;
}
