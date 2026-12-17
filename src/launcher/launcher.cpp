// The startup menu: the game's only menu, before it boots (Recomp Menu System, Ringside theme). Home, Choose Game with
// a file browser a pad can drive, Settings, Graphics, and the exit sequence. Drawn with ImGui's draw lists on a
// 960 x 540 canvas scaled to the window; the backdrop and the hint band fill the whole window. Pad, keyboard and
// mouse all work: up/down and A/Enter/click, left/right to change a value, B/Esc back. Nothing here is the game's own
// artwork or lettering: the theme is a boxing arena (dark house, ring-post blue, brass light, one red rope).
#include "launcher/launcher.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <string>
#include <vector>

#include "app/app.h"
#include "common/fps_overlay.h"
#include "core/log.h"

namespace launcher_fonts {  // res/fonts, SIL Open Font License 1.1; compiled in by CMakeLists.txt
extern const uint8_t BarlowCondensed_SemiBold[];
extern const size_t BarlowCondensed_SemiBold_size;
extern const uint8_t BarlowCondensed_Bold[];
extern const size_t BarlowCondensed_Bold_size;
extern const uint8_t Barlow_Regular[];
extern const size_t Barlow_Regular_size;
extern const uint8_t Barlow_Medium[];
extern const size_t Barlow_Medium_size;
}  // namespace launcher_fonts

