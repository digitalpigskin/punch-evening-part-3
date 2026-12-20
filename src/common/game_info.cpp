#include "app/app.h"
#include "common/fps_overlay.h"
#include "common/pad_script.h"
#include "common/quit_combo.h"
#include "launcher/launcher.h"

// settings.toml hardware_checked: the startup menu's first-start offer of settings for this PC has been answered
bool g_hardware_checked = false;

// What the runtime asks of the game. Strings must be set; hooks left out stay null.
const app::GameInfo app::kGame = {
    .title = L"Punch Evening Part 3",
    .short_title = L"Punch Evening",
    .name = L"PunchEvening",
    .log = "punch-evening",
    .settings = "settings.toml",
    .splash = L"splash",
    .missing = L"Put your disc image (.iso or .xiso) in the assets folder, or default.xbe with the extracted game files beside it.",
    .images = {{"default.xbe", "PunchEvening"}},
    .options = {{"show_fps", &g_show_fps, nullptr},  // settings.toml, off by default (fps_overlay.cpp)
                {"hardware_checked", &g_hardware_checked, nullptr}},
    .launcher = launcher::Frame,
    .launcher_wanted = launcher::Wanted,
    .window = launcher::GameWindow,
    .ui = DrawOverlay,
    .pad = [](int port, input::Pad& pad) {
        pad_script::Apply(port, pad);
        quit_combo::Pad(port, pad);
    },
    .prepare = launcher::Prepare,
};
