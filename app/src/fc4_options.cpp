// fc4-nx (2026-12-22): the port's options as a page of Far Cry 4's own menu, behind a tile of their own.
//
// The pause menu and the title's Game Profile are pages of tiles read from the game's data; sub_82D3A960(page, type)
// copies one before it is shown. Our tile is added to that copy, after Save & Quit (pause) or Credits (title). It is a
// tile of the type the map editor uses for its user options (69), which opens the options screen (CFCXOptionsUI) on a
// page neither menu uses: sub_82FECC98 builds it, sub_82FCB5E8(this, id, value, profile) gets its changes. In the map
// editor both stay the game's own. A row is made by sub_82E62A28(name, description, id, current, choices, enabled).
// Every option takes effect when the page is left and is written to the player's file.
#include "fc4_options.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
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

REXCVAR_DEFINE_INT32(fc4_fov, 100, "FC4/Graphics",
                     "The camera's field of view in percent of the game's own (its FOVScaleFactor). Wider shows more, so "
                     "it draws more. Applied at once")
    .range(80, 140);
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

REXCVAR_DEFINE_BOOL(fc4_open_borders, false, "FC4/Game",
                    "The areas the story has not opened yet can be entered: the game's 'Going out of bounds' does nothing. "
                    "A teleport switches it on: in such an area the game would fade to black and never come back");

REXCVAR_DEFINE_BOOL(fc4_uplay_rewards, true, "FC4/Game",
                    "The rewards for Uplay Units, which players earned by playing (Ubisoft's server had to say so), are open: "
                    "the A.J.M. 9 pistol, the painted elephants, the multiplayer skill Fast Learner, and the three outside "
                    "the game (C215 painting, theme, MP3). Paid content stays as it is");
REXCVAR_DEFINE_BOOL(fc4_diag_locked, false, "FC4/Debug",
                    "The game's list of locked content, with what is open, in the log each time it changes");

REXCVAR_DEFINE_BOOL(fc4_debug_menu, false, "FC4/Debug",
                    "The port's settings page in the game's menu also has its debug rows. Pressing both sticks in five times "
                    "in a row, quickly, switches it on; its own row switches it off");

void BlurSetFrameCapLive(int fps);  // katamari_keys.cpp
namespace banjo::renut_gpu {  // banjo_renut_tuning.cpp
bool CaptureWanted();
void RequestCapture();
}
namespace renut::gpu {
bool ConsoleDocked();
}

