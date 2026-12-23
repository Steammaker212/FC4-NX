#pragma once
// fc4-nx (2026-12-23), diagnostic (banjo_renut_diag_black_watch): finds single black frames in play and writes what the
// renderer did in them, in the frame before and in the one after, to black_<n>.txt beside the game. See black_watch.cpp.
#include <atomic>
#include <string>

namespace renut::gpu {
struct VideoState;
struct PresentImage;
namespace black_watch {
extern std::atomic<bool> g_on;
inline bool On() { return g_on.load(std::memory_order_relaxed); }
bool Init();                 // once a frame, from the trace's frame start: reads the key
void Line(std::string text);  // the renderer's info lines while it is on (log.h)
void PresentLocked(VideoState &s, const PresentImage &image);  // the frame's image, the command list open
}  // namespace black_watch
}  // namespace renut::gpu
