// The startup menu: the game's only menu, before it boots (Ringside theme), built on the SDK's menu (runtime/menu).
// The SDK draws Home, Choose Game and its file browser, Settings, Graphics, the first-start offer of recommended
// settings and the exit sequence; this file gives them Ringside's look (its colour tokens, backdrop and title lockup),
// the game's own texts and the rules for recommended settings. Nothing here is the game's own artwork or lettering:
// the theme is a boxing arena (dark house, ring-post blue, brass light, one red rope).
#include "launcher/launcher.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "app/app.h"
#include "common/fps_overlay.h"
#include "menu/menu.h"

extern bool g_hardware_checked;  // settings.toml hardware_checked: the first-start offer has been answered

namespace launcher {

namespace {

using namespace menu;

// Ringside's colour tokens (the design system's tokens.json)
constexpr ImU32 kBg = IM_COL32(0x0e, 0x0c, 0x0d, 255), kSurface = IM_COL32(0x1a, 0x16, 0x17, 255);
constexpr ImU32 kRaised = IM_COL32(0x26, 0x20, 0x21, 255), kHairline = IM_COL32(0xf4, 0xed, 0xe4, 0x2b);
constexpr ImU32 kInk = IM_COL32(0xf4, 0xed, 0xe4, 255), kInkFaint = IM_COL32(0xb8, 0xac, 0xa1, 255);
constexpr ImU32 kAccent = IM_COL32(0xc9, 0xa2, 0x4a, 255), kAccentInk = IM_COL32(0x16, 0x05, 0x05, 255);
constexpr ImU32 kBrand = IM_COL32(0x2b, 0x4c, 0x7e, 255), kBrand2 = IM_COL32(0xe8, 0x47, 0x3b, 255);
constexpr ImU32 kGood = IM_COL32(0x7f, 0xd3, 0x9a, 255), kBad = IM_COL32(0xff, 0x8a, 0x70, 255), kWarn = kAccent;
constexpr ImU32 kScrim = IM_COL32(0x07, 0x05, 0x06, 0xb3);  // under a dialog: the house, darker

Canvas& c = menu::canvas;

// Ringside's backdrop: a dark house, a spotlight cone from above, a red glow low at the left and three ropes across
// the lower third, the middle one red. Drawn in window fractions, so it fills any shape.
void DrawBackdrop() {
    const float w = c.win_w, h = c.win_h;
    c.dl->AddRectFilled({0, 0}, {w, h}, kBg);
    Glow({w * 0.53f, 0}, {w * 0.23f, h * 0.60f}, kInk, 0.28f);
    Glow({w * 0.10f, h * 1.10f}, {w * 0.30f, h * 0.30f}, kBrand2, 0.18f);
    Glow({w * 0.95f, h * 0.95f}, {w * 0.30f, h * 0.30f}, kBrand, 0.20f);
    const float t = std::max(1.0f, c.S(2));
    c.dl->AddLine({0, h * 380 / 540}, {w, h * 350 / 540}, Alpha(kInk, 0.08f), t);
    c.dl->AddLine({0, h * 420 / 540}, {w, h * 392 / 540}, Alpha(kBrand2, 0.35f), t);
    c.dl->AddLine({0, h * 460 / 540}, {w, h * 434 / 540}, Alpha(kInk, 0.08f), t);
}

// the title lockup on Home and the first start: the name in two lines; under it PART, a short red rope and a brass 3.
// Returns its bottom edge, so Home's menu starts below it.
float DrawLockup(float x, float y, const char* eyebrow) {
    if (eyebrow && *eyebrow) Eyebrow(x, y, eyebrow);  // Home passes none
    const float px = 60, line = px * 0.9f, ny = y + 20;
    Text(fonts.heavy, px, x, ny, kInk, "PUNCH");
    Text(fonts.heavy, px, x, ny + line, kInk, "EVENING");
    const float py = ny + 2 * line + 2, npx = 92;  // tight under EVENING: Home's five rows sit just below
    const float label_y = py + npx * 0.42f;
    const float rx = Tracked(fonts.title, 17, x + 2, label_y, kInkFaint, "PART", 0.3f) + 8;
    c.dl->AddRectFilled(c.P(rx, label_y + 9), c.P(rx + 72, label_y + 12), kBrand2, c.S(1.5f));
    Text(fonts.number, npx, rx + 72 + 12, py, kAccent, "3");
    return py + npx * 0.86f;  // the numeral's baseline: Barlow's capitals sit at about 0.86 of the size
}

// ---- recommended settings: the rules ----
// Starting guesses: the values are College Football 2004's measured table (the same renderer, a game of the same
// era), not yet measured in this game, so each row's line calls them a first suggestion. The exception is integrated
// graphics, measured on a Vega 8 at 1080p: a fight averages 59.9 fps with MSAA off and 53.1 with 2x, and
// the Steam Deck: 60 fps at 1280x800 with 2x, at 2.5 ms of GPU time a frame.

Rule Row(Rule::Machine m, uint64_t min_gpu_mib, uint32_t max_display_h, app::DisplayMode display, uint32_t msaa,
         uint32_t aniso, const char* basis, uint32_t render_percent = 100) {
    Rule r;
    r.machine = m, r.min_gpu_mib = min_gpu_mib, r.max_display_h = max_display_h;
    r.values.display = display, r.values.msaa = msaa, r.values.aniso = aniso, r.values.basis = basis;
    r.values.render_percent = render_percent;
    return r;
}

Rules MakeRules() {
    using M = Rule::Machine;
    constexpr app::DisplayMode kBorderless = app::DisplayMode::Borderless;
    Rules r;
    r.rows = {Row(M::SteamDeck, 0, 0, app::DisplayMode::Fullscreen, 2, 4,
                  "A first suggestion for the Steam Deck. You can change any of these later in Graphics."),
              Row(M::Discrete, 6 * 1024, 1440, kBorderless, 8, 16,
                  "A first suggestion for this card at your screen size. You can change any of these later in Graphics."),
              Row(M::Discrete, 6 * 1024, 0, kBorderless, 4, 16,
                  "A first suggestion for this card on a large screen. You can change any of these later in Graphics."),
              Row(M::Discrete, 0, 0, kBorderless, 4, 8, "A first suggestion for this card. You can change any of these later in Graphics."),
              // about 1080 lines drawn whatever the screen's height: a Vega 8 averages 59.9 fps in a fight with a 4K
              // window at 50%; the 1440p row is not measured
              Row(M::Integrated, 0, 1200, kBorderless, 0, 4,
                  "A first suggestion for these graphics. You can change any of these later in Graphics."),
              Row(M::Integrated, 0, 1600, kBorderless, 0, 4,
                  "A first suggestion for these graphics at your screen size. You can change any of these later in Graphics.", 75),
              Row(M::Integrated, 0, 0, kBorderless, 0, 4,
                  "A first suggestion for these graphics on a large screen. You can change any of these later in Graphics.", 50)};
    r.no_match = "The graphics card couldn't be read, so the game's own look.";
    r.low_ram_mib = 8 * 1024, r.low_ram_max_msaa = 2;
    return r;
}

// The menu, as the SDK draws it: Ringside, with Choose Game and no screens of the game's own
const menu::Game& Description() {
    static const menu::Game g = [] {
        menu::Game m;
        m.theme = {kBg, kSurface, kRaised, kHairline, kInk, kInkFaint, kAccent, kAccentInk, kBrand, kBrand2, kGood, kBad, kWarn, kScrim, 0.18f};
        m.backdrop = DrawBackdrop;
        m.lockup = DrawLockup;
        m.number_upright = true, m.number_px = 92;  // the brass 3: upright Bold
        m.show_fps = &g_show_fps;
        m.hardware_checked = &g_hardware_checked;
        m.rules = MakeRules();
        m.msaa_text = "Smooths jagged edges and keeps thin lines such as the ring ropes from breaking up. "
                      "4x is a good balance; 8x costs more. Off is the original look.";
        m.aniso_text = "Sharpens textures seen at a low angle, such as the canvas and the crowd. It costs very little. "
                       "Game default keeps the game's own filtering.";
        m.other_release = "This build was made from the USA release, and another will most likely crash.";
        m.game_item = "Choose Game";
        m.play_extra = [] {
            return std::vector<Line>{{""}, {"In the game, F1 or both thumbsticks pressed in for half a second open the menu."}};
        };
        return m;
    }();
    return g;
}

}  // namespace

bool Wanted() {
    // scripted runs (a pad script from the first frame) go straight into the game
    if (const char* s = std::getenv("PE3_PAD_SCRIPT"); s && *s) return false;
    return true;
}

void Frame(app::Launcher& l) { menu::Frame(l, Description()); }

void GameWindow(void*) { menu::PauseSetup(Description()); }
void Prepare(app::Prepare& p) { menu::PrepareFrame(p, Description()); }
bool PausePanel() { return menu::PausePanel(Description()); }

}  // namespace launcher