namespace launcher {

namespace {

namespace fs = std::filesystem;

// The canvas, in the design's units: 960 x 540, scaled to fit the window and centred
constexpr float kW = 960, kH = 540;
constexpr float kBand = 64;                      // the hint band
constexpr float kPanelBottom = kH - kBand - 32;  // panels end this far above the band
// Ringside's colour tokens (the design system's tokens.json)
constexpr ImU32 kBg = IM_COL32(0x0e, 0x0c, 0x0d, 255), kSurface = IM_COL32(0x1a, 0x16, 0x17, 255);
constexpr ImU32 kRaised = IM_COL32(0x26, 0x20, 0x21, 255), kHairline = IM_COL32(0xf4, 0xed, 0xe4, 0x2b);
constexpr ImU32 kInk = IM_COL32(0xf4, 0xed, 0xe4, 255), kInkFaint = IM_COL32(0xb8, 0xac, 0xa1, 255);
constexpr ImU32 kAccent = IM_COL32(0xc9, 0xa2, 0x4a, 255), kAccentInk = IM_COL32(0x16, 0x05, 0x05, 255);
constexpr ImU32 kBrand = IM_COL32(0x2b, 0x4c, 0x7e, 255), kBrand2 = IM_COL32(0xe8, 0x47, 0x3b, 255);
constexpr ImU32 kGood = IM_COL32(0x7f, 0xd3, 0x9a, 255), kBad = IM_COL32(0xff, 0x8a, 0x70, 255), kWarn = kAccent;
// type sizes (the design's display-l, menu-item, row, body, eyebrow and caption styles)
constexpr float kTitlePx = 44, kMenuPx = 32, kRowPx = 20, kBodyPx = 16, kEyebrowPx = 13, kCaptionPx = 12;

ImU32 Alpha(ImU32 col, float a) {
    return (col & 0x00FFFFFFu) | (ImU32(std::clamp(a, 0.f, 1.f) * float(col >> 24) + 0.5f) << 24);
}

ImFont* g_title = nullptr;   // Barlow Condensed SemiBold: screen titles, menu entries, eyebrows, keys
ImFont* g_heavy = nullptr;   // Barlow Condensed Bold: the title lockup's name
ImFont* g_number = nullptr;  // Barlow Condensed Bold, large: the lockup's number
ImFont* g_body = nullptr;    // Barlow Regular: descriptions
ImFont* g_medium = nullptr;  // Barlow Medium: rows and values

// the canvas, placed in the window: scaled to fit, centred
struct Canvas {
    ImDrawList* dl = nullptr;
    ImVec2 origin{0, 0};
    float s = 1, win_w = kW, win_h = kH;
    ImVec2 P(float x, float y) const { return {origin.x + x * s, origin.y + y * s}; }
    float S(float v) const { return v * s; }
} c;

void Text(ImFont* f, float px, float x, float y, ImU32 col, const std::string& t, float wrap = 0) {
    c.dl->AddText(f, c.S(px), c.P(x, y), col, t.c_str(), nullptr, c.S(wrap));
}

float TextWidth(ImFont* f, float px, const std::string& t) { return f->CalcTextSizeA(px, FLT_MAX, 0, t.c_str()).x; }

float WrappedHeight(ImFont* f, float px, const std::string& t, float wrap) {
    return f->CalcTextSizeA(px, FLT_MAX, wrap, t.c_str()).y;
}

// the UTF-8 characters of a string, each as its own string (a "\xC2\xB7" is one character, not two)
std::vector<std::string> Characters(const std::string& t) {
    std::vector<std::string> out;
    for (size_t i = 0; i < t.size();) {
        const uint8_t lead = uint8_t(t[i]);
        const size_t n = lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
        out.push_back(t.substr(i, n));
        i += n;
    }
    return out;
}

// tracked capitals: the eyebrow and the lockup's PART, letter by letter with extra space
void Tracked(ImFont* f, float px, float x, float y, ImU32 col, const std::string& t, float tracking) {
    for (const std::string& ch : Characters(t)) {
        Text(f, px, x, y, col, ch);
        x += TextWidth(f, px, ch) + px * tracking;
    }
}

std::string Upper(std::string s) {
    for (char& ch : s) ch = char(std::toupper(uint8_t(ch)));
    return s;
}

// ---- state ----

enum class Screen { Main, Game, Browse, Settings, Graphics };
enum class Pick { None, DiscImage };

Screen g_screen = Screen::Main;
int g_focus[4] = {0, 0, 0, 0};  // Home, Choose Game, Settings, Graphics
Pick g_pick = Pick::None;

std::string g_game;          // UTF-8: the place the game is looked for
bool g_game_chosen = false;  // from the menu or the settings file, not the assets folder
app::GameProbe g_probe{app::GameMatch::None, {}, "looking for the game..."};
std::future<app::GameProbe> g_probing;

void Probe(std::string where) {
    g_game = where;
    g_probe = {app::GameMatch::None, {}, "checking..."};
    g_probing = std::async(std::launch::async, [where] { return app::ProbeGame(app::PathFromUtf8(where)); });
}

bool Busy() { return g_probing.valid() && g_probing.wait_for(std::chrono::seconds(0)) != std::future_status::ready; }

// ---- input ----

bool Key(std::initializer_list<ImGuiKey> keys) {
    for (ImGuiKey k : keys)
        if (ImGui::IsKeyPressed(k, true)) return true;
    return false;
}
bool KeyOnce(std::initializer_list<ImGuiKey> keys) {
    for (ImGuiKey k : keys)
        if (ImGui::IsKeyPressed(k, false)) return true;
    return false;
}

// ---- drawing ----

// a soft glow: one mesh of rings around the centre, its alpha falling as (1 - r)^2 to nothing at the rim and
// blended between rings by the GPU, so there is no edge. About 1,500 vertices, where stacked shapes took tens of
// thousands
void Glow(ImVec2 centre, ImVec2 radius, ImU32 col, float strength) {
    constexpr int kRings = 24, kSeg = 64;
    const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    c.dl->PrimReserve(kSeg * 3 + (kRings - 1) * kSeg * 6, 1 + kRings * kSeg);
    const unsigned base = c.dl->_VtxCurrentIdx;
    c.dl->PrimWriteVtx(centre, uv, Alpha(col, strength));
    for (int r = 1; r <= kRings; r++) {
        const float t = float(r) / kRings, a = strength * (1 - t) * (1 - t);
        for (int k = 0; k < kSeg; k++) {
            const float ang = 6.2831853f * float(k) / kSeg;
            c.dl->PrimWriteVtx({centre.x + radius.x * t * std::cos(ang), centre.y + radius.y * t * std::sin(ang)}, uv,
                               Alpha(col, a));
        }
    }
    auto ring = [&](int r, int k) { return ImDrawIdx(base + 1 + unsigned((r - 1) * kSeg + k % kSeg)); };
    for (int k = 0; k < kSeg; k++) {
        c.dl->PrimWriteIdx(ImDrawIdx(base));
        c.dl->PrimWriteIdx(ring(1, k));
        c.dl->PrimWriteIdx(ring(1, k + 1));
    }
    for (int r = 1; r < kRings; r++)
        for (int k = 0; k < kSeg; k++) {
            const ImDrawIdx a0 = ring(r, k), a1 = ring(r, k + 1), b0 = ring(r + 1, k), b1 = ring(r + 1, k + 1);
            for (ImDrawIdx i : {a0, b0, b1, a0, b1, a1}) c.dl->PrimWriteIdx(i);
        }
}

// Ringside's backdrop: a dark house, a spotlight cone from above, a red glow low at the left and three ropes across
// the lower third, the middle one red. Drawn in window fractions, so it fills any shape.
// light: 1, or less while the exit fades the house to black (its own colours dim; nothing is laid over them)
void DrawBackdrop(float light = 1.0f) {
    const float w = c.win_w, h = c.win_h;
    const ImU32 bg = IM_COL32(int(0x0e * light), int(0x0c * light), int(0x0d * light), 255);
    c.dl->AddRectFilled({0, 0}, {w, h}, bg);
    if (light <= 0) return;
    Glow({w * 0.53f, 0}, {w * 0.23f, h * 0.60f}, kInk, 0.28f * light);
    Glow({w * 0.10f, h * 1.10f}, {w * 0.30f, h * 0.30f}, kBrand2, 0.18f * light);
    Glow({w * 0.95f, h * 0.95f}, {w * 0.30f, h * 0.30f}, kBrand, 0.20f * light);
    const float t = std::max(1.0f, c.S(2));
    c.dl->AddLine({0, h * 380 / 540}, {w, h * 350 / 540}, Alpha(kInk, 0.08f * light), t);
    c.dl->AddLine({0, h * 420 / 540}, {w, h * 392 / 540}, Alpha(kBrand2, 0.35f * light), t);
    c.dl->AddLine({0, h * 460 / 540}, {w, h * 434 / 540}, Alpha(kInk, 0.08f * light), t);
}

void Eyebrow(float x, float y, const std::string& t, ImU32 col = kInkFaint) {
    Tracked(g_title, kEyebrowPx, x, y, col, Upper(t), 0.18f);
}

// a screen's title, with where it sits as a small trail after it
void DrawTitle(const std::string& title, const std::string& crumb = "Home") {
    Text(g_title, kTitlePx, 48, 36, kInk, Upper(title));
    if (!crumb.empty()) Eyebrow(48 + TextWidth(g_title, kTitlePx, Upper(title)) + 14, 62, crumb);
}

// the title lockup on Home: the name in two lines; under it PART, a short red rope and a brass 3
void DrawLockup(float x, float y) {
    Eyebrow(x, y, "Static recompilation");
    const float px = 60, line = px * 0.9f, ny = y + 20;
    Text(g_heavy, px, x, ny, kInk, "PUNCH");
    Text(g_heavy, px, x, ny + line, kInk, "EVENING");
    const float py = ny + 2 * line + 10, npx = 92;
    const float label_y = py + npx * 0.42f;
    Tracked(g_title, 17, x + 2, label_y, kInkFaint, "PART", 0.3f);
    float rx = x + 2;
    for (char k : std::string("PART")) rx += TextWidth(g_title, 17, std::string(1, k)) + 17 * 0.3f;
    rx += 8;
    c.dl->AddRectFilled(c.P(rx, label_y + 9), c.P(rx + 72, label_y + 12), kBrand2, c.S(1.5f));
    Text(g_number, npx, rx + 72 + 12, py, kAccent, "3");
}

struct Hint {
    char button;      // A, B, X, Y, or '<' for left and right
    const char* key;  // the keyboard's key for it, or nullptr
    const char* label;
};

// a click on a hint presses that button: kept here and seen by the next frame's input
char g_click_next = 0, g_click = 0;
bool Clicked(char button) { return g_click == button; }

// a key cap: a rounded pill with a letter, or "<>" for left and right (drawn, the font has no arrows)
float KeyCap(float x, float cy, const std::string& t, bool primary, bool draw = true) {
    const float h = 22, px = 14;
    const bool arrows = t == "<>" || t == "<->";
    const float w = arrows ? 34 : std::max(h, TextWidth(g_title, px, t) + 14);
    if (!draw) return w;
    const ImVec2 a = c.P(x, cy - h / 2), b = c.P(x + w, cy + h / 2);
    c.dl->AddRectFilled(a, b, primary ? kAccent : kRaised, c.S(h / 2));
    if (!primary) c.dl->AddRect(a, b, kHairline, c.S(h / 2), 0, c.S(1));
    const ImU32 ink = primary ? kAccentInk : kInk;
    if (t == "<>") {  // the pad's left and right: two filled triangles
        const float m = x + w / 2;
        c.dl->AddTriangleFilled(c.P(m - 3, cy - 5), c.P(m - 3, cy + 5), c.P(m - 10, cy), ink);
        c.dl->AddTriangleFilled(c.P(m + 3, cy - 5), c.P(m + 3, cy + 5), c.P(m + 10, cy), ink);
    } else if (t == "<->") {  // the keyboard's arrow keys: two line arrows
        const float m = x + w / 2, th = c.S(1.5f);
        c.dl->AddLine(c.P(m - 12, cy), c.P(m - 3, cy), ink, th);
        c.dl->AddLine(c.P(m - 12, cy), c.P(m - 8, cy - 4), ink, th);
        c.dl->AddLine(c.P(m - 12, cy), c.P(m - 8, cy + 4), ink, th);
        c.dl->AddLine(c.P(m + 3, cy), c.P(m + 12, cy), ink, th);
        c.dl->AddLine(c.P(m + 12, cy), c.P(m + 8, cy - 4), ink, th);
        c.dl->AddLine(c.P(m + 12, cy), c.P(m + 8, cy + 4), ink, th);
    } else {
        Text(g_title, px, x + (w - TextWidth(g_title, px, t)) / 2, cy - px * 0.62f, ink, t);
    }
    return w;
}

// The hint band: its own strip at the foot. One hint per action: the pad's button and the keyboard's key side by
// side ("A / Enter"), the action named once underneath. The first hint is the primary action.
bool g_dialog_up = false;  // a dialog draws its own hints; the screen under it draws none
void DrawBar(std::initializer_list<Hint> hints, bool dialog = false) {
    if (g_dialog_up && !dialog) return;
    const float top = c.win_h - c.S(kBand);
    c.dl->AddRectFilled({0, top}, {c.win_w, c.win_h}, Alpha(kBg, 0.7f));
    c.dl->AddLine({0, top}, {c.win_w, top}, kHairline, 1.0f);
    const float cy = (top - c.origin.y) / c.s + 24, ly = cy + 13;  // canvas units
    float x = 48;
    bool first = true;
    for (const Hint& h : hints) {
        const std::string pad = h.button == '<' ? "<>" : std::string(1, h.button);
        const std::string key = h.key ? h.key : "";
        float keys_w = KeyCap(0, 0, pad, false, false);
        if (!key.empty()) keys_w += 14 + KeyCap(0, 0, key, false, false);
        const float label_w = TextWidth(g_medium, kCaptionPx, h.label), w = std::max(keys_w, label_w);
        const ImVec2 ha = c.P(x - 6, cy - 16), hb = c.P(x + w + 6, ly + 16);
        if (h.button != '<' && ImGui::IsMouseHoveringRect(ha, hb, false)) {
            c.dl->AddRectFilled(ha, hb, Alpha(kInk, 0.08f), c.S(6));
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) g_click_next = h.button;
        }
        float kx = x + (w - keys_w) / 2;
        kx += KeyCap(kx, cy, pad, first);
        if (!key.empty()) {
            Text(g_body, kCaptionPx, kx + 4, cy - 8, Alpha(kInkFaint, 0.7f), "/");
            KeyCap(kx + 14, cy, key, first);
        }
        Text(g_medium, kCaptionPx, x + (w - label_w) / 2, ly, kInkFaint, h.label);
        x += w + 28;
        first = false;
    }
}

struct Item {
    std::string label;
    bool enabled = true;
    std::string value;  // a setting's value: shown at the right, changed with left and right
};

enum class Style { Home, Rows };
int g_dir = 1;  // the direction of the last choice: -1 from left, else +1 (A, a click, right)

// Home's menu column (Style::Home) or a panel of setting rows (Style::Rows). Returns the item chosen this frame, or
// -1; a row with a value is also chosen by left and right, and g_dir says which way.
int Menu(int& focus, const std::vector<Item>& items, bool input, Style style = Style::Rows) {
    const bool home = style == Style::Home;
    const float x = 48, w = home ? 380 : 520, step = home ? 40 : 44;
    const float y0 = home ? 262 : 116;
    if (input) {
        auto move = [&](int d) {
            for (size_t n = 0; n < items.size(); n++) {
                focus = int((focus + d + int(items.size())) % int(items.size()));
                if (items[size_t(focus)].enabled) break;
            }
        };
        if (Key({ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp})) move(-1);
        if (Key({ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown})) move(1);
    }
    if (!items[size_t(focus)].enabled)
        for (size_t i = 0; i < items.size(); i++)
            if (items[i].enabled) {
                focus = int(i);
                break;
            }
    int chosen = -1;
    g_dir = 1;
    for (size_t i = 0; input && i < items.size(); i++) {
        const float y = y0 + float(i) * step;
        if (!items[i].enabled || !ImGui::IsMouseHoveringRect(c.P(x, y), c.P(x + w, y + step - 4), false)) continue;
        if (ImGui::GetIO().MouseDelta.x != 0 || ImGui::GetIO().MouseDelta.y != 0) focus = int(i);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) focus = chosen = int(i);
    }
    if (!home) {
        const float ph = float(items.size()) * step + 16;
        c.dl->AddRectFilled(c.P(x - 10, y0 - 10), c.P(x + w + 10, y0 - 10 + ph), kSurface, c.S(12));
        c.dl->AddRect(c.P(x - 10, y0 - 10), c.P(x + w + 10, y0 - 10 + ph), kHairline, c.S(12), 0, c.S(1));
    }
    for (size_t i = 0; i < items.size(); i++) {
        const float y = y0 + float(i) * step;
        const bool f = focus == int(i);
        const ImVec2 a = c.P(x, y), b = c.P(x + w, y + step - 4);
        if (f) {
            c.dl->AddRectFilled(a, b, kRaised, c.S(6));
            c.dl->AddRect(a, b, Alpha(kAccent, 0.25f), c.S(6), 0, c.S(1));
            c.dl->AddRectFilled(c.P(x, y + 8), c.P(x + 4, y + step - 12), kAccent, c.S(2));
        }
        const ImU32 col = !items[i].enabled ? Alpha(kInkFaint, 0.45f) : f ? kInk : home ? kInkFaint : kInk;
        if (home) {
            Text(g_title, kMenuPx, x + (f ? 24 : 16), y + (step - 4 - kMenuPx) / 2 - 1, col, Upper(items[i].label));
            continue;
        }
        const float ty = y + (step - 4 - kRowPx) / 2 - 1;
        Text(g_medium, kRowPx, x + 20, ty, col, items[i].label);
        if (!items[i].value.empty()) {
            const std::string& v = items[i].value;
            const float vw = TextWidth(g_medium, kRowPx, v), vx = x + w - 20 - vw - (f ? 18 : 0);
            Text(g_medium, kRowPx, vx, ty, f ? kAccent : kInkFaint, v);
            if (f) {
                const float cy = y + (step - 4) / 2;
                c.dl->AddTriangleFilled(c.P(vx - 8, cy - 5), c.P(vx - 8, cy + 5), c.P(vx - 15, cy), kInkFaint);
                c.dl->AddTriangleFilled(c.P(x + w - 30, cy - 5), c.P(x + w - 30, cy + 5), c.P(x + w - 23, cy), kInkFaint);
            }
        }
    }
    if (input && chosen < 0 &&
        (KeyOnce({ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_Space, ImGuiKey_GamepadFaceDown}) || Clicked('A')))
        chosen = focus;
    if (input && chosen < 0 && !items[size_t(focus)].value.empty()) {
        if (Key({ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft})) chosen = focus, g_dir = -1;
        else if (Key({ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight})) chosen = focus;
    }
    if (chosen >= 0 && !items[size_t(chosen)].enabled) chosen = -1;
    return chosen;
}

