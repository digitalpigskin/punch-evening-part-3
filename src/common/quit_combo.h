#pragma once

#include <cstdint>

#include "core/input.h"

// Quitting with a controller: L + R + Back + Start held for half a second on the game's main menu
// ends the game as closing the window does, and the main menu's button legend gets a row that says
// so (quit_combo.cpp).
namespace quit_combo {

// the game's menu text setup (src/game/hooks.cpp): a UTF-16 string as the game hands it on
void NoteText(const uint8_t* text);
// GameInfo::pad: watches each port for the combo, and keeps Start and Back from the game while it is held
void Pad(int port, input::Pad& pad);
// GameInfo::ui: the legend row, while the main menu is up
void Draw();

}  // namespace quit_combo
