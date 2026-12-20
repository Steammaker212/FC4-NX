// Port 835 (pes13-nx): app/src/renut_engine/gpu/render/offscreen_scale_rule.h, IsScreenShaped.
//  - the screens (1280x720, 1920x1080, the tiles' 1280x736, 1024x576) are screen-shaped;
//  - PES's shadow colour target (1024x1024), its atlases (512x512, 512x128), a tall target and anything under
//    640x360 are not; the 4:3 640x480 is the edge case (not);
//  - the largest sizes do not overflow.
// Build: clang++ -std=c++20 -O2 -I app/src tools/tests/offscreen_scale_rule_test.cpp -o osr && ./osr
#include "renut_engine/gpu/render/offscreen_scale_rule.h"

#include <cstdio>

using renut::gpu::IsScreenShaped;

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
  Check(IsScreenShaped(1280, 720), "1280x720");
  Check(IsScreenShaped(1920, 1080), "1920x1080");
  Check(IsScreenShaped(1280, 736), "the tiles' 1280x736");
  Check(IsScreenShaped(1024, 576), "1024x576");
  Check(IsScreenShaped(640, 360), "640x360 (the smallest)");
  Check(!IsScreenShaped(1024, 1024), "the shadow colour target");
  Check(!IsScreenShaped(512, 512) && !IsScreenShaped(512, 128), "the atlases");
  Check(!IsScreenShaped(640, 480), "4:3");
  Check(!IsScreenShaped(639, 360) && !IsScreenShaped(640, 359), "under the smallest");
  Check(!IsScreenShaped(720, 1280), "tall");
  Check(!IsScreenShaped(0, 0), "zero");
  Check(IsScreenShaped(0xFFFFFFF0u, 0xFFFFFFF0u / 16 * 9), "huge sizes do not overflow");
  Check(!IsScreenShaped(0xFFFFFFFFu, 4096), "huge and flat");
  if (failures) return 1;
  std::printf("offscreen_scale_rule_test: ok\n");
  return 0;
}