bool Back(bool input) {
    return input && (KeyOnce({ImGuiKey_Escape, ImGuiKey_Backspace, ImGuiKey_GamepadFaceRight}) || Clicked('B'));
}

// the panel at the right: a small heading and lines of text; bold lines are the facts, plain ones explain
struct Line {
    std::string text;
    ImU32 col = kInkFaint;
    bool bold = false;
};

void Panel(const std::string& heading, const std::vector<Line>& lines, float x = 600, float w = 312) {
    const float pad = 22, wrap = w - 2 * pad, top_limit = 96;
    float h = pad + 22;
    for (const Line& l : lines) {
        if (l.text.empty()) h += 8;
        else h += WrappedHeight(l.bold ? g_medium : g_body, l.bold ? 18 : kBodyPx, l.text, wrap) + 6;
    }
    h = std::min(h + pad - 6, kPanelBottom - top_limit);
    const float y = kPanelBottom - h;
    c.dl->AddRectFilled(c.P(x + 4, y + 14), c.P(x + w + 4, y + h + 18), IM_COL32(0, 0, 0, 80), c.S(14));
    c.dl->AddRectFilled(c.P(x, y), c.P(x + w, y + h), kSurface, c.S(12));
    c.dl->AddRect(c.P(x, y), c.P(x + w, y + h), kHairline, c.S(12), 0, c.S(1));
    Eyebrow(x + pad, y + pad - 2, heading);
    float ty = y + pad + 22;
    for (const Line& l : lines) {
        if (l.text.empty()) {
            ty += 8;
            continue;
        }
        ImFont* f = l.bold ? g_medium : g_body;
        const float px = l.bold ? 18 : kBodyPx;
        const float lh = WrappedHeight(f, px, l.text, wrap);
        if (ty + lh > y + h - pad + 4) {
            Text(g_body, kBodyPx, x + pad, ty, kInkFaint, "...");
            break;
        }
        Text(f, px, x + pad, ty, l.col == kInkFaint && l.bold ? kInk : l.col, l.text, wrap);
        ty += lh + 6;
    }
}

// "Saved": shown at the top right for a moment after a setting changes
double g_saved_at = -10;
void DrawToast() {
    const double age = ImGui::GetTime() - g_saved_at;
    if (age > 1.6) return;
    const float a = age < 1.2 ? 1.0f : float((1.6 - age) / 0.4);
    const float w = 92, h = 30, x = kW - 48 - w, y = 36;
    c.dl->AddRectFilled(c.P(x, y), c.P(x + w, y + h), Alpha(kRaised, a), c.S(6));
    c.dl->AddRect(c.P(x, y), c.P(x + w, y + h), Alpha(kHairline, a), c.S(6), 0, c.S(1));
    const float th = c.S(2);
    c.dl->AddLine(c.P(x + 14, y + 15), c.P(x + 19, y + 20), Alpha(kGood, a), th);
    c.dl->AddLine(c.P(x + 19, y + 20), c.P(x + 28, y + 10), Alpha(kGood, a), th);
    Text(g_medium, 14, x + 38, y + 6, Alpha(kInk, a), "Saved");
}

std::string ShortPath(const std::string& p) {
    fs::path path = app::PathFromUtf8(p);
    std::string name = app::Utf8(path.filename());
    std::string parent = app::Utf8(path.parent_path());
    if (parent.size() > 44) parent = "..." + parent.substr(parent.size() - 41);
    return name + "  (" + parent + ")";
}