namespace fc4 {
namespace {

constexpr uint32_t kFirstId = 900;         // our rows' ids; the game's end at 99
constexpr const char* kTileName = "FAR CRY 4 NX";

// Where the teleport rows go: the game's own markers of its map (their place, their name).
struct Place {
  const char* name;
  float x, y, z;
};
constexpr Place kPlaces[] = {
    {"BAGHADUR", -3160.3f, 868.1f, 326.8f},
    {"BANAPUR VILLAGE", -2970.8f, -869.3f, 274.0f},
    {"BARNALI'S TEXTILES", -659.4f, 1744.8f, 311.0f},
    {"BHIRABATA OUTPOST", 214.4f, 2983.5f, 645.1f},
    {"BORDER OBSERVATION POST", 2984.0f, 1525.7f, 416.1f},
    {"GHALE HOMESTEAD", 92.5f, 654.1f, 374.8f},
    {"KEO GOLD STORAGE", -739.0f, 3040.7f, 414.6f},
    {"KEO LOGGING CAMP", -913.2f, 2463.2f, 447.7f},
    {"KEO PRADHANA MINE", 1803.0f, 1120.8f, 462.8f},
    {"KHETA MANOR", -655.3f, -594.7f, 340.5f},
    {"KHILANA BAZAAR", -2134.6f, -863.6f, 191.1f},
    {"KYRA TEA TERRACES", -1184.4f, -1838.0f, 236.7f},
    {"KYRA TEA WEIGH STATION", -1673.0f, -1330.7f, 181.4f},
    {"KYRAT INTL. AIRPORT", -2387.0f, 936.7f, 400.0f},
    {"LHUMTSE BARRACKS", 2708.6f, 932.4f, 344.5f},
    {"NAMBOCHE MONASTERY", 2915.5f, 2138.6f, 549.9f},
    {"OPEN HEARTS CLINIC", -1256.1f, 1619.5f, 311.5f},
    {"POKHARI GHARA", 403.8f, 2354.0f, 465.5f},
    {"PRANIJAGAT SCHOOL", -1621.4f, 1136.3f, 237.8f},
    {"RAJGAD GULAG", 2991.7f, 2753.3f, 534.0f},
    {"RATU GADHI", 498.4f, 920.0f, 413.5f},
    {"ROCHAN BRICK CO. SHIPPING", -1183.0f, -84.8f, 220.2f},
    {"ROCHAN BRICK CO. STORAGE", -717.1f, 308.2f, 216.7f},
    {"ROYAL GUARD KENNELS", 921.6f, 1958.1f, 511.6f},
    {"ROYAL RAKSI BREWERY", 413.2f, 223.5f, 376.0f},
    {"SAHI JILE CHECKPOINT", 1568.5f, 2518.1f, 380.4f},
    {"SEVEN TREASURES ASHRAM", -804.9f, -1242.7f, 379.5f},
    {"SHANATH", -676.9f, 983.4f, 262.2f},
    {"SHANATH BREEDERS", -1322.5f, 616.3f, 182.6f},
    {"SHANATH TRAINING GROUND", -2570.2f, 306.3f, 341.7f},
    {"SHIKHARPUR", 1631.8f, 1866.2f, 553.1f},
    {"TIRTHA", -122.3f, -1431.9f, 410.3f},
    {"UTKARSH", -250.4f, 2482.1f, 527.8f},
    {"VARSHAKOT", -11.6f, -810.4f, 443.3f},
};
constexpr Place kTowers[] = {  // each named after the nearest place of the list above
    {"BARNALI'S TEXTILES", -358.4f, 1703.9f, 432.5f},
    {"BHIRABATA OUTPOST", 469.7f, 2720.4f, 595.1f},
    {"BORDER OBSERVATION POST", 2655.9f, 1748.3f, 578.7f},
    {"KEO LOGGING CAMP", -609.9f, 2657.3f, 516.8f},
    {"KEO PRADHANA MINE", 1577.2f, 1302.7f, 534.5f},
    {"KHETA MANOR", -602.2f, -224.2f, 421.2f},
    {"KHILANA BAZAAR", -2400.7f, -679.1f, 325.6f},
    {"KHILANA BAZAAR 2", -1809.9f, -363.0f, 272.5f},
    {"KYRA TEA WEIGH STATION", -1256.4f, -1265.5f, 352.2f},
    {"NAMBOCHE MONASTERY", 2544.1f, 2483.9f, 598.4f},
    {"PRANIJAGAT SCHOOL", -1562.6f, 1441.9f, 376.5f},
    {"RATU GADHI", 549.4f, 1240.4f, 465.8f},
    {"ROCHAN BRICK CO. STORAGE", -417.7f, 548.6f, 346.4f},
    {"SAHI JILE CHECKPOINT", 1436.0f, 2928.1f, 531.7f},
    {"SHANATH BREEDERS", -1702.4f, 684.9f, 325.4f},
    {"SHANATH TRAINING GROUND", -2806.1f, 626.9f, 438.2f},
    {"TIRTHA", -435.6f, -1826.6f, 545.0f},
};
bool g_pause_page = false;  // the page of tiles shown last is the pause menu's

template <size_t N>
std::vector<OptionChoice> PlaceChoices(const Place (&places)[N]) {
  std::vector<OptionChoice> choices = {{"STAY HERE", ""}};
  for (const Place& p : places)
    choices.push_back({p.name, ""});
  return choices;
}

bool IsCredit(const Option& o) { return !*o.key; }
bool Shown(const Option& o) { return (!o.debug || REXCVAR_GET(fc4_debug_menu)) && (!o.action || g_pause_page); }

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
std::atomic<const char*> g_note{nullptr};
std::atomic<int64_t> g_note_until{0};

// "10" and "10.0" are the same number.
bool SameValue(const std::string& a, const char* b) {
  if (a == b)
    return true;
  char *end_a = nullptr, *end_b = nullptr;
  const double x = std::strtod(a.c_str(), &end_a), y = std::strtod(b, &end_b);
  return !a.empty() && *b && !*end_a && !*end_b && x == y;
}

std::string KeyOf(const Option& o) {
  std::string key = o.key;
  if (key.back() == '_')
    key += renut::gpu::ConsoleDocked() ? "docked" : "handheld";
  return key;
}

int Current(const Option& o) {
  if (IsCredit(o) || o.action)
    return 0;
  const std::string now = rex::cvar::GetFlagByName(KeyOf(o));
  for (size_t i = 0; i < o.choices.size(); ++i)
    if (SameValue(now, o.choices[i].raw))
      return int(i);
  return o.default_choice;
}

void Choose(const Option& o, uint32_t value) {
  if (IsCredit(o) || o.action || value >= o.choices.size() || int(value) == Current(o))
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

bool Changed(uint32_t id, uint32_t value) {
  if (id < kFirstId)
    return false;
  if (const size_t i = id - kFirstId; i < Options().size())
    Choose(Options()[i], value);
  return true;
}

// The place a row's value sends the player to, or null.
const Place* PlaceOf(uint32_t id, uint32_t value) {
  const size_t i = id - kFirstId;
  if (id < kFirstId || i >= Options().size() || !Options()[i].action || !value || value >= Options()[i].choices.size())
    return nullptr;
  return std::string_view(Options()[i].key) == "teleport_tower" ? &kTowers[value - 1] : &kPlaces[value - 1];
}

}  // namespace

void Note(const char* text) {
  g_note_until.store(NowMs() + 4000, std::memory_order_relaxed);
  g_note.store(text, std::memory_order_release);
}

const char* NoteNow() {
  const char* text = g_note.load(std::memory_order_acquire);
  return text && NowMs() < g_note_until.load(std::memory_order_relaxed) ? text : nullptr;
}

void SticksPressed() {
  if (REXCVAR_GET(fc4_debug_menu)) {
    if (banjo::renut_gpu::CaptureWanted()) {
      banjo::renut_gpu::RequestCapture();
      Note("Frame capture: two frames written to fc4.log");
    }
    return;
  }
  static int64_t first = 0;
  static int presses = 0;
  const int64_t now = NowMs();
  if (now - first > 4000) {
    first = now;
    presses = 0;
  }
  if (++presses < 5)
    return;
  presses = 0;
  if (rex::cvar::SetFlagByName("fc4_debug_menu", "true")) {
    blur::SaveSetting("fc4_debug_menu", "true");
    REXLOG_WARN("options: the debug settings are shown (both sticks pressed five times)");
    Note("Debug settings unlocked: pause menu, FAR CRY 4 NX, at the end of the page");
  }
}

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
  static const std::vector<OptionChoice> sensitivity = {
      {"1", "1"},   {"2", "2"},   {"3", "3"},   {"4", "4"},   {"5", "5"},   {"6", "6"},   {"7", "7"},
      {"8", "8"},   {"9", "9"},   {"10", "10"}, {"11", "11"}, {"12", "12"}, {"14", "14"}, {"16", "16"},
      {"18", "18"}, {"20", "20"}, {"25", "25"}, {"30", "30"}};
  static const std::vector<Option> options = {
      {"banjo_renut_render_height_", "3D Resolution",
       "Lower is lighter on the GPU. Menus and text stay sharp. Handheld and docked are kept apart.",
       {{"540P", "540"}, {"576P", "576"}, {"612P", "612"}, {"648P", "648"}, {"684P", "684"}, {"720P", "720"}}, 5},
      {"banjo_renut_upscale_filter", "Upscaling",
       "How a 3D resolution below 720p is brought to the screen. FSR keeps edges sharper.",
       {{"BILINEAR", "0"}, {"BICUBIC", "1"}, {"FSR", "2"}, {"FSR SHARP", "3"}}, 2},
      {"fc4_fov", "Field of View", "A wider view shows more around you and costs some frame rate.",
       {{"DEFAULT", "100"}, {"+10 %", "110"}, {"+20 %", "120"}, {"+30 %", "130"}}, 0},
      {"banjo_renut_smaa", "Anti-aliasing (SMAA)", "Smooths jagged edges. Costs a little GPU time.", on_off, 0},
      {"fc4_small_shadows", "Small Object Shadows",
       "Off: very small objects cast no shadow, for a slightly higher frame rate.", on_off, 1},
      {"fc4_boost", "Clock Boost",
       "Runs the console faster while the game is open. Needs sys-clk, switched on. Uses more battery and gets warmer.",
       {{"OFF", "0"}, {"MEDIUM", "1"}, {"HIGH", "2"}}, 0},
      {"frame_cap", "Frame Rate Limit", "30 gives an even pace where the game runs faster.",
       {{"OFF", "Off"}, {"30 FPS", "30"}}, 0, true},
      {"banjo_show_fps", "FPS Counter", "Shows the frame rate in the corner.", on_off, 0},
      {"input_swap_ab", "Swap A and B", "Exchanges the A and B buttons.", on_off, 0},
      {"input_swap_xy", "Swap X and Y", "Exchanges the X and Y buttons.", on_off, 0},
      {"input_gyro_aim", "Gyro Aim",
       "Move the console or controller to look around: only while aiming, or always.",
       {{"OFF", "0"}, {"AIMING", "1"}, {"ALWAYS", "2"}}, 0},
      {"input_gyro_sensitivity_aim", "Gyro Sensitivity (Aiming)",
       "How far the view turns for a movement while aiming. The game itself turns slower then.", sensitivity, 11},
      {"input_gyro_sensitivity", "Gyro Sensitivity (Looking)",
       "How far the view turns for a movement when not aiming.", sensitivity, 4},
      {"input_stick_deadzone", "Stick Dead Zone", "Raise it if a stick drifts.",
       {{"DEFAULT", "0"}, {"5 %", "5"}, {"10 %", "10"}, {"15 %", "15"}, {"20 %", "20"}}, 0},
      // Before the teleports: leaving the page sends every row's value in this order, and a teleport opens the borders.
      {"fc4_open_borders", "Map Borders",
       "Open: areas the story has not reached yet can be entered. Teleporting opens the borders by itself.",
       {{"AS IN STORY", "false"}, {"OPEN", "true"}}, 0},
      {"teleport_place", "Teleport: Places",
       "Takes you to an outpost, village or safehouse when you leave this page. Best used while roaming freely: during a "
       "mission it can break the mission.", PlaceChoices(kPlaces), 0, false, false, true},
      {"teleport_tower", "Teleport: Bell Towers",
       "Takes you to the bell tower near that place when you leave this page. Best used while roaming freely.",
       PlaceChoices(kTowers), 0, false, false, true},
      {"", "Port By",  // (two names: the screen shows no list of one)
       "Far Cry 4 NX, the Nintendo Switch port, by Steammaker212 (Discord: Steam_DuB). Built on reNut Ultimate by "
       "ChanseyIsTheBest, reNut's renderer by masterspike52 and ReXGlue by Tom Clay.",
       {{"Steam_DuB", ""}, {"Steammaker212", ""}}, 0},
      // The debug settings (fc4_debug_menu). What they write goes to fc4.log beside the NRO.
      {"fc4_debug_menu", "Debug: These Settings", "Off: hides the debug settings again the next time this page opens.",
       on_off, 0, false, true},
      {"log_level", "Debug: Log", "What fc4.log beside the port holds. Detailed is needed for the GPU profile.",
       {{"NORMAL", "warn"}, {"DETAILED", "info"}}, 0, true, true},
      {"fc4_diag_capture", "Debug: Frame Capture",
       "On: pressing both sticks in writes every draw of the next two frames to fc4.log, with its lights and values. "
       "The game stops for a moment.", on_off, 0, false, true},
      {"renut_gpu_profile", "Debug: GPU Profile",
       "Writes to fc4.log every 10 seconds what the graphics chip's time went into. Costs some frame rate.",
       {{"OFF", "0"}, {"ON", "10"}}, 0, false, true},
      {"banjo_renut_diag_gpu_shaders", "Debug: Profile by Effect",
       "The GPU profile names each effect. After a restart of the game.", on_off, 0, false, true},
      {"banjo_renut_diag_black_watch", "Debug: Black Frame Recorder",
       "Saves single black frames as black_001.txt and .ppm beside the port. After a restart. Costs frame rate.", on_off, 0,
       false, true},
  };
  return options;
}

void InstallMenuRows() {
  blur::SetGameMenuRows([](std::vector<blur::GameMenuDialog::Setting>& rows, int, const std::string&) {
    // Nothing of this game to set: it draws to no multisampled target.
    std::erase_if(rows, [](const auto& row) { return row.key.rfind("msaa_level", 0) == 0; });
    for (const Option& o : Options()) {
      if (IsCredit(o) || o.action || !Shown(o) || std::string_view(o.key).back() == '_')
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

REX_EXTERN(__imp__sub_82D3A960);  // a page of tiles copied from the game's data (page, type)
REX_EXTERN(__imp__sub_82D11BD0);  // is a tile of this type shown now?
REX_EXTERN(__imp__sub_82D30BE0);  // a tile handed to the screen (tile, row)
REX_EXTERN(__imp__sub_82E5B380);  // a tile's values stored (names, values, row)
REX_EXTERN(__imp__sub_82446E00);  // wstring(this, const wchar_t*)
REX_EXTERN(__imp__sub_82FECC98);  // the user options page (this, show the defaults)
REX_EXTERN(__imp__sub_82FCB5E8);  // a row of it changed
REX_EXTERN(__imp__sub_82BE25D8);         // tile(this, tile&)
REX_EXTERN(__imp__sub_82ED8B70);         // tile: destroyed
REX_EXTERN(__imp__sub_82BB3F18);         // vector<tile>: room for n at a place, the place returned
REX_EXTERN(__imp__sub_82FEC4F0);         // an options page begins
REX_EXTERN(__imp__sub_82E5C608);         // its title (string&)
REX_EXTERN(__imp__sub_82E5CB68);
REX_EXTERN(__imp__sub_828EB408);  // the renderer's frame
REX_EXTERN(__imp__sub_8242EB68);         // string: let go
REX_EXTERN(__imp__sub_825746D0);         // vector<wstring>::push_back(this, string&)
REX_EXTERN(__imp__sub_829A01F0);         // vector<wstring>(this, vector<wstring>&)
REX_EXTERN(__imp__sub_8255F9D8);         // vector<wstring>: destroyed
REX_EXTERN(__imp__sub_82E62A28);         // a row with choices
REX_EXTERN(__imp__sub_82C00628);         // the locked content's service; sub_82C05178 asks it by name
REX_EXTERN(__imp__sub_82A933F8);         // the check for "Going out of bounds" (this, seconds)
REX_EXTERN(__imp__sub_837752F0);         // the local player's entity id (id&): -1 without one
REX_EXTERN(__imp__sub_83767F28);         // the script function TeleportEntityPos (id&, position&, bool): queues the game's operation

namespace {

// Calls into the game from a hook, on a copy of its registers and a stack frame of our own below its frame.
struct GuestCall {
  PPCContext c;
  uint8_t* base;
  static constexpr uint32_t kTile = 0xA0, kMaxText = 255, kFrame = 0x400, kName = 0x80, kHelp = 0x84, kList = 0x88, kCopy = 0x90, kItem = 0x98,
                            kText = 0x100;

  GuestCall(const PPCContext& ctx, uint8_t* guest) : c(ctx), base(guest) { c.r1.u64 = c.r1.u32 - kFrame; }
  uint32_t At(uint32_t offset) const { return c.r1.u32 + offset; }
  uint32_t* Word(uint32_t offset) { return rex::memory::GuestPtr<uint32_t*>(base, At(offset)); }

  void MakeString(uint32_t offset, const char* text) { MakeStringAt(At(offset), text); }
  void MakeStringAt(uint32_t string, const char* text) {
    uint16_t* out = rex::memory::GuestPtr<uint16_t*>(base, At(kText));  // the game's texts are UTF-16
    size_t n = 0;
    for (; text[n] && n < kMaxText; ++n)
      out[n] = __builtin_bswap16(uint16_t(uint8_t(text[n])));
    out[n] = 0;
    *rex::memory::GuestPtr<uint32_t*>(base, string) = 0;
    c.r3.u64 = string;
    c.r4.u64 = At(kText);
    __imp__sub_82446E00(c, base);
  }

  void AddRow(uint32_t id, const fc4::Option& o, bool defaults) {
    Word(kList)[0] = Word(kList)[1] = 0;
    for (const auto& choice : o.choices) {
      MakeString(kItem, choice.label);
      c.r3.u64 = At(kList);
      c.r4.u64 = At(kItem);
      __imp__sub_825746D0(c, base);
      if (*Word(kItem)) {
        c.r3.u64 = c.r4.u64 = At(kItem);
        __imp__sub_8242EB68(c, base);
      }
    }
    MakeString(kName, o.name);
    MakeString(kHelp, o.help);
    c.r3.u64 = At(kCopy);
    c.r4.u64 = At(kList);
    __imp__sub_829A01F0(c, base);
    // The callee lets go of the two texts and of the copy of the list.
    c.r3.u64 = At(kName);
    c.r4.u64 = At(kHelp);
    c.r5.u64 = id;
    c.r6.u64 = uint32_t(defaults ? o.default_choice : fc4::Current(o));
    c.r7.u64 = At(kCopy);
    c.r8.u64 = 1;
    __imp__sub_82E62A28(c, base);
    c.r3.u64 = At(kList);
    __imp__sub_8255F9D8(c, base);
  }
};

// Tiles and rows of tiles, as the game keeps them (sizes 20 and 32; a vector is its data and its count << 14).
constexpr uint32_t kTileSize = 20, kRowSize = 32;
constexpr uint32_t kUserOptionsTile = 69, kQuitTile = 18, kCreditsTile = 5, kControlsTile = 4;
bool g_our_page = false;        // the page of tiles shown last is one with our tile (not the map editor's)
bool g_our_tile_shown = false;  // while our tile is handed to the screen

bool HasOurTile(uint32_t page_type) { return page_type == 0 || page_type == 11 || page_type == 26; }

void AddTile(const PPCContext& ctx, uint8_t* base, uint32_t page) {
  auto word = [base](uint32_t at) { return __builtin_bswap32(*rex::memory::GuestPtr<uint32_t*>(base, at)); };
  auto store = [base](uint32_t at, uint32_t v) { *rex::memory::GuestPtr<uint32_t*>(base, at) = __builtin_bswap32(v); };
  uint32_t row = 0, model = 0, last_index = 0;
  for (uint32_t r = 0; r < word(page + 16) >> 14; ++r) {
    const uint32_t at = word(page + 12) + r * kRowSize, tiles = word(at + 24), count = word(at + 28) >> 14;
    bool ours = false;
    uint32_t highest = 0;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t tile = tiles + i * kTileSize, type = word(tile + 4);
      highest = std::max(highest, word(tile + 8));
      ours |= type == kQuitTile || type == kCreditsTile;
      if (type == kControlsTile)
        model = tile;  // its picture: the gamepad
    }
    if (ours) {
      row = at;
      last_index = highest;
    }
  }
  if (!row || !model)
    return;
  GuestCall call(ctx, base);
  call.c.r3.u64 = call.At(GuestCall::kTile);
  call.c.r4.u64 = model;
  __imp__sub_82BE25D8(call.c, base);
  store(call.At(GuestCall::kTile) + 4, kUserOptionsTile);
  store(call.At(GuestCall::kTile) + 8, last_index + 1);  // the tiles of a row are sorted by it
  const uint32_t count = word(row + 28) >> 14;
  call.c.r3.u64 = row + 24;
  call.c.r4.u64 = word(row + 24) + count * kTileSize;
  call.c.r5.u64 = 1;
  __imp__sub_82BB3F18(call.c, base);
  if (call.c.r3.u32) {
    call.c.r4.u64 = call.At(GuestCall::kTile);
    __imp__sub_82BE25D8(call.c, base);
    if (const int32_t most = int32_t(word(row + 20)); most >= 0 && uint32_t(most) < count + 1)
      store(row + 20, count + 1);
  }
  call.c.r3.u64 = call.At(GuestCall::kTile);
  __imp__sub_82ED8B70(call.c, base);
}

}  // namespace

REX_HOOK_RAW(sub_82D3A960) {
  const PPCContext at_call = ctx;
  __imp__sub_82D3A960(ctx, base);
  g_our_page = HasOurTile(at_call.r4.u32);
  fc4::g_pause_page = at_call.r4.u32 == 11;
  if (g_our_page)
    AddTile(at_call, base, at_call.r3.u32);
}

REX_HOOK_RAW(sub_82D11BD0) {
  if (g_our_page && ctx.r3.u32 == kUserOptionsTile) {
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_82D11BD0(ctx, base);
}

REX_HOOK_RAW(sub_82D30BE0) {
  g_our_tile_shown = g_our_page && __builtin_bswap32(*rex::memory::GuestPtr<uint32_t*>(base, ctx.r3.u32 + 4)) ==
                                       kUserOptionsTile;
  __imp__sub_82D30BE0(ctx, base);
  g_our_tile_shown = false;
}

// The values of a tile end with its name and its picture; ours was copied with the name of Controls.
REX_HOOK_RAW(sub_82E5B380) {
  if (g_our_tile_shown) {
    auto word = [base](uint32_t at) { return __builtin_bswap32(*rex::memory::GuestPtr<uint32_t*>(base, at)); };
    const uint32_t values = word(ctx.r4.u32), count = word(ctx.r4.u32 + 4) >> 14;
    if (count >= 2) {
      const uint32_t name = values + 4 * (count - 2);
      GuestCall call(ctx, base);
      if (word(name)) {
        call.c.r3.u64 = call.c.r4.u64 = name;
        __imp__sub_8242EB68(call.c, base);
      }
      call.MakeStringAt(name, fc4::kTileName);
    }
  }
  __imp__sub_82E5B380(ctx, base);
}

REX_HOOK_RAW(sub_82446E00) {
  if (g_our_tile_shown && ctx.r4.u32 == 0x820C84B0u)  // the panel L"titled"
    ctx.r4.u64 = 0x820C97C4u;                         // L"subtitled": the one with the description (Video's)
  __imp__sub_82446E00(ctx, base);
}

REX_HOOK_RAW(sub_82FECC98) {
  if (!g_our_page) {
    __imp__sub_82FECC98(ctx, base);
    return;
  }
  const bool defaults = ctx.r4.u32 != 0;  // Reset to Defaults
  GuestCall call(ctx, base);
  __imp__sub_82FEC4F0(call.c, base);
  *rex::memory::GuestPtr<uint32_t*>(base, ctx.r3.u32 + 40) = __builtin_bswap32(6);  // the page that is open
  call.MakeString(GuestCall::kName, fc4::kTileName);
  call.c.r3.u64 = call.At(GuestCall::kName);
  __imp__sub_82E5C608(call.c, base);
  __imp__sub_82E5CB68(call.c, base);
  for (size_t i = 0; i < fc4::Options().size(); ++i)
    if (fc4::Shown(fc4::Options()[i]))
      call.AddRow(fc4::kFirstId + uint32_t(i), fc4::Options()[i], defaults);
}

namespace {
void Teleport(const PPCContext& ctx, uint8_t* base, const fc4::Place& place) {
  GuestCall call(ctx, base);
  uint32_t* id = call.Word(GuestCall::kTile);
  id[0] = id[1] = 0xFFFFFFFFu;
  call.c.r3.u64 = call.At(GuestCall::kTile);
  __imp__sub_837752F0(call.c, base);
  if (id[0] == 0xFFFFFFFFu && id[1] == 0xFFFFFFFFu) {
    REXLOG_WARN("teleport: no player to move");
    return;
  }
  uint32_t* to = call.Word(GuestCall::kTile + 16);
  const float at[3] = {place.x, place.y, place.z + 0.5f};
  for (int i = 0; i < 3; ++i)
    to[i] = __builtin_bswap32(std::bit_cast<uint32_t>(at[i]));
  call.c.r3.u64 = call.At(GuestCall::kTile);
  call.c.r4.u64 = call.At(GuestCall::kTile + 16);
  call.c.r5.u64 = 1;
  if (!REXCVAR_GET(fc4_open_borders) && rex::cvar::SetFlagByName("fc4_open_borders", "true"))
    blur::SaveSetting("fc4_open_borders", "true");  // a save made there must not start in the fade to black
  __imp__sub_83767F28(call.c, base);
  REXLOG_WARN("teleport: to {} ({:.1f} {:.1f} {:.1f})", place.name, at[0], at[1], at[2]);
  fc4::Note("Teleporting...");
}
}  // namespace

namespace {
// The locked content's list: 12 bytes an entry, the name (a string) at 4 and the flag at 8; [service + 0x40] the entries,
// [service + 0x44] >> 14 how many. The names of Ubisoft's free rewards begin with "UPlay_" or "Uplay_"; the others are
// paid content, whose licence comes with its package: left alone.
void LockedContent(const PPCContext& ctx, uint8_t* base) {
  static uint32_t last = 0, frame = 0;
  if (frame++ % 60)
    return;
  GuestCall call(ctx, base);
  __imp__sub_82C00628(call.c, base);
  const uint32_t service = call.c.r3.u32;
  if (!service)
    return;
  auto word = [base](uint32_t at) { return __builtin_bswap32(*rex::memory::GuestPtr<uint32_t*>(base, at)); };
  const uint32_t entries = word(service + 0x40), count = word(service + 0x44) >> 14;
  if (!entries || count > 4096)
    return;
  auto text_of = [&](uint32_t entry) {
    const uint32_t name = word(entry + 4);  // references, length, (room,) the characters
    const char* text = name ? rex::memory::GuestPtr<const char*>(base, name + 8) : "?";
    return name && !(text[0] >= ' ' && text[0] < 127 && text[1] >= ' ') ? text + 4 : text;
  };
  if (REXCVAR_GET(fc4_uplay_rewards)) {
    for (uint32_t i = 0; i < count; ++i) {
      uint8_t* open = rex::memory::GuestPtr<uint8_t*>(base, entries + i * 12 + 8);
      const char* text = text_of(entries + i * 12);
      // By the game's own texts these cost Uplay Units (30, 20); the list's other names are paid content.
      static constexpr std::string_view kRewards[] = {"AJM9_BlooddragonGun", "Painted_Pachyderms",
                                                      "PVP_XPAccelerator_Skill", "UPlay_C215Painting",
                                                      "UPlay_Theme", "Uplay_ExcluMP3"};
      if (!*open && std::any_of(std::begin(kRewards), std::end(kRewards), [text](std::string_view name) {
            return !std::strncmp(text, name.data(), name.size()) && (text[name.size()] == 0 || text[name.size()] < 33);
          })) {
        *open = 1;
        REXLOG_INFO("rewards: {:.60s} opened", text);
      }
    }
  }
  if (!REXCVAR_GET(fc4_diag_locked))
    return;
  uint32_t state = count;
  for (uint32_t i = 0; i < count; ++i)
    state += *rex::memory::GuestPtr<uint8_t*>(base, entries + i * 12 + 8) ? 65536 : 0;
  if (state == last)
    return;
  last = state;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t entry = entries + i * 12;
    REXLOG_WARN("[locked] {} of {}: {:.80s} {}", i + 1, count, text_of(entry),
                *rex::memory::GuestPtr<uint8_t*>(base, entry + 8) ? "open" : "locked");
  }
}
}  // namespace

// Each frame: is the player where the story does not allow them yet? A warning, a countdown, a fade to black and a walk back,
// which never ends after a teleport.
REX_HOOK_RAW(sub_82A933F8) {
  if (!REXCVAR_GET(fc4_open_borders))
    __imp__sub_82A933F8(ctx, base);
}

REX_HOOK_RAW(sub_82FCB5E8) {
  if (const fc4::Place* place = fc4::PlaceOf(ctx.r4.u32, ctx.r5.u32)) {
    Teleport(ctx, base, *place);
    return;
  }
  if (!fc4::Changed(ctx.r4.u32, ctx.r5.u32))
    __imp__sub_82FCB5E8(ctx, base);
}

namespace {
float LoadFloat(uint8_t* base, uint32_t at) {
  return std::bit_cast<float>(__builtin_bswap32(*rex::memory::GuestPtr<uint32_t*>(base, at)));
}
void StoreFloat(uint8_t* base, uint32_t at, float value) {
  *rex::memory::GuestPtr<uint32_t*>(base, at) = __builtin_bswap32(std::bit_cast<uint32_t>(value));
}
uint32_t LoadPointer(uint8_t* base, uint32_t at) {
  return __builtin_bswap32(*rex::memory::GuestPtr<uint32_t*>(base, at));
}
}  // namespace

// The render config: the game's at [8423AC34] (+ 60 FOVScaleFactor, which the camera multiplies its angle by every
// frame), the renderer's own copy at [renderer + 16] (+ 1776 the "Shadow" part, + 0x54 MinProjectedRatio, 0.02).
REX_HOOK_RAW(sub_828EB408) {
  fc4::ApplyClocks();
  LockedContent(ctx, base);
  fc4::OnlineFrame();
  static bool small_shadows = true;
  if (const bool want = REXCVAR_GET(fc4_small_shadows); want != small_shadows) {
    if (const uint32_t config = LoadPointer(base, ctx.r3.u32 + 16)) {
      StoreFloat(base, config + 1776 + 0x54, want ? 0.02f : 0.08f);
      small_shadows = want;
    }
  }
  static int32_t fov = 100;
  static float own_fov = 0.0f;
  if (const int32_t want = REXCVAR_GET(fc4_fov); want != fov) {
    if (const uint32_t config = LoadPointer(base, 0x8423AC34u)) {
      if (own_fov == 0.0f)
        own_fov = LoadFloat(base, config + 60);
      StoreFloat(base, config + 60, own_fov * float(want) / 100.0f);
      fov = want;
    }
  }
  __imp__sub_828EB408(ctx, base);
}
