// fc4-nx (2026-12-22): the port's options, one table for the page in the game's own menu and for the overlay menu.
#pragma once
#include <string>
#include <vector>

namespace fc4 {
struct OptionChoice {
  const char* label;
  const char* raw;  // as the key takes it
};
struct Option {
  const char* key;  // "": a credit, nothing to set; one ending in '_': "handheld" or "docked" is added, for the mode the console is in
  const char* name;
  const char* help;
  std::vector<OptionChoice> choices;
  int default_choice;
  bool text = false;  // a string key: quoted in the file
  bool debug = false;  // shown only with fc4_debug_menu
  bool action = false;  // done once when the page is left, nothing kept; in the pause menu only
};
const std::vector<Option>& Options();
void ApplyClocks();  // the clocks asked for (fc4_clock_*, fc4_boost), when they are not the ones held
void SticksPressed();  // both sticks pressed in: five times in a row show the debug settings; with them, a frame capture
void Note(const char* text);  // a literal, over the picture for a few seconds (fc4_note_dialog.h)
const char* NoteNow();        // the one to show now, or null
void OnlineFrame();      // once a frame, for native/fc4_online.cpp
void InstallMenuRows();  // the same options in the overlay (before the menu is first drawn)
}  // namespace fc4
