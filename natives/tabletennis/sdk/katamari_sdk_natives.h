// Table Tennis (tabletennis-nx, the sync at base 74c526033, 2026-12-18): the SDK library natives of Project Gotham Racing 3
// (pgr3-nx's cpu/hot/sdk/, XDK 2.0.2099) ported by tools/port_natives.py for the functions that are the same instructions
// here apart from their addresses. Written by that tool (its file names and keys keep the base's "katamari_sdk" names);
// by hand after it: these first lines, PGR3's switch macros and its Runs<S>() below. Run it again to remake the set
// (docs/tabletennis-natives.md has the command).
//
// What a ported native is: a hand-written replacement for a function of the XDK library code the two games link (the C
// runtime, XAudio, XAudio2 / XMA). Each native is PGR3's own, with every guest address replaced by this game's (namespace
// n_<ADDRESS>, the calls C::sub_<ADDRESS>, hand.txt's lines); a native or helper that names an address the map has not is
// left out. Each is asked through banjo::hand::n_S<ADDRESS>::Native, which first asks the group switch SdkOn(group)
// (toml key katamari_sdk_natives_off: 1 C runtime, 2 maths, 4 printf, 8 XAudio loops, 16 XAudio glue, 32 Direct3D-side).
// Kill switch of the whole set: CMake RENUT_KATAMARI_SDK_NATIVES (ON). OFF: none of the headers is included; the wrappers
// decline and the recompiled originals run.
#pragma once

#include <type_traits>

#include "cpu/banjo_hot_guest.h"  // banjo::hot::GuardBusy

namespace banjo::renut_gpu {
extern int g_katamari_sdk_off;  // -1: not read yet
int KatamariSdkInit();
}  // namespace banjo::renut_gpu

namespace banjo::hand {
[[gnu::always_inline]] inline bool SdkOn(unsigned group) {
  int word = ::banjo::renut_gpu::g_katamari_sdk_off;
  if (word < 0) [[unlikely]] word = ::banjo::renut_gpu::KatamariSdkInit();
  return ((unsigned(word) >> group) & 1u) == 0u;
}
}  // namespace banjo::hand

namespace banjo::hand::pgr3 {
// pgr3-nx's pgr3_hand_common.h: the running form only, outside the guard (an inexact native's first test).
template <class S>
[[gnu::always_inline]] inline bool Runs() {
  return std::is_same_v<S, ::banjo::hot::Fast> && !::banjo::hot::GuardBusy();
}
}  // namespace banjo::hand::pgr3

#if defined(RENUT_KATAMARI_SDK_NATIVES)

#define PGR4_CRT_ON(k) (::banjo::hand::SdkOn(0u))
#define PGR4M_ON(k) (::banjo::hand::SdkOn(1u))
#define SDKFMT_ON(k) (::banjo::hand::SdkOn(2u))
// PGR3's names of the same switches (pgr3-nx's pgr3_sdk_natives.h).
#define PGR3_CRT_ON(k) (::banjo::hand::SdkOn(0u))
#define PGR3M_ON(k) (::banjo::hand::SdkOn(1u))
#define PGR3P_ON(k) (::banjo::hand::SdkOn(1u))

// Indirect calls of these natives go through the function table, without the per-site cache word (a static in a named
// section, which GCC refuses when inline templates and plain functions of one file both hold one).
#pragma push_macro("PGR4_CALL_VIRTUAL")
#undef PGR4_CALL_VIRTUAL
#define PGR4_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#pragma push_macro("PGR3_CALL_VIRTUAL")
#undef PGR3_CALL_VIRTUAL
#define PGR3_CALL_VIRTUAL(fn) REX_CALL_INDIRECT_FUNC(fn)
#pragma push_macro("REX_CALL_INDIRECT_FUNC_AT")
#undef REX_CALL_INDIRECT_FUNC_AT
#define REX_CALL_INDIRECT_FUNC_AT(function, site, x) REX_CALL_INDIRECT_FUNC(x)

// The natives make every store and register write their originals make, also those the generated code marks dead and a
// build may leave out: the guard compares them with the original's statements, which make them all.
#pragma push_macro("REX_DEAD_DEF")
#undef REX_DEAD_DEF
#define REX_DEAD_DEF(reg, statement) statement
#pragma push_macro("REX_DEAD_SAVE")
#undef REX_DEAD_SAVE
#define REX_DEAD_SAVE(statement) statement
#pragma push_macro("REX_DEAD_LR_SAVE")
#undef REX_DEAD_LR_SAVE
#define REX_DEAD_LR_SAVE(statement) statement
#pragma push_macro("REX_CHAIN_STORE")
#undef REX_CHAIN_STORE
#define REX_CHAIN_STORE(statement) statement

