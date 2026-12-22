// fc4-nx (2026-12-22): the port's options as rows of Far Cry 4's own options screen (CFCXOptionsUI).
//
// The game builds each page of that screen with one function (its vtable at 820A1198): sub_82FF96D0 the Video page,
// sub_82FF86D0 the Controls page. A page is a list of rows; sub_82E62A28(name, description, id, current, choices,
// enabled) adds one with choices. A changed row comes back, by the page it is on, as (this, id, value, profile):
// sub_82FD24D0 for Video, sub_82FCF6D0 for Controls. The game's ids end at 99; ours start at kFirstId, and never reach
// the game's code. Every option takes effect at once and is written to the player's file.
#include "fc4_options.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/system/xmemory.h>

#include "game_menu.h"

REXCVAR_DEFINE_BOOL(fc4_small_shadows, true, "FC4/Graphics",
                    "Small objects cast sun shadows, as in the game. false: objects that would cover less than 8 % of a "
                    "shadow map (the game's limit is 2 %) cast none: a third fewer shadow draws, about 4 % more frames");

REXCVAR_DEFINE_INT32(fc4_boost, 0, "FC4/Switch",
                     "Higher clocks held through sys-clk while the game runs: 0 none (the system's, or sys-clk's own "
                     "profile), 1 CPU 1428 / GPU 614 / memory 1600, 2 CPU 1785 / GPU 768 / memory 1600. The "
                     "fc4_clock_* keys, where set, come first. Applied at once")
    .range(0, 2);
REXCVAR_DECLARE(int32_t, fc4_clock_cpu_mhz);  // fc4_switch_settings.cpp
REXCVAR_DECLARE(int32_t, fc4_clock_gpu_mhz);
REXCVAR_DECLARE(int32_t, fc4_clock_mem_mhz);
#if REX_PLATFORM_SWITCH
extern "C" void RexSwitchClocksForce(unsigned cpu_mhz, unsigned gpu_mhz, unsigned mem_mhz);  // switch_sysclk.cpp
#endif

void BlurSetFrameCapLive(int fps);  // katamari_keys.cpp
namespace renut::gpu {
bool ConsoleDocked();
}