std::vector<Line> GameLines() {
    std::vector<Line> l;
    if (g_game.empty()) {
        l.push_back({"No game chosen yet.", kBad, true});
        l.push_back({"Choose your disc image (.iso or .xiso), the folder of an extracted game, or its default.xbe."});
        return l;
    }
    switch (g_probe.match) {
    case app::GameMatch::This: l.push_back({"Ready: " + g_probe.what, kGood, true}); break;
    case app::GameMatch::Other: l.push_back({"A different release of the game", kWarn, true}); break;
    case app::GameMatch::Incomplete: l.push_back({"The game's data files are missing", kWarn, true}); break;
    case app::GameMatch::None: l.push_back({Busy() ? "Checking..." : "No game found here", Busy() ? kInk : kBad, true}); break;
    }
    l.push_back({ShortPath(app::Utf8(g_probe.name.empty() ? app::PathFromUtf8(g_game) : g_probe.name))});
    if (g_probe.match == app::GameMatch::Other)
        l.push_back({"This build was made from the USA release, and another will most likely crash."});
    if (g_probe.match == app::GameMatch::Incomplete)
        l.push_back({"Only default.xbe is here. Choose the disc image instead, or extract all of the disc's files."});
    if (g_probe.match == app::GameMatch::None && !Busy())
        l.push_back({"Choose Game finds it: a disc image (.iso), an extracted folder, or default.xbe."});
    return l;
}

// ---- settings ----

bool D3D12Chosen() { return app::Get().renderer == "d3d12"; }
std::string OnOff(bool on) { return on ? "On" : "Off"; }
bool Locked30() { return app::Get().frame_lock == 30; }

// Settings are written to settings.toml as soon as one changes, so a change holds however the menu is left (Play,
// Exit or closing the window). The game reads them when it starts.
void SaveNow(const std::string& what) {
    app::Save();
    LOGI("launcher: %s, saved", what.c_str());
    g_saved_at = ImGui::GetTime();
}

const std::vector<uint32_t> kScales = {50, 67, 75, 100, 125, 150, 200};
const std::vector<uint32_t> kAniso = {0, 2, 4, 8, 16};

std::string DisplayName() {
    switch (app::Get().display_mode) {
    case app::DisplayMode::Fullscreen: return "Fullscreen";
    case app::DisplayMode::Windowed: return "Window";
    default: return "Borderless";
    }
}
// the size the game is drawn at for a render scale: the output's pixel height times the scale, at the shape of the
// picture the game draws (16:9 at full width on a widescreen output, else 4:3), rounded to even as the renderer does
std::string ScaleSize(uint32_t percent) {
    const app::Mode px = app::OutputPixels();
    const uint32_t h = uint32_t(px.height * (percent / 100.0f) + 0.5f) & ~1u;
    const float aspect = app::Widescreen() ? 16.0f / 9.0f : 4.0f / 3.0f;
    const uint32_t w = uint32_t(h * aspect + 0.5f) & ~1u;
    return std::to_string(w) + " \xC3\x97 " + std::to_string(h);  // U+00D7, in the fonts
}
std::string ScaleName(uint32_t percent) { return std::to_string(percent) + "% (" + ScaleSize(percent) + ")"; }
// aspect_ratio: auto follows the output (16:9 on a widescreen one, else 4:3); 16:9 and 4:3 set it. Other values from
// the settings file are shown as they are, and the next change goes back to Auto.
std::string ShapeName() {
    const std::string& a = app::Get().aspect_ratio;
    if (a == "auto") return std::string("Auto (") + (app::Widescreen() ? "16:9" : "4:3") + ")";
    return a;
}
void StepShape() {
    static const char* kShapes[] = {"auto", "16:9", "4:3"};
    std::string& a = app::Get().aspect_ratio;
    int i = 0;
    while (i < 3 && a != kShapes[i]) i++;
    a = kShapes[i == 3 ? 0 : (i + 3 + g_dir) % 3];
}
// anti-aliasing is one row: Off, 2x, 4x and 8x MSAA, or Temporal (they exclude each other)
int AaIndex() {
    const app::Settings& st = app::Get();
    if (st.temporal_upscaling) return 4;
    return st.msaa >= 8 ? 3 : st.msaa >= 4 ? 2 : st.msaa >= 2 ? 1 : 0;
}
std::string AaName() {
    static const char* kNames[] = {"Off", "2x MSAA", "4x MSAA", "8x MSAA", "Temporal"};
    return kNames[AaIndex()];
}
void StepAa() {
    static const uint32_t kMsaa[] = {0, 2, 4, 8};
    app::Settings& st = app::Get();
    const int i = (AaIndex() + 5 + g_dir) % 5;
    st.temporal_upscaling = i == 4;
    st.msaa = i == 4 ? 0 : kMsaa[i];
}
std::string AnisoName() { const uint32_t a = app::Get().aniso; return a >= 2 ? std::to_string(a) + "x" : "Game default"; }

const Line kSavedNote{"Saved as soon as you change it, and used when you press Play."};

// the value before or after cur in a list, in the direction of the last choice
uint32_t StepOf(const std::vector<uint32_t>& list, uint32_t cur, uint32_t fallback) {
    for (size_t i = 0; i < list.size(); i++)
        if (list[i] == cur) return list[(i + list.size() + size_t(g_dir)) % list.size()];
    return fallback;
}

// ---- screens ----

// Display mode, picture shape, render scale, anti-aliasing, texture filtering and v-sync
void GraphicsScreen(bool input) {
    DrawTitle("Graphics");
    app::Settings& st = app::Get();
    std::vector<Item> items = {{"Display mode", true, DisplayName()},
                               {"Picture shape", true, ShapeName()},
                               {"Render scale", true, ScaleName(st.render_percent)},
                               {"Anti-aliasing", true, AaName()},
                               {"Texture filtering", true, AnisoName()},
                               {"V-sync", true, OnOff(st.vsync)}};
    enum { kDisplay, kShape, kScale, kAa, kAnisoRow, kVsync };
    const int chosen = Menu(g_focus[3], items, input);
    switch (g_focus[3]) {
    case kDisplay:
        Panel("Display mode", {{DisplayName(), kInk, true}, {""},
                               {"Borderless fills the screen in a window without edges and switches away quickly. "
                                "Fullscreen takes over the display. Window opens a resizable window."},
                               {""}, kSavedNote});
        break;
    case kShape:
        Panel("Picture shape", {{ShapeName() + (st.aspect_ratio == "auto" ? " (default)" : ""), kInk, true}, {""},
                                {"Auto plays widescreen on a widescreen display and 4:3 on an older, squarer one. "
                                 "4:3 is the original framing, with bars at the sides. 16:9 plays widescreen on any "
                                 "display."},
                                {""}, kSavedNote});
        break;
    case kScale:
        Panel("Render scale", {{ScaleSize(st.render_percent), kInk, true}, {""},
                               {"The game is drawn at this size, a share of your screen's height, then fitted to it. "
                                "100% matches your display. Higher is sharper and costs more of the graphics card; "
                                "lower is faster."},
                               {""}, kSavedNote});
        break;
    case kAa:
        if (st.temporal_upscaling)
            Panel("Anti-aliasing", {{"Temporal", kInk, true}, {""},
                                    {"Draws " + ScaleSize(st.render_percent) + " and builds " + ScaleSize(100) +
                                     " over several frames, with smooth edges. With a render scale below 100% it "
                                     "comes out close to the full size."},
                                    {""}, kSavedNote});
        else
            Panel("Anti-aliasing", {{AaName() + (st.msaa < 2 ? " (default)" : ""), kInk, true}, {""},
                                    {"Smooths jagged edges and keeps thin lines such as the ring ropes from breaking "
                                     "up. 4x is a good balance; 8x costs more. Off is the original look."},
                                    {""}, kSavedNote});
        break;
    case kAnisoRow:
        Panel("Texture filtering", {{AnisoName() + (st.aniso < 2 ? " (default)" : ""), kInk, true}, {""},
                                    {"Sharpens textures seen at a low angle, such as the canvas and the crowd. It costs "
                                     "very little. Game default keeps the game's own filtering."},
                                    {""}, kSavedNote});
        break;
    default:
        Panel("V-sync", {{st.vsync ? "On (default)" : "Off", kInk, true}, {""},
                         {"On shows each frame in step with your display, so the picture never tears. Off can tear, "
                          "for a little less input delay."},
                         {""}, kSavedNote});
        break;
    }
    DrawBar({{'<', "<->", "Change"}, {'B', "Esc", "Back"}});
    switch (chosen) {
    case kDisplay: {
        static const app::DisplayMode kModes[] = {app::DisplayMode::Borderless, app::DisplayMode::Fullscreen,
                                                  app::DisplayMode::Windowed};
        int i = 0;
        while (i < 2 && kModes[i] != st.display_mode) i++;
        st.display_mode = kModes[(i + 3 + g_dir) % 3];
        SaveNow("display " + DisplayName());
        break;
    }
    case kShape: StepShape(); SaveNow("picture shape " + ShapeName()); break;
    case kScale: st.render_percent = StepOf(kScales, st.render_percent, 100); SaveNow("render scale " + ScaleName(st.render_percent)); break;
    case kAa: StepAa(); SaveNow("anti-aliasing " + AaName()); break;
    case kAnisoRow: st.aniso = StepOf(kAniso, st.aniso, 0); SaveNow("texture filtering " + AnisoName()); break;
    case kVsync: st.vsync = !st.vsync; SaveNow("v-sync " + OnOff(st.vsync)); break;
    default: break;
    }
    if (Back(input)) g_screen = Screen::Main;
}