#include "cpu/hot/sdk/pgr3_sdk_crt_natives.h"  // group 0: C runtime
#include "cpu/hot/sdk/pgr3_sdk_math_natives.h"  // group 1: maths
#include "cpu/hot/sdk/pgr3_sdk_format_natives.h"  // group 2: printf and parsing
#include "cpu/hot/sdk/pgr3_sdk_audio_natives.h"  // group 3: XAudio sample loops
#include "cpu/hot/sdk/pgr3_sdk_audio_c1_natives.h"  // group 3: XAudio sample loops
#include "cpu/hot/sdk/pgr3_sdk_audio_c2_natives.h"  // group 3: XAudio sample loops
#include "cpu/hot/sdk/pgr3_sdk_audio_c3_natives.h"  // group 3: XAudio sample loops
#include "cpu/hot/sdk/pgr3_sdk_audio_g1_natives.h"  // group 4: XAudio glue
#include "cpu/hot/sdk/pgr3_sdk_audio_g2_natives.h"  // group 4: XAudio glue
#include "cpu/hot/sdk/pgr3_sdk_audio_g3_natives.h"  // group 4: XAudio glue

#pragma pop_macro("REX_CHAIN_STORE")
#pragma pop_macro("REX_DEAD_LR_SAVE")
#pragma pop_macro("REX_DEAD_SAVE")
#pragma pop_macro("REX_DEAD_DEF")
#pragma pop_macro("REX_CALL_INDIRECT_FUNC_AT")
#pragma pop_macro("PGR3_CALL_VIRTUAL")
#pragma pop_macro("PGR4_CALL_VIRTUAL")