namespace fc4 {
namespace {

constexpr uint32_t kFirstId = 900;

std::string KeyOf(const Option& o) {
  std::string key = o.key;
  if (key.back() == '_')
    key += renut::gpu::ConsoleDocked() ? "docked" : "handheld";
  return key;
}

int Current(const Option& o) {
  const std::string now = rex::cvar::GetFlagByName(KeyOf(o));
  for (size_t i = 0; i < o.choices.size(); ++i)
    if (now == o.choices[i].raw)
      return int(i);
  return o.default_choice;
}

void Choose(const Option& o, uint32_t value) {
  if (value >= o.choices.size() || int(value) == Current(o))
    return;
  const std::string key = KeyOf(o), raw = o.choices[value].raw;
  if (!rex::cvar::SetFlagByName(key, raw)) {
    REXLOG_WARN("options: {} = {} not taken", key, raw);
    return;
  }
  if (key == "frame_cap")  // the limiter reads its key at start only
    BlurSetFrameCapLive(raw == "Off" ? 0 : std::atoi(raw.c_str()));
  ApplyClocks();
  const bool saved = blur::SaveSetting(key, o.text ? "\"" + raw + "\"" : raw);
  REXLOG_INFO("options: {} = {}{}", key, raw, saved ? "" : " (not saved)");
}

bool Changed(OptionPage page, uint32_t id, uint32_t value) {
  if (id < kFirstId)
    return false;
  const size_t i = id - kFirstId;
  if (i < Options().size() && Options()[i].page == page)
    Choose(Options()[i], value);
  return true;
}

}  // namespace

void ApplyClocks() {
#if REX_PLATFORM_SWITCH
  static constexpr int32_t kBoost[3][3] = {{0, 0, 0}, {1428, 614, 1600}, {1785, 768, 1600}};
  static int32_t held[3] = {0, 0, 0};
  const int32_t* boost = kBoost[std::clamp(int(REXCVAR_GET(fc4_boost)), 0, 2)];
  const int32_t keys[3] = {REXCVAR_GET(fc4_clock_cpu_mhz), REXCVAR_GET(fc4_clock_gpu_mhz),
                           REXCVAR_GET(fc4_clock_mem_mhz)};
  int32_t want[3];
  for (int i = 0; i < 3; ++i)
    want[i] = keys[i] ? keys[i] : boost[i];
  if (std::memcmp(want, held, sizeof(want)) == 0)
    return;
  std::memcpy(held, want, sizeof(held));
  RexSwitchClocksForce(unsigned(want[0]), unsigned(want[1]), unsigned(want[2]));
#endif
}

const std::vector<Option>& Options() {
  static const std::vector<OptionChoice> on_off = {{"OFF", "false"}, {"ON", "true"}};
  static const std::vector<Option> options = {
      {OptionPage::kVideo, "banjo_renut_render_height_", "3D Resolution",
       "Lower is lighter on the GPU. Menus and text stay sharp. Handheld and docked are kept apart.",
       {{"540P", "540"}, {"576P", "576"}, {"612P", "612"}, {"648P", "648"}, {"684P", "684"}, {"720P", "720"}}, 5},
      {OptionPage::kVideo, "banjo_renut_upscale_filter", "Upscaling",
       "How a 3D resolution below 720p is brought to the screen. FSR keeps edges sharper.",
       {{"BILINEAR", "0"}, {"BICUBIC", "1"}, {"FSR", "2"}, {"FSR SHARP", "3"}}, 2},
      {OptionPage::kVideo, "banjo_renut_smaa", "Anti-aliasing (SMAA)", "Smooths jagged edges. Costs a little GPU time.", on_off, 0},
      {OptionPage::kVideo, "fc4_small_shadows", "Small Object Shadows",
       "Off: very small objects cast no shadow, for a slightly higher frame rate.", on_off, 1},
      {OptionPage::kVideo, "fc4_boost", "Clock Boost",
       "Runs the console faster while the game is open. Needs sys-clk, switched on. Uses more battery and gets warmer.",
       {{"OFF", "0"}, {"MEDIUM", "1"}, {"HIGH", "2"}}, 0},
      {OptionPage::kVideo, "frame_cap", "Frame Rate Limit", "30 gives an even pace where the game runs faster.",
       {{"OFF", "Off"}, {"30 FPS", "30"}}, 0, true},
      {OptionPage::kVideo, "banjo_show_fps", "FPS Counter", "Shows the frame rate in the corner.", on_off, 0},
      {OptionPage::kControls, "input_swap_ab", "Swap A and B", "Exchanges the A and B buttons.", on_off, 0},
      {OptionPage::kControls, "input_swap_xy", "Swap X and Y", "Exchanges the X and Y buttons.", on_off, 0},
      {OptionPage::kControls, "input_gyro_aim", "Gyro Aim",
       "Move the console or controller to look around: only while aiming, or always.",
       {{"OFF", "0"}, {"AIMING", "1"}, {"ALWAYS", "2"}}, 0},
      {OptionPage::kControls, "input_gyro_sensitivity", "Gyro Sensitivity", "How far the view turns for a movement.",
       {{"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"5", "5"}, {"6", "6"}, {"7", "7"}, {"8", "8"}, {"9", "9"},
        {"10", "10"}}, 4},
      {OptionPage::kControls, "input_stick_deadzone", "Stick Dead Zone", "Raise it if a stick drifts.",
       {{"DEFAULT", "0"}, {"5 %", "5"}, {"10 %", "10"}, {"15 %", "15"}, {"20 %", "20"}}, 0},
  };
  return options;
}

void InstallMenuRows() {
  blur::SetGameMenuRows([](std::vector<blur::GameMenuDialog::Setting>& rows, int, const std::string&) {
    // Nothing of this game to set: it draws to no multisampled target.
    std::erase_if(rows, [](const auto& row) { return row.key.rfind("msaa_level", 0) == 0; });
    for (const Option& o : Options()) {
      if (std::strchr(o.key, '\0')[-1] == '_')
        continue;  // the overlay has a row for each mode
      blur::GameMenuDialog::Setting row;
      row.label = o.name;
      row.key = o.key;
      row.help = o.help;
      for (const OptionChoice& c : o.choices)
        row.choices.push_back({c.label, c.raw, o.text ? "\"" + std::string(c.raw) + "\"" : std::string(c.raw)});
      row.default_choice = o.default_choice;
      row.always_in_file = true;
      bool there = false;
      for (const auto& have : rows)
        there |= have.key == row.key;
      if (!there)
        rows.push_back(std::move(row));
    }
  });
}

}  // namespace fc4

REX_EXTERN(__imp__sub_82FF96D0);  // the Video page
REX_EXTERN(__imp__sub_82FF86D0);  // the Controls page
REX_EXTERN(__imp__sub_82FD24D0);  // a Video row changed
REX_EXTERN(__imp__sub_82FCF6D0);  // a Controls row changed
REX_EXTERN(__imp__sub_828EB408);  // the renderer's frame
REX_EXTERN(sub_82446E00);         // wstring(this, const wchar_t*)
REX_EXTERN(sub_8242EB68);         // string: let go
REX_EXTERN(sub_825746D0);         // vector<wstring>::push_back(this, string&)
REX_EXTERN(sub_829A01F0);         // vector<wstring>(this, vector<wstring>&)
REX_EXTERN(sub_8255F9D8);         // vector<wstring>: destroyed
REX_EXTERN(sub_82E62A28);         // a row with choices

namespace {

// Calls into the game from a hook, on a copy of its registers and a stack frame of our own below its frame.
struct GuestCall {
  PPCContext c;
  uint8_t* base;
  static constexpr uint32_t kMaxText = 255, kFrame = 0x400, kName = 0x80, kHelp = 0x84, kList = 0x88, kCopy = 0x90, kItem = 0x98,
                            kText = 0x100;