// The renderer (Windows only: Vulkan, the default, or Direct3D 12), the frame rate (60, or 30 by showing every
// second frame), the frame rate counter, texture packs and texture dumps
void SettingsScreen(bool input) {
    DrawTitle("Settings");
    app::Settings& st = app::Get();
    std::vector<Item> items;
#if defined(_WIN32)
    const int kRenderer = int(items.size());
    items.push_back({"Renderer", true, D3D12Chosen() ? "Direct3D 12" : "Vulkan"});
#else
    const int kRenderer = -2;  // never a menu index, nor Menu's -1 for "nothing chosen"
#endif
    const int kLock = int(items.size());
    items.push_back({"Frame rate", true, Locked30() ? "30" : "60"});
    const int kFps = int(items.size());
    items.push_back({"Frame rate counter", true, OnOff(g_show_fps)});
    const int kPack = int(items.size());
    items.push_back({"Texture pack", true, OnOff(st.texture_pack)});
    const int kDump = int(items.size());
    items.push_back({"Dump textures", true, OnOff(st.texture_dump)});
    const int chosen = Menu(g_focus[2], items, input);
    if (g_focus[2] == kRenderer)
        Panel("Renderer", {{D3D12Chosen() ? "Direct3D 12" : "Vulkan (default)", kInk, true}, {""},
                           {"Vulkan is the tested renderer. Direct3D 12 draws the same game and is there for "
                            "graphics drivers that do better with it."},
                           {""}, {"If the chosen renderer can't start, the game uses the other one."}, {""}, kSavedNote});
    else if (g_focus[2] == kLock)
        Panel("Frame rate", {{Locked30() ? "30" : "60 (default)", kInk, true}, {""},
                             {"At 30 the game still runs at full speed and only every second frame is drawn, which "
                              "halves the work for the graphics card. Use it if the game can't hold 60."},
                             {""}, kSavedNote});
    else if (g_focus[2] == kFps)
        Panel("Frame rate counter", {{g_show_fps ? "On" : "Off (default)", kInk, true}, {""},
                                     {"Shows a small frame rate readout in the top right corner of the game."},
                                     {""}, kSavedNote});
    else if (g_focus[2] == kPack)
        Panel("Texture pack", {{st.texture_pack ? "On" : "Off (default)", kInk, true}, {""},
                               {"Draws replacement images from the textures folder in place of the game's own, where a "
                                "pack has one."},
                               {""}, kSavedNote});
    else
        Panel("Dump textures", {{st.texture_dump ? "On" : "Off (default)", kInk, true}, {""},
                                {"Writes each of the game's textures to textures/dump as it is first drawn, for making "
                                 "a pack. Leave it off to play."},
                                {""}, kSavedNote});
    DrawBar({{'<', "<->", "Change"}, {'B', "Esc", "Back"}});
    if (chosen == kRenderer) {
        st.renderer = D3D12Chosen() ? "vulkan" : "d3d12";
        SaveNow("renderer " + st.renderer);
    } else if (chosen == kLock) {
        st.frame_lock = Locked30() ? 60 : 30;
        SaveNow(std::string("frame rate ") + (Locked30() ? "30" : "60"));
    } else if (chosen == kFps) {
        g_show_fps = !g_show_fps;
        SaveNow("frame rate counter " + OnOff(g_show_fps));
    } else if (chosen == kPack) {
        st.texture_pack = !st.texture_pack;
        SaveNow("texture pack " + OnOff(st.texture_pack));
    } else if (chosen == kDump) {
        st.texture_dump = !st.texture_dump;
        SaveNow("texture dump " + OnOff(st.texture_dump));
    }
    if (Back(input)) g_screen = Screen::Main;
}

// Exit: a confirm, then a short fade to black, then the menu closes (the design's exit sequence). The confirm stands
// alone on the backdrop, and the fade dims the backdrop's own colours: nothing translucent is laid over the screen.
// (On Windows' GPU renderers translucent layers leave the window's alpha below opaque; the screen is unaffected, but
// a capture that keeps alpha shows the see-through pixels as white.)
enum class Leaving { No, Asking, Fading };
Leaving g_leaving = Leaving::No;
int g_leave_focus = 0;  // 0 Exit, 1 Stay
double g_fade_from = 0;
int g_asked_frame = -1;  // the frame the confirm opened: the press that opened it doesn't answer it

// the confirm over the current screen; true while it is up
bool ExitDialog(app::Launcher& l, bool input) {
    if (g_leaving == Leaving::No) return false;
    input = input && ImGui::GetFrameCount() != g_asked_frame;
    if (g_leaving == Leaving::Fading) {
        if (ImGui::GetTime() - g_fade_from >= 0.5) l.Quit();
        return true;
    }
    const float w = 400, h = 170, x = (kW - w) / 2, y = (kH - kBand - h) / 2;
    c.dl->AddRectFilled(c.P(x + 4, y + 14), c.P(x + w + 4, y + h + 18), IM_COL32(0, 0, 0, 80), c.S(14));
    c.dl->AddRectFilled(c.P(x, y), c.P(x + w, y + h), kSurface, c.S(12));
    c.dl->AddRect(c.P(x, y), c.P(x + w, y + h), kHairline, c.S(12), 0, c.S(1));
    Text(g_title, 30, x + 28, y + 24, kInk, "LEAVE THE GAME?");
    Text(g_body, kBodyPx, x + 28, y + 62, kInkFaint, "Your settings are already saved.");
    const char* labels[2] = {"EXIT", "STAY"};
    float bx = x + 28;
    int chosen = -1;
    for (int i = 0; i < 2; i++) {
        const float bw = 110, by = y + 104, bh = 40;
        const bool f = g_leave_focus == i;
        // the mouse moves the focus only when it moves, so a pointer resting on a button doesn't take it
        if (input && ImGui::IsMouseHoveringRect(c.P(bx, by), c.P(bx + bw, by + bh), false)) {
            const ImVec2 d = ImGui::GetIO().MouseDelta;
            if (d.x != 0 || d.y != 0) g_leave_focus = i;
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) chosen = i;
        }
        c.dl->AddRectFilled(c.P(bx, by), c.P(bx + bw, by + bh), f ? kAccent : kRaised, c.S(6));
        if (!f) c.dl->AddRect(c.P(bx, by), c.P(bx + bw, by + bh), kHairline, c.S(6), 0, c.S(1));
        Text(g_title, 20, bx + (bw - TextWidth(g_title, 20, labels[i])) / 2, by + 9, f ? kAccentInk : kInk, labels[i]);
        bx += bw + 12;
    }
    DrawBar({{'A', "Enter", "Choose"}, {'B', "Esc", "Stay"}}, true);
    if (input) {
        if (Key({ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadLStickLeft})) g_leave_focus = 0;
        if (Key({ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickRight})) g_leave_focus = 1;
        if (KeyOnce({ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_Space, ImGuiKey_GamepadFaceDown}) || Clicked('A'))
            chosen = g_leave_focus;
        if (Back(input)) chosen = 1;
    }
    if (chosen == 0) {
        g_leaving = Leaving::Fading;
        g_fade_from = ImGui::GetTime();
    } else if (chosen == 1) {
        g_leaving = Leaving::No;
    }
    return true;
}