namespace banjo::hand {
namespace n_S82435070 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(0u)) [[unlikely]] return false; return ::banjo::hand::n_82435070::Native(ctx, base, s); } }
namespace n_S8256D5A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(0u)) [[unlikely]] return false; return ::banjo::hand::n_8256D5A8::Native(ctx, base, s); } }
namespace n_S8243E6A0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(0u)) [[unlikely]] return false; return ::banjo::hand::n_8243E6A0::Native(ctx, base, s); } }
namespace n_S8243AD00 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(0u)) [[unlikely]] return false; return ::banjo::hand::n_8243AD00::Native(ctx, base, s); } }
namespace n_S824351B0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(1u)) [[unlikely]] return false; return ::banjo::hand::n_824351B0::Native(ctx, base, s); } }
namespace n_S824352E0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(1u)) [[unlikely]] return false; return ::banjo::hand::n_824352E0::Native(ctx, base, s); } }
namespace n_S824403D0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(2u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_824403D0::Native(ctx, base, s); } }
namespace n_S8247B9B0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247B9B0::Native(ctx, base, s); } }
namespace n_S8247BFF8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247BFF8::Native(ctx, base, s); } }
namespace n_S8247C210 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247C210::Native(ctx, base, s); } }
namespace n_S8247C340 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247C340::Native(ctx, base, s); } }
namespace n_S8247C498 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247C498::Native(ctx, base, s); } }
namespace n_S8247C638 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247C638::Native(ctx, base, s); } }
namespace n_S8247C828 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247C828::Native(ctx, base, s); } }
namespace n_S8247CA20 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247CA20::Native(ctx, base, s); } }
namespace n_S8247CB50 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247CB50::Native(ctx, base, s); } }
namespace n_S8247CCA8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247CCA8::Native(ctx, base, s); } }
namespace n_S8247CE48 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247CE48::Native(ctx, base, s); } }
namespace n_S8247D038 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247D038::Native(ctx, base, s); } }
namespace n_S8247D328 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247D328::Native(ctx, base, s); } }
namespace n_S8247D470 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247D470::Native(ctx, base, s); } }
namespace n_S8247D5E0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247D5E0::Native(ctx, base, s); } }
namespace n_S8247D798 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247D798::Native(ctx, base, s); } }
namespace n_S8247D9A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247D9A8::Native(ctx, base, s); } }
namespace n_S8247DF00 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247DF00::Native(ctx, base, s); } }
namespace n_S8247E0D8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247E0D8::Native(ctx, base, s); } }
namespace n_S8247E348 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247E348::Native(ctx, base, s); } }
namespace n_S8247E6E8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247E6E8::Native(ctx, base, s); } }
namespace n_S8247EBD0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247EBD0::Native(ctx, base, s); } }
namespace n_S8247F128 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247F128::Native(ctx, base, s); } }
namespace n_S8247F300 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247F300::Native(ctx, base, s); } }
namespace n_S8247F578 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247F578::Native(ctx, base, s); } }
namespace n_S8247F928 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247F928::Native(ctx, base, s); } }
namespace n_S824752D8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_824752D8::Native(ctx, base, s); } }
namespace n_S82475558 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82475558::Native(ctx, base, s); } }
namespace n_S82475858 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82475858::Native(ctx, base, s); } }
namespace n_S82475F78 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82475F78::Native(ctx, base, s); } }
namespace n_S82476400 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82476400::Native(ctx, base, s); } }
namespace n_S82476A38 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82476A38::Native(ctx, base, s); } }
namespace n_S824779A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_824779A8::Native(ctx, base, s); } }
namespace n_S82477D20 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82477D20::Native(ctx, base, s); } }
namespace n_S824781B0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_824781B0::Native(ctx, base, s); } }
namespace n_S824772A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_824772A8::Native(ctx, base, s); } }
namespace n_S82478F78 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82478F78::Native(ctx, base, s); } }
namespace n_S82479368 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82479368::Native(ctx, base, s); } }
namespace n_S824798D8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_824798D8::Native(ctx, base, s); } }
namespace n_S824787A0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_824787A0::Native(ctx, base, s); } }
namespace n_S8247A7C8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247A7C8::Native(ctx, base, s); } }
namespace n_S8247AC08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247AC08::Native(ctx, base, s); } }
namespace n_S8247B1F0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8247B1F0::Native(ctx, base, s); } }
namespace n_S82479FF0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82479FF0::Native(ctx, base, s); } }
namespace n_S824808B8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_824808B8::Native(ctx, base, s); } }
namespace n_S82480A98 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82480A98::Native(ctx, base, s); } }
namespace n_S82480CC8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82480CC8::Native(ctx, base, s); } }
namespace n_S82481010 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82481010::Native(ctx, base, s); } }
namespace n_S82481248 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82481248::Native(ctx, base, s); } }
namespace n_S82481498 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82481498::Native(ctx, base, s); } }
namespace n_S82481818 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82481818::Native(ctx, base, s); } }
namespace n_S82481B08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82481B08::Native(ctx, base, s); } }
namespace n_S82481D90 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82481D90::Native(ctx, base, s); } }
namespace n_S82482058 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82482058::Native(ctx, base, s); } }
namespace n_S82442C10 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82442C10::Native(ctx, base, s); } }
namespace n_S82570F10 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(3u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82570F10::Native<C>(ctx, base, s); } }
namespace n_S824657D0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_824657D0::Native(ctx, base, s); } }
namespace n_S824655A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_824655A8::Native(ctx, base, s); } }
namespace n_S82468FE8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82468FE8::Native(ctx, base, s); } }
namespace n_S82465590 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82465590::Native(ctx, base, s); } }
namespace n_S82464190 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82464190::Native(ctx, base, s); } }
namespace n_S824642D8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_824642D8::Native(ctx, base, s); } }
namespace n_S824642E8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_824642E8::Native(ctx, base, s); } }
namespace n_S82469F08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82469F08::Native(ctx, base, s); } }
namespace n_S82469F30 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82469F30::Native(ctx, base, s); } }
namespace n_S82464290 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82464290::Native(ctx, base, s); } }
namespace n_S824656C0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_824656C0::Native(ctx, base, s); } }
namespace n_S82468D40 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82468D40::Native(ctx, base, s); } }
namespace n_S82471A48 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471A48::Native(ctx, base, s); } }
namespace n_S82469C00 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82469C00::Native(ctx, base, s); } }
namespace n_S82471C30 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471C30::Native(ctx, base, s); } }
namespace n_S82471C98 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471C98::Native(ctx, base, s); } }
namespace n_S82471D00 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471D00::Native(ctx, base, s); } }
namespace n_S82471D68 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471D68::Native(ctx, base, s); } }
namespace n_S82471DD0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471DD0::Native(ctx, base, s); } }
namespace n_S82471E38 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471E38::Native(ctx, base, s); } }
namespace n_S82471EA0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471EA0::Native(ctx, base, s); } }
namespace n_S8246A210 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246A210::Native<C>(ctx, base, s); } }
namespace n_S8225C6A8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8225C6A8::Native<C>(ctx, base, s); } }
namespace n_S82469EE8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82469EE8::Native<C>(ctx, base, s); } }
namespace n_S8246FD88 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246FD88::Native<C>(ctx, base, s); } }
namespace n_S82465508 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82465508::Native<C>(ctx, base, s); } }
namespace n_S82468F50 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82468F50::Native<C>(ctx, base, s); } }
namespace n_S82463F20 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82463F20::Native<C>(ctx, base, s); } }
namespace n_S82463FE8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82463FE8::Native<C>(ctx, base, s); } }
namespace n_S82464318 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82464318::Native<C>(ctx, base, s); } }
namespace n_S82464110 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82464110::Native<C>(ctx, base, s); } }
namespace n_S8246A078 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8246A078::Native<C>(ctx, base, s); } }
namespace n_S8246AB18 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246AB18::Native(ctx, base, s); } }
namespace n_S8246AC08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246AC08::Native(ctx, base, s); } }
namespace n_S8246FE08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246FE08::Native(ctx, base, s); } }
namespace n_S82470158 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82470158::Native(ctx, base, s); } }
namespace n_S82470470 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82470470::Native(ctx, base, s); } }
namespace n_S82471560 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82471560::Native(ctx, base, s); } }
namespace n_S82484938 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82484938::Native(ctx, base, s); } }
namespace n_S8246A310 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8246A310::Native<C>(ctx, base, s); } }
namespace n_S8246A368 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246A368::Native<C>(ctx, base, s); } }
namespace n_S82473E80 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82473E80::Native<C>(ctx, base, s); } }
namespace n_S8246CC70 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8246CC70::Native<C>(ctx, base, s); } }
namespace n_S8246E608 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8246E608::Native<C>(ctx, base, s); } }
namespace n_S8246A4F0 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246A4F0::Native<C>(ctx, base, s); } }
namespace n_S82470788 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82470788::Native<C>(ctx, base, s); } }
namespace n_S8246CB88 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246CB88::Native(ctx, base, s); } }
namespace n_S8246AB28 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246AB28::Native(ctx, base, s); } }
namespace n_S8246CBC0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246CBC0::Native(ctx, base, s); } }
namespace n_S8246CBE0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_8246CBE0::Native(ctx, base, s); } }
namespace n_S8246ABF8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246ABF8::Native(ctx, base, s); } }
namespace n_S82470AE0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82470AE0::Native(ctx, base, s); } }
namespace n_S8246FDA8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246FDA8::Native<C>(ctx, base, s); } }
namespace n_S8246FDC8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_8246FDC8::Native<C>(ctx, base, s); } }
namespace n_S82482B90 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82482B90::Native(ctx, base, s); } }
namespace n_S82483D38 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_82483D38::Native(ctx, base, s); } }
namespace n_S82444108 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82444108::Native<C>(ctx, base, s); } }
namespace n_S82443868 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u) || !pgr3::Runs<S>()) [[unlikely]] return false; return ::banjo::hand::n_82443868::Native<C>(ctx, base, s); } }
namespace n_S824434A0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext& __restrict ctx, uint8_t* base, S& s) { if (!SdkOn(4u)) [[unlikely]] return false; return ::banjo::hand::n_824434A0::Native(ctx, base, s); } }
}  // namespace banjo::hand

