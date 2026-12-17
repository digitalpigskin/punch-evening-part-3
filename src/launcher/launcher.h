#pragma once

namespace app {
struct Launcher;
}

// The startup menu (Ringside): the screens before the game boots, drawn into the SDK's launcher window. It is the
// game's only menu: every setting is made here, before Play.
namespace launcher {

void Frame(app::Launcher& l);  // GameInfo::launcher
bool Wanted();                 // GameInfo::launcher_wanted: not for scripted runs

}  // namespace launcher