void MainScreen(app::Launcher& l, bool input) {
    DrawLockup(48, 40);
    std::vector<Item> items = {{"Play", g_probe.match != app::GameMatch::None || Busy()}, {"Choose Game"}, {"Settings"},
                               {"Graphics"}, {"Exit"}};
    enum { kPlay, kGame, kSettings, kGraphics, kExit };
    const int chosen = Menu(g_focus[0], items, input, Style::Home);
    const float px = 488, pw = 424;
    const app::Settings& st = app::Get();
    switch (g_focus[0]) {
    case kPlay: {
        std::vector<Line> lines = GameLines();
        lines.push_back({""});
        lines.push_back({DisplayName() + " \xC2\xB7 " + ScaleSize(st.render_percent), kInk, true});
        lines.push_back({"Anti-aliasing " + AaName() + " \xC2\xB7 Frame rate " + (Locked30() ? "30" : "60")});
        lines.push_back({""});
        lines.push_back({"To quit from the game: hold L + R + Back + Start on its main menu."});
        Panel("Ready to play", lines, px, pw);
        break;
    }
    case kGame: Panel("Game", GameLines(), px, pw); break;
    case kSettings: {
        std::vector<Line> lines;
#if defined(_WIN32)
        lines.push_back({std::string("Renderer: ") + (D3D12Chosen() ? "Direct3D 12" : "Vulkan"), kInk, true});
#endif
        lines.push_back({std::string("Frame rate: ") + (Locked30() ? "30" : "60"), kInk, true});
        lines.push_back({"Frame rate counter: " + OnOff(g_show_fps), kInk, true});
        lines.push_back({"Texture pack: " + OnOff(st.texture_pack), kInk, true});
        lines.push_back({""});
        lines.push_back({"The frame rate, its counter and texture packs."});
        Panel("Settings", lines, px, pw);
        break;
    }
    case kGraphics:
        Panel("Graphics", {{"Display: " + DisplayName(), kInk, true}, {"Picture shape: " + ShapeName(), kInk, true},
                           {"Render scale: " + ScaleName(st.render_percent), kInk, true},
                           {"Anti-aliasing: " + AaName(), kInk, true}, {"Texture filtering: " + AnisoName(), kInk, true},
                           {"V-sync: " + OnOff(st.vsync), kInk, true}},
              px, pw);
        break;
    default: Panel("Exit", {{"Close without starting the game."}}, px, pw); break;
    }
    DrawBar({{'A', "Enter", "Select"}});
    switch (chosen) {
    case kPlay:
        // a game found only in the assets folder stays found that way; a chosen one is remembered
        app::Get().game = g_game_chosen ? g_game : std::string();
        app::Save();
        l.Play();
        break;
    case kGame: g_screen = Screen::Game; break;
    case kSettings: g_screen = Screen::Settings; break;
    case kGraphics: g_screen = Screen::Graphics; break;
    case kExit: g_leaving = Leaving::Asking, g_leave_focus = 0, g_asked_frame = ImGui::GetFrameCount(); break;
    default: break;
    }
}

// ---- the file browser: every pick works from a pad; the system's dialog stays one button away ----

struct Entry {
    enum Kind { Choose, Up, Folder, File, Place } kind;
    std::string label;
    fs::path path;
};

struct Browser {
    bool places = false;  // the list of starting places rather than a folder
    fs::path dir;
    std::vector<Entry> entries;
    int focus = 0, top = 0;
    std::string error;
} g_br;

fs::path g_last_dir;  // this session: the last folder a game was chosen in

fs::path HomeDir() {
    for (const char* v : {"USERPROFILE", "HOME"})
        if (const char* h = std::getenv(v); h && *h) return app::PathFromUtf8(h);
    return {};
}

bool IsGameFile(const fs::path& p) {
    const std::string ext = Upper(app::Utf8(p.extension()));
    return ext == ".ISO" || ext == ".XISO" || ext == ".XBE";
}

void LoadPlaces() {
    g_br.places = true;
    g_br.error.clear();
    g_br.entries.clear();
    std::error_code ec;
    auto add = [&](const std::string& label, const fs::path& p) {
        if (p.empty() || !fs::is_directory(p, ec)) return;
        for (const Entry& e : g_br.entries)
            if (e.path == p) return;
        g_br.entries.push_back({Entry::Place, label, p});
    };
    if (!g_last_dir.empty()) add("Last Folder Used", g_last_dir);
    if (!g_game.empty()) {
        const fs::path gp = app::PathFromUtf8(g_game);
        add("Where Your Game Is", fs::is_directory(gp, ec) ? gp : gp.parent_path());
    }
    const fs::path home = HomeDir();
    add("Home", home);
    for (const char* sub : {"Desktop", "Documents", "Downloads", "Games"}) add(sub, home / sub);
    add("This Program's Folder", app::ExeDir());
#if defined(_WIN32)
    // drive letters from the system's list, without touching the media: probing an empty card reader or a
    // disconnected network drive can block for seconds. Network drives are listed, not checked.
    const DWORD drives = GetLogicalDrives();
    for (int d = 0; d < 26; d++) {
        if (!(drives & (1u << d))) continue;
        const wchar_t root[] = {wchar_t(L'A' + d), L':', L'\\', 0};
        const UINT type = GetDriveTypeW(root);
        if (type == DRIVE_NO_ROOT_DIR || type == DRIVE_UNKNOWN) continue;
        const std::string letter = std::string(1, char('A' + d)) + ":";
        const char* kind = type == DRIVE_REMOTE      ? "Network "
                           : type == DRIVE_REMOVABLE ? "Removable "
                           : type == DRIVE_CDROM     ? "Disc "
                                                     : "Drive ";
        g_br.entries.push_back({Entry::Place, kind + letter, fs::path(root)});
    }
#else
    // removable and other mounted drives, then the whole file system
    const char* user = std::getenv("USER");
    for (const fs::path base : {fs::path("/run/media") / app::PathFromUtf8(user ? user : ""), fs::path("/media"), fs::path("/mnt")})
        for (const auto& e : fs::directory_iterator(base, fs::directory_options::skip_permission_denied, ec))
            if (e.is_directory(ec)) add("Drive " + app::Utf8(e.path().filename()), e.path());
    add("Computer (/)", fs::path("/"));
#endif
    g_br.focus = g_br.top = 0;
}

void LoadDir(const fs::path& dir) {
    g_br.places = false;
    g_br.dir = dir;
    g_br.error.clear();
    g_br.entries.clear();
    g_br.entries.push_back({Entry::Choose, "Use This Folder", dir});
    {
        const fs::path parent = dir.parent_path();
        const bool top = parent.empty() || parent == dir;
        std::string pname = top ? std::string() : app::Utf8(parent.filename());
        if (!top && pname.empty()) pname = app::Utf8(parent);  // a drive or /
        g_br.entries.push_back({Entry::Up, top ? "Up to Places" : "Up to " + pname, top ? fs::path() : parent});
    }
    std::vector<Entry> folders, files;
    std::error_code ec;
    fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
    if (ec) g_br.error = "This folder cannot be opened.";
    for (; !ec && it != end; it.increment(ec)) {
        std::error_code ec2;
        const std::string name = app::Utf8(it->path().filename());
        if (name.empty() || name[0] == '.' || name[0] == '$') continue;  // hidden and system entries
        if (it->is_directory(ec2)) folders.push_back({Entry::Folder, name, it->path()});
        else if (it->is_regular_file(ec2) && IsGameFile(it->path())) files.push_back({Entry::File, name, it->path()});
    }
    auto by_name = [](const Entry& a, const Entry& b) { return Upper(a.label) < Upper(b.label); };
    std::sort(folders.begin(), folders.end(), by_name);
    std::sort(files.begin(), files.end(), by_name);
    for (auto* v : {&folders, &files}) g_br.entries.insert(g_br.entries.end(), v->begin(), v->end());
    g_br.focus = g_br.top = 0;
}