#else  // RENUT_KATAMARI_SDK_NATIVES off: the wrappers decline, the recompiled originals run

namespace banjo::hand {
namespace n_S82435070 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8256D5A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8243E6A0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8243AD00 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824351B0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824352E0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824403D0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247B9B0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247BFF8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247C210 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247C340 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247C498 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247C638 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247C828 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247CA20 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247CB50 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247CCA8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247CE48 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247D038 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247D328 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247D470 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247D5E0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247D798 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247D9A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247DF00 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247E0D8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247E348 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247E6E8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247EBD0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247F128 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247F300 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247F578 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247F928 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824752D8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82475558 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82475858 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82475F78 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82476400 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82476A38 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824779A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82477D20 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824781B0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824772A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82478F78 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82479368 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824798D8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824787A0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247A7C8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247AC08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8247B1F0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82479FF0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824808B8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82480A98 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82480CC8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82481010 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82481248 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82481498 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82481818 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82481B08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82481D90 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82482058 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82442C10 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82570F10 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824657D0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824655A8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82468FE8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82465590 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82464190 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824642D8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824642E8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82469F08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82469F30 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82464290 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824656C0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82468D40 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471A48 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82469C00 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471C30 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471C98 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471D00 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471D68 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471DD0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471E38 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471EA0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246A210 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8225C6A8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82469EE8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246FD88 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82465508 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82468F50 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82463F20 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82463FE8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82464318 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82464110 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246A078 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246AB18 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246AC08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246FE08 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82470158 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82470470 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82471560 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82484938 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246A310 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246A368 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82473E80 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246CC70 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246E608 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246A4F0 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82470788 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246CB88 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246AB28 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246CBC0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246CBE0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246ABF8 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82470AE0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246FDA8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S8246FDC8 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82482B90 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82483D38 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82444108 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S82443868 { template <class C, class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
namespace n_S824434A0 { template <class S> [[gnu::always_inline]] inline bool Native(PPCContext&, uint8_t*, S&) { return false; } }
}  // namespace banjo::hand

#endif
