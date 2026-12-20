// Port 897: rex/filesystem/utility_device_rules.h (the names of the utility partition's device and host folder).
//
// Build: clang++ -std=c++20 -O2 -static -I sdk/include tools/tests/utility_device_rules_test.cpp -o udr && ./udr
#include "rex/filesystem/utility_device_rules.h"

#include <cstdio>

using namespace rex::filesystem;

namespace {
int failures = 0;
void Check(bool ok, const char *what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}
}  // namespace

int main() {
  Check(UtilityDeviceMountPath(0) == "\\Device\\cache0", "the first device");
  Check(UtilityDeviceMountPath(kMaxUtilityDevices - 1) == "\\Device\\cache7", "the last device");
  Check(UtilityDeviceMountPath(kMaxUtilityDevices).empty(), "past the cap: none");
  Check(UtilityDeviceMountPath(-1).empty(), "a negative index: none");
  const std::filesystem::path root = "data";
  Check(UtilityDeviceHostFolder(root, 1) == std::filesystem::path("data") / "cache" / "cache1", "the host folder");
  Check(UtilityDeviceHostFolder({}, 0).empty(), "no data root: none");
  Check(UtilityDeviceHostFolder(root, 99).empty(), "past the cap: none");
  std::printf("utility_device_rules_test: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : 0;
}