void OpenBrowser() {
    g_screen = Screen::Browse;
    fs::path start = g_last_dir;
    std::error_code ec;
    if (start.empty() && !g_game.empty()) {
        const fs::path gp = app::PathFromUtf8(g_game);
        start = fs::is_directory(gp, ec) ? gp : gp.parent_path();
    }
    if (!start.empty() && fs::is_directory(start, ec)) LoadDir(start);
    else LoadPlaces();
}

void Chosen(const fs::path& path) {
    std::error_code ec;
    g_last_dir = fs::is_directory(path, ec) ? path : path.parent_path();
    g_game_chosen = true;
    Probe(app::Utf8(path));
    g_screen = Screen::Game;
}

std::string Fit(ImFont* f, float px, std::string t, float w) {
    if (TextWidth(f, px, t) <= w) return t;
    while (!t.empty() && TextWidth(f, px, t + "...") > w) t.pop_back();
    return t + "...";
}

// the strip above the list: where the browser is, as a trail of folders; a click on one goes there
void Location(bool input) {
    const float x0 = 48, y = 100, h = 32, x1 = 568;
    c.dl->AddRectFilled(c.P(x0, y), c.P(x1, y + h), kSurface, c.S(6));
    c.dl->AddRect(c.P(x0, y), c.P(x1, y + h), kHairline, c.S(6), 0, c.S(1));
    if (g_br.places) {
        Eyebrow(x0 + 14, y + 9, "Places");
        return;
    }
    std::vector<std::pair<std::string, fs::path>> trail;
    for (fs::path p = g_br.dir;; p = p.parent_path()) {
        std::string name = app::Utf8(p.filename());
        if (name.empty()) name = app::Utf8(p);  // the root: C:\ or /
        trail.insert(trail.begin(), {name, p});
        if (p.parent_path().empty() || p.parent_path() == p) break;
    }
    const std::string sep = "  >  ";
    const float px = kBodyPx, room = x1 - x0 - 28;
    size_t first = trail.size() - 1;
    float used = TextWidth(g_medium, px, Fit(g_medium, px, trail.back().first, room));
    while (first > 0) {
        const float add = TextWidth(g_body, px, trail[first - 1].first + sep);
        if (used + add + TextWidth(g_body, px, "...  >  ") > room) break;
        used += add;
        first--;
    }
    float tx = x0 + 14;
    if (first > 0) {
        Text(g_body, px, tx, y + 6, kInkFaint, "..." + sep);
        tx += TextWidth(g_body, px, "..." + sep);
    }
    for (size_t i = first; i < trail.size(); i++) {
        const bool last = i + 1 == trail.size();
        const std::string name = last ? Fit(g_medium, px, trail[i].first, x1 - 14 - tx) : trail[i].first;
        ImFont* f = last ? g_medium : g_body;
        const float tw = TextWidth(f, px, name);
        const bool hover = input && !last && ImGui::IsMouseHoveringRect(c.P(tx - 4, y + 2), c.P(tx + tw + 4, y + h - 2), false);
        if (hover) c.dl->AddRectFilled(c.P(tx - 4, y + 4), c.P(tx + tw + 4, y + h - 4), Alpha(kInk, 0.08f), c.S(4));
        Text(f, px, tx, y + 6, last || hover ? kInk : kInkFaint, name);
        tx += tw;
        if (!last) {
            Text(g_body, px, tx, y + 6, Alpha(kInkFaint, 0.7f), sep);
            tx += TextWidth(g_body, px, sep);
        }
        if (hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            LoadDir(trail[i].second);
            return;
        }
    }
}

void BrowserScreen(app::Launcher& l, bool input) {
    DrawTitle("Choose Game", "Home \xC2\xB7 Choose Game");
    Location(input);  // first: a click there loads another folder before the list is counted
    const float x = 48, y0 = 146, row = 34, w = 520;
    const int rows = 9, n = int(g_br.entries.size());
    if (input && n > 0) {
        if (Key({ImGuiKey_UpArrow, ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadLStickUp})) g_br.focus = (g_br.focus + n - 1) % n;
        if (Key({ImGuiKey_DownArrow, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickDown})) g_br.focus = (g_br.focus + 1) % n;
        if (Key({ImGuiKey_PageUp, ImGuiKey_GamepadL1, ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft}))
            g_br.focus = std::max(0, g_br.focus - (rows - 1));
        if (Key({ImGuiKey_PageDown, ImGuiKey_GamepadR1, ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight}))
            g_br.focus = std::min(n - 1, g_br.focus + (rows - 1));
        if (KeyOnce({ImGuiKey_Home})) g_br.focus = 0;
        if (KeyOnce({ImGuiKey_End})) g_br.focus = n - 1;
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0) g_br.top = std::clamp(g_br.top - int(wheel * 3), 0, std::max(0, n - rows));
    }
    if (g_br.focus < g_br.top) g_br.top = g_br.focus;
    if (g_br.focus >= g_br.top + rows) g_br.top = g_br.focus - rows + 1;
    int chosen = -1;
    for (int i = g_br.top; input && i < std::min(n, g_br.top + rows); i++) {
        const float y = y0 + float(i - g_br.top) * row;
        if (!ImGui::IsMouseHoveringRect(c.P(x - 12, y - 2), c.P(x + w, y + row - 6), false)) continue;
        if (ImGui::GetIO().MouseDelta.x != 0 || ImGui::GetIO().MouseDelta.y != 0) g_br.focus = i;
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) g_br.focus = chosen = i;
    }
    for (int i = g_br.top; i < std::min(n, g_br.top + rows); i++) {
        const Entry& e = g_br.entries[size_t(i)];
        const float y = y0 + float(i - g_br.top) * row;
        const ImVec2 a = c.P(x - 12, y - 2), b = c.P(x + w, y + row - 6);
        const bool f = g_br.focus == i;
        if (f) {
            c.dl->AddRectFilled(a, b, kRaised, c.S(6));
            c.dl->AddRect(a, b, Alpha(kAccent, 0.25f), c.S(6), 0, c.S(1));
            c.dl->AddRectFilled(c.P(x - 12, y + 4), c.P(x - 8, y + row - 12), kAccent, c.S(2));
        }
        const ImU32 col = e.kind == Entry::Choose ? kAccent : f ? kInk : Alpha(kInk, 0.85f);
        // a small mark for the kind: folder tab, page, arrow
        const float ix = x + 2, iy = y + 5;
        if (e.kind == Entry::Folder || e.kind == Entry::Place) {
            c.dl->AddRectFilled(c.P(ix, iy + 4), c.P(ix + 24, iy + 20), col, c.S(2));
            c.dl->AddRectFilled(c.P(ix, iy), c.P(ix + 10, iy + 6), col, c.S(1));
        } else if (e.kind == Entry::File) {
            c.dl->AddRect(c.P(ix + 4, iy - 1), c.P(ix + 20, iy + 21), col, c.S(1), 0, c.S(2));
        } else if (e.kind == Entry::Up) {
            c.dl->AddTriangleFilled(c.P(ix + 12, iy - 1), c.P(ix + 2, iy + 12), c.P(ix + 22, iy + 12), col);
            c.dl->AddRectFilled(c.P(ix + 8, iy + 12), c.P(ix + 16, iy + 21), col);
        } else {
            c.dl->AddCircleFilled(c.P(ix + 12, iy + 10), c.S(9), col);
        }
        ImFont* font = e.kind == Entry::File || e.kind == Entry::Folder ? g_body : g_medium;
        Text(font, 18, x + 38, y + 3, col, Fit(font, 18, e.label, w - 44));
    }
    if (n > rows) {  // where the window is in the list
        const float h = rows * row - 8, bar = std::max(30.f, h * rows / n), at = (h - bar) * g_br.top / std::max(1, n - rows);
        c.dl->AddRectFilled(c.P(x + w + 8, y0), c.P(x + w + 14, y0 + h), kRaised, c.S(3));
        c.dl->AddRectFilled(c.P(x + w + 8, y0 + at), c.P(x + w + 14, y0 + at + bar), kAccent, c.S(3));
    }
    if (input && chosen < 0 && n > 0 &&
        (KeyOnce({ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_Space, ImGuiKey_GamepadFaceDown}) || Clicked('A')))
        chosen = g_br.focus;

    std::vector<Line> lines;
    lines.push_back({g_br.places ? "Choose where to start." : app::Utf8(g_br.dir), kInk, true});
    lines.push_back({"White and Black (LB and RB), or Page Up and Page Down, move a page at a time."});
    if (!g_br.error.empty()) lines.push_back({g_br.error, kBad});
    lines.push_back({""});
    lines.push_back({"Shown: folders, disc images (.iso, .xiso) and default.xbe. Choose an image, an xbe, or Use This "
                     "Folder on a folder of extracted files."});
    if (n > 0 && (g_br.entries[size_t(g_br.focus)].kind == Entry::File || g_br.entries[size_t(g_br.focus)].kind == Entry::Folder))
        lines.push_back({""}), lines.push_back({g_br.entries[size_t(g_br.focus)].label});
    Panel(g_br.places ? "Places" : "This Folder", lines);
    if (g_br.places) DrawBar({{'A', "Enter", "Open"}, {'B', "Esc", "Back"}, {'Y', "F3", "System dialog"}});
    else DrawBar({{'A', "Enter", "Open"}, {'B', "Esc", "Up a folder"}, {'X', "F2", "Places"}, {'Y', "F3", "System dialog"}});

    if (chosen >= 0) {
        const Entry e = g_br.entries[size_t(chosen)];
        switch (e.kind) {
        case Entry::Choose:
        case Entry::File: Chosen(e.path); break;
        case Entry::Up:
            if (e.path.empty() || e.path == g_br.dir) LoadPlaces();
            else LoadDir(e.path);
            break;
        case Entry::Folder:
        case Entry::Place: LoadDir(e.path); break;
        }
        return;
    }
    if (Back(input)) {
        // B: up a folder, from the top of a drive to the places, from the places out
        if (g_br.places) g_screen = Screen::Game;
        else if (g_br.dir.parent_path().empty() || g_br.dir.parent_path() == g_br.dir) LoadPlaces();
        else LoadDir(g_br.dir.parent_path());
    }
    if (input && (KeyOnce({ImGuiKey_GamepadFaceLeft, ImGuiKey_F2}) || Clicked('X'))) LoadPlaces();
    if (input && (KeyOnce({ImGuiKey_GamepadFaceUp, ImGuiKey_F3}) || Clicked('Y'))) {
        g_pick = Pick::DiscImage;
        l.PickFile("Disc images and xbe", "iso;xiso;xbe");
    }
}

