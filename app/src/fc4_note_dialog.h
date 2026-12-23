// fc4-nx (2026-12-23): one line of text over the picture for a few seconds (fc4::Note), here for the debug settings' combo.
#pragma once
#include <imgui.h>

#include <rex/ui/imgui_dialog.h>

#include "fc4_options.h"

class Fc4NoteDialog : public rex::ui::ImGuiDialog {
 public:
  explicit Fc4NoteDialog(rex::ui::ImGuiDrawer* drawer) : rex::ui::ImGuiDialog(drawer) {}
  bool WantsFrame() const override { return fc4::NoteNow() != nullptr; }
  void OnDraw(ImGuiIO& io) override {
    const char* text = fc4::NoteNow();
    if (!text || !AppImGuiReady())
      return;
    ImGui::SetNextWindowPos({io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.12f}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowBgAlpha(0.75f);
    if (ImGui::Begin("##fc4_note", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                                                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                                                ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav))
      ImGui::TextUnformatted(text);
    ImGui::End();
  }
};