  GuestCall(const PPCContext& ctx, uint8_t* guest) : c(ctx), base(guest) { c.r1.u64 = c.r1.u32 - kFrame; }
  uint32_t At(uint32_t offset) const { return c.r1.u32 + offset; }
  uint32_t* Word(uint32_t offset) { return rex::memory::GuestPtr<uint32_t*>(base, At(offset)); }

  void MakeString(uint32_t offset, const char* text) {
    uint16_t* out = rex::memory::GuestPtr<uint16_t*>(base, At(kText));  // the game's texts are UTF-16
    size_t n = 0;
    for (; text[n] && n < kMaxText; ++n)
      out[n] = __builtin_bswap16(uint16_t(uint8_t(text[n])));
    out[n] = 0;
    *Word(offset) = 0;
    c.r3.u64 = At(offset);
    c.r4.u64 = At(kText);
    sub_82446E00(c, base);
  }

  void AddRow(uint32_t id, const fc4::Option& o) {
    Word(kList)[0] = Word(kList)[1] = 0;
    for (const auto& choice : o.choices) {
      MakeString(kItem, choice.label);
      c.r3.u64 = At(kList);
      c.r4.u64 = At(kItem);
      sub_825746D0(c, base);
      if (*Word(kItem)) {
        c.r3.u64 = c.r4.u64 = At(kItem);
        sub_8242EB68(c, base);
      }
    }
    MakeString(kName, o.name);
    MakeString(kHelp, o.help);
    c.r3.u64 = At(kCopy);
    c.r4.u64 = At(kList);
    sub_829A01F0(c, base);
    // The callee lets go of the two texts and of the copy of the list.
    c.r3.u64 = At(kName);
    c.r4.u64 = At(kHelp);
    c.r5.u64 = id;
    c.r6.u64 = uint32_t(fc4::Current(o));
    c.r7.u64 = At(kCopy);
    c.r8.u64 = 1;
    sub_82E62A28(c, base);
    c.r3.u64 = At(kList);
    sub_8255F9D8(c, base);
  }
};

void AddRows(const PPCContext& ctx, uint8_t* base, fc4::OptionPage page) {
  GuestCall call(ctx, base);
  for (size_t i = 0; i < fc4::Options().size(); ++i)
    if (fc4::Options()[i].page == page)
      call.AddRow(fc4::kFirstId + uint32_t(i), fc4::Options()[i]);
}

}  // namespace

REX_HOOK_RAW(sub_82FF96D0) {
  __imp__sub_82FF96D0(ctx, base);
  AddRows(ctx, base, fc4::OptionPage::kVideo);
}

REX_HOOK_RAW(sub_82FF86D0) {
  __imp__sub_82FF86D0(ctx, base);
  AddRows(ctx, base, fc4::OptionPage::kControls);
}

REX_HOOK_RAW(sub_82FD24D0) {
  if (!fc4::Changed(fc4::OptionPage::kVideo, ctx.r4.u32, ctx.r5.u32))
    __imp__sub_82FD24D0(ctx, base);
}

REX_HOOK_RAW(sub_82FCF6D0) {
  if (!fc4::Changed(fc4::OptionPage::kControls, ctx.r4.u32, ctx.r5.u32))
    __imp__sub_82FCF6D0(ctx, base);
}

// [renderer + 16]: its own copy of the render config; + 1776 the "Shadow" part, + 0x54 MinProjectedRatio (0.02).
REX_HOOK_RAW(sub_828EB408) {
  fc4::ApplyClocks();
  static bool small_shadows = true;
  if (const bool want = REXCVAR_GET(fc4_small_shadows); want != small_shadows) {
    if (const uint32_t config = __builtin_bswap32(*rex::memory::GuestPtr<uint32_t*>(base, ctx.r3.u32 + 16))) {
      const float ratio = want ? 0.02f : 0.08f;
      uint32_t bits;
      std::memcpy(&bits, &ratio, sizeof(bits));
      *rex::memory::GuestPtr<uint32_t*>(base, config + 1776 + 0x54) = __builtin_bswap32(bits);
      small_shadows = want;
    }
  }
  __imp__sub_828EB408(ctx, base);
}