void GameScreen(bool input) {
    DrawTitle("Choose Game");
    std::vector<Item> items = {{"Browse..."}};
    const int chosen = Menu(g_focus[1], items, input);
    std::vector<Line> lines = {{"Find the game: a disc image (.iso or .xiso), a folder of its extracted files, or its "
                                "default.xbe. A disc image in the assets folder beside the game is found by itself."},
                               {""}};
    for (Line& g : GameLines()) lines.push_back(g);
    Panel("Game", lines);
    DrawBar({{'A', "Enter", "Select"}, {'B', "Esc", "Back"}});
    if (chosen == 0) OpenBrowser();
    if (Back(input)) g_screen = Screen::Main;
}

// the system's dialog (Y in the browser): its answer, a frame or more later
void TakePick(app::Launcher& l) {
    std::string path;
    if (!l.Picked(path)) return;
    const Pick pick = g_pick;
    g_pick = Pick::None;
    if (path.empty()) return;  // cancelled: still in the browser
    if (pick == Pick::DiscImage) Chosen(app::PathFromUtf8(path));
}

void Setup(app::Launcher& l) {
    ImGuiIO& io = ImGui::GetIO();
    // fonts rasterised at the size they are first drawn at; text is scaled from there as the window changes
    const float px = std::max(1.0f, l.height / kH);
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    cfg.OversampleH = 2;
    // Barlow's Latin (accented letters in folder and file names); other scripts show as '?'
    static const ImWchar kRanges[] = {0x0020, 0x024F, 0x2000, 0x206F, 0x20AC, 0x20AC, 0};
    cfg.GlyphRanges = kRanges;
    auto add = [&](const uint8_t* data, size_t size, float size_px) {
        return io.Fonts->AddFontFromMemoryTTF(const_cast<uint8_t*>(data), int(size), size_px * px, &cfg);
    };
    g_title = add(launcher_fonts::BarlowCondensed_SemiBold, launcher_fonts::BarlowCondensed_SemiBold_size, kTitlePx);
    g_heavy = add(launcher_fonts::BarlowCondensed_Bold, launcher_fonts::BarlowCondensed_Bold_size, 60);
    g_number = add(launcher_fonts::BarlowCondensed_Bold, launcher_fonts::BarlowCondensed_Bold_size, 92);
    g_body = add(launcher_fonts::Barlow_Regular, launcher_fonts::Barlow_Regular_size, 18);
    g_medium = add(launcher_fonts::Barlow_Medium, launcher_fonts::Barlow_Medium_size, kRowPx);
    if (!g_title || !g_heavy || !g_number || !g_body || !g_medium) {
        LOGW("launcher: fonts failed to load; using ImGui's");
        g_title = g_heavy = g_number = g_body = g_medium = io.Fonts->AddFontDefault();
    }
    // where the game is: the one chosen before, else the assets folder beside the executable
    std::string where = app::Get().game;
    g_game_chosen = !where.empty();
    if (where.empty()) where = app::Utf8(app::AssetsDir());
    if (!where.empty()) Probe(where);
    else g_probe = {app::GameMatch::None, {}, "no game chosen"};
}

}  // namespace

bool Wanted() {
    // scripted runs (a pad script from the first frame) go straight into the game
    if (const char* s = std::getenv("PE3_PAD_SCRIPT"); s && *s) return false;
    return true;
}

void Frame(app::Launcher& l) {
    if (l.setup) {
        Setup(l);
        return;
    }
    if (g_probing.valid() && g_probing.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        g_probe = g_probing.get();
        LOGI("launcher: %s: %s", g_game.c_str(), g_probe.what.c_str());
    }
    TakePick(l);

    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("##launcher", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus);
    c.dl = ImGui::GetWindowDrawList();
    c.win_w = io.DisplaySize.x, c.win_h = io.DisplaySize.y;
    c.s = std::min(c.win_w / kW, c.win_h / kH);
    c.origin = {(c.win_w - kW * c.s) / 2, (c.win_h - kH * c.s) / 2};

    const bool input = !Busy() && g_pick == Pick::None && g_leaving == Leaving::No;
    g_click = input ? g_click_next : 0;
    g_click_next = 0;
    g_dialog_up = g_leaving != Leaving::No;
    const float light =
        g_leaving == Leaving::Fading ? float(std::clamp(1.0 - (ImGui::GetTime() - g_fade_from) / 0.5, 0.0, 1.0)) : 1.0f;
    DrawBackdrop(light);
    if (!g_dialog_up) {  // the exit confirm stands alone (ExitDialog)
        switch (g_screen) {
        case Screen::Main: MainScreen(l, input); break;
        case Screen::Graphics: GraphicsScreen(input); break;
        case Screen::Game: GameScreen(input); break;
        case Screen::Browse: BrowserScreen(l, input); break;
        case Screen::Settings: SettingsScreen(input); break;
        }
        DrawToast();
    }
    ExitDialog(l, !Busy() && g_pick == Pick::None);
    ImGui::End();
}

}  // namespace launcher
