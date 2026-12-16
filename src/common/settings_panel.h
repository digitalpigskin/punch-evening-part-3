#pragma once
#include "core/input.h"

// The in-game settings panel: the recomp's own options, each off by default, saved to settings.toml as it
// changes. F1, or both thumbsticks clicked together on any controller, opens and closes it; the clicks
// open nothing while the fight clock runs. The first controller's d-pad moves, A toggles, B closes.
// While it is open the game gets a released controller.
namespace settings_panel {

void Draw();                              // GameInfo::ui, inside the ImGui frame
void Pad(int port, input::Pad& pad);      // GameInfo::pad, after any scripted presses
bool Open();

}  // namespace settings_panel
