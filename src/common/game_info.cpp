#include "app/app.h"

// What the runtime asks of the game. Strings must be set; hooks left out stay null.
const app::GameInfo app::kGame = {
    .title = L"Punch Evening Part 3",
    .short_title = L"Punch Evening",
    .name = L"PunchEvening",
    .log = "punch-evening",
    .settings = "settings.toml",
    .splash = L"splash",
    .missing = L"Put your disc image (.iso) in the assets folder, or default.xbe with the extracted game files beside it.",
    .images = {{"default.xbe", "PunchEvening"}},
    .options = {},
};
