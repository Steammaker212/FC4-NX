// fc4-nx (2026-12-22): the port's options, one table for the game's own options screen and for the game menu overlay.
#pragma once
#include <string>
#include <vector>

namespace fc4 {
enum class OptionPage { kVideo, kControls };
struct OptionChoice {
  const char* label;
  const char* raw;  // as the key takes it
};
struct Option {
  OptionPage page;
  const char* key;  // one ending in '_': "handheld" or "docked" is added, for the mode the console is in
  const char* name;
  const char* help;
  std::vector<OptionChoice> choices;
  int default_choice;
  bool text = false;  // a string key: quoted in the file
};
const std::vector<Option>& Options();
void ApplyClocks();  // the clocks asked for (fc4_clock_*, fc4_boost), when they are not the ones held
void InstallMenuRows();  // the same options in the overlay (before the menu is first drawn)
}  // namespace fc4
