#pragma once

namespace app {
struct Launcher;
struct Prepare;
}

// The startup menu (Ringside): the screens before the game boots, drawn into the SDK's launcher window. It is the
// game's settings menu; the same pages open over the paused game (F1, or both stick clicks held).
namespace launcher {

void Frame(app::Launcher& l);  // GameInfo::launcher
bool Wanted();                 // GameInfo::launcher_wanted: not for scripted runs
void GameWindow(void* hwnd);   // GameInfo::window: the in-game panel's fonts
bool PausePanel();             // from GameInfo::ui, first: true while the in-game panel is open
void Prepare(app::Prepare& p);  // GameInfo::prepare: the first start's window while the game is built

}  // namespace launcher
