// tabletennis-nx (2026-12-12, the user: "use the natives library in the ultimate base and try and use as many as natives
// as possible from it for this game", "verify on pc of course"): the ids of this game's hand-written natives
// (app/src/cpu/hot/tabletennis_hand_*.h), after the base's 24 (banjo_hand_natives.h). Which library native each one is,
// and how it was matched: docs/tabletennis-natives.md. Keys: tabletennis_hand_natives (all of them) and
// tabletennis_hand_off (a list of addresses turned off alone), cpu/banjo_hot_guest.cpp (pgr3-nx's pattern).
#pragma once

#include <cstdint>

namespace banjo::hand {

enum : uint32_t {
  kTtFirst = 24,
  // The C runtime and the XDK's memory routines.
  kN824386F0 = kTtFirst,  // the small copy
  kN8256AA58,             // XMemSet's vector fill
  kN8256C840,             // XMemCpy
  kN82434140,             // memmove
  kN82437C10,             // _stricmp
  kN82436300,             // strstr
  // Direct3D and the math library.
  kN82357E08,  // the vertex shader float constants' writer
  kN82357F50,  // the pixel shader float constants' writer (registers 0-19)
  kN82363B38,  // the state flush: dirty register words into packets
  kN823659D8,  // sine
  kN820DECA8,  // 3x4 matrix product
  kN820C3AD8,  // the same in place
  // The audio threads (XAudio / XACT).
  kN8247BB40,  // deinterleave with a gain ramp, 1 channel
  kN8247BC50,  // 2 channels
  kN8247BD70,  // 4 channels
  kN8247BEA8,  // 6 channels
  kN8246A0E8,  // a frame buffer's format change
  kN824696F8,  // the router (the ramped channel mix)
  kN82467370,  // the reverb
  // Loading.
  kN823F8240,  // zlib 1.2.1's inflate()
  // Found second (2026-12-12): XAudio's PCM source, where the decoded sounds are resampled.
  kN824801B8,  // mono
  kN82480298,  // stereo
  kTtEnd
};

// The guest address each id stands for (for the log line and tabletennis_hand_off), in the enum's order.
inline constexpr uint32_t kTtAddress[kTtEnd - kTtFirst] = {
    0x824386F0, 0x8256AA58, 0x8256C840, 0x82434140, 0x82437C10, 0x82436300, 0x82357E08,
    0x82357F50, 0x82363B38, 0x823659D8, 0x820DECA8, 0x820C3AD8, 0x8247BB40, 0x8247BC50,
    0x8247BD70, 0x8247BEA8, 0x8246A0E8, 0x824696F8, 0x82467370, 0x823F8240,
    0x824801B8, 0x82480298};

}  // namespace banjo::hand
