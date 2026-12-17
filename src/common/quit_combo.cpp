// L + R + Back + Start held for 0.5 s on the main menu quits, as College Football 2004 does.
//
// The main menu: each screen hands its strings to the game's menu text setup (0x262D33, docs/findings.md)
// when it is built. "PLAY NOW" comes only from the main menu, so it marks the main menu up, and any other
// screen's text (a menu title, LOADING, the pause menu) marks it gone. Live play never shows it.
//
// The legend row is drawn over the game, under the main menu's own "(A) SELECT (Y) HELP": the four buttons
// and EXIT in block letters close to the game's condensed type. Positions are guest 640x480 frame units,
// placed through app::LastPicture so they follow the frame at any window size and with a widened frame.
#include "common/quit_combo.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <string>

#include "imgui.h"

#include "app/app.h"
#include "core/log.h"

namespace quit_combo {
namespace {

std::atomic<bool> g_main_menu{false};
std::atomic<bool> g_fired{false};

// strings the main menu itself sets while it is up: they keep it up
bool MainMenuText(const std::string& s) {
    static const char* const kOwn[] = {"PLAY NOW",       "ESPN CLASSIC", "CAREER MODE", "GAME MODES", "CREATE CHAMP",
                                       "OPTIONS",        "SELECT",       "HELP",        "SELECT/CONTINUE",
                                       "HIGHLIGHT ITEM"};
    for (const char* k : kOwn)
        if (s == k) return true;
    return false;
}

using Clock = std::chrono::steady_clock;

}  // namespace

void NoteText(const uint8_t* text) {
    // ASCII up to the first other character: enough for the menu words
    std::string s;
    bool lower = false;
    for (int i = 0; i < 48; i++) {
        uint16_t c;
        std::memcpy(&c, text + i * 2, 2);
        if (!c || c > 126) break;
        if (c >= 'a' && c <= 'z') lower = true;
        s += char(c);
    }
    // song credits (mixed case) and screen numbers come with every screen: they say nothing
    if (s.size() < 2 || lower || s.find_first_not_of("0123456789") == std::string::npos) return;
    // The main menu's screen is built in one burst: its items, then its title art's words, all within about a
    // millisecond. Coming back from a fight the title's words come after the items, so text arriving that soon
    // after a main menu item is part of the same screen and leaves it on. Another screen comes after a press.
    static Clock::time_point menu_text{};
    const Clock::time_point now = Clock::now();
    if (s == "PLAY NOW") g_main_menu = true;
    else if (!MainMenuText(s) && now - menu_text > std::chrono::milliseconds(20)) g_main_menu = false;
    if (g_main_menu && MainMenuText(s)) menu_text = now;
}

void Pad(int port, input::Pad& pad) {
    if (port < 0 || port > 3) return;
    static Clock::time_point since[4] = {};
    // L and R: the triggers, as on the original pad, or the bumpers (white and black), which a newer pad's
    // L and R most often mean
    const bool l = pad.analog[6] >= 0x80 || pad.analog[5] >= 0x80, r = pad.analog[7] >= 0x80 || pad.analog[4] >= 0x80;
    const bool chord = (pad.buttons & 0x20) && l && r;
    if (!g_main_menu || !chord) {
        since[port] = {};
        return;
    }
    // L + R + Back held on the main menu: Start and Back stay from the game, so Start can't pick Play Now
    const bool start = pad.buttons & 0x10;
    pad.buttons &= uint16_t(~0x30);
    if (!start) {
        since[port] = {};
        return;
    }
    const auto now = Clock::now();
    if (since[port] == Clock::time_point{}) since[port] = now;
    if (now - since[port] >= std::chrono::milliseconds(500) && !g_fired.exchange(true)) {
        LOGI("quit: L + R + Back + Start held on the main menu, port %d", port);
        app::RequestQuit();
    }
}

namespace {

// the legend row in guest frame units: under "(A) SELECT", whose button sits at x 357..376, y 428
constexpr float kRowY = 452.0f;   // centre of the row
constexpr float kRowX = 357.0f;   // left edge of the first button
constexpr float kButton = 17.0f;  // button size
constexpr float kGap = 4.5f;      // between buttons
constexpr float kCap = 14.7f;     // letter height, as SELECT's (22 px of 720)

// the legend's type, sampled from SELECT: a flat red face and a solid near-black shadow 1.4 units down and right
const ImU32 kText = IM_COL32(139, 40, 30, 255);
const ImU32 kShadow = IM_COL32(11, 4, 1, 255);
constexpr float kDrop = 1.4f;

struct Map {
    float ox, oy, sx, sy;
    ImVec2 operator()(float gx, float gy) const { return {ox + gx * sx, oy + gy * sy}; }
};

// a letter from filled rectangles (x0, y0, x1, y1 in a 7-unit-high cell), as the game's condensed capitals
void Blocks(ImDrawList* d, const Map& m, float x, float y, const float (*r)[4], int n, ImU32 col) {
    const float u = kCap / 7.0f;
    for (int i = 0; i < n; i++)
        d->AddRectFilled(m(x + r[i][0] * u, y + r[i][1] * u), m(x + r[i][2] * u, y + r[i][3] * u), col);
}

// EXIT, from its top left corner: about half as wide as high, stems 1.3 and bars 1.0 of 7, as SELECT
void Exit(ImDrawList* d, const Map& m, float x, float y, ImU32 col) {
    const float u = kCap / 7.0f;
    static const float E[][4] = {{0, 0, 1.3f, 7}, {0, 0, 3.6f, 1.0f}, {0, 3.0f, 3.1f, 4.0f}, {0, 6.0f, 3.6f, 7}};
    static const float I[][4] = {{0, 0, 1.35f, 7}};
    static const float T[][4] = {{0, 0, 3.8f, 1.0f}, {1.25f, 0, 2.55f, 7}};
    Blocks(d, m, x, y, E, 4, col);
    x += 3.6f * u + 0.6f * u;
    // X: two strokes
    const float w = 3.8f * u, s = 0.7f * u;
    d->AddQuadFilled(m(x, y), m(x + s * 2, y), m(x + w, y + kCap), m(x + w - s * 2, y + kCap), col);
    d->AddQuadFilled(m(x + w - s * 2, y), m(x + w, y), m(x + s * 2, y + kCap), m(x, y + kCap), col);
    x += w + 0.6f * u;
    Blocks(d, m, x, y, I, 1, col);
    x += 1.35f * u + 0.6f * u;
    Blocks(d, m, x, y, T, 2, col);
}

// a trigger as a key cap with its letter; Back and Start as the controller's small round buttons
void Trigger(ImDrawList* d, const Map& m, float x, float y, bool right) {
    const ImVec2 a = m(x, y - kButton * 0.5f), b = m(x + kButton, y + kButton * 0.5f);
    const float r = (b.y - a.y) * 0.22f;
    d->AddRectFilled({a.x + 1, a.y + 1}, {b.x + 1, b.y + 1}, kShadow, r);
    d->AddRectFilled(a, b, IM_COL32(52, 52, 56, 255), r);
    d->AddRect(a, b, IM_COL32(150, 150, 150, 255), r, 0, std::max(1.0f, (b.y - a.y) * 0.06f));
    // L or R in blocks, centred
    const float u = kButton * 0.55f / 7.0f, lx = x + kButton * 0.5f - 2.0f * u, ly = y - 3.5f * u;
    auto R = [&](float x0, float y0, float x1, float y1) {
        d->AddRectFilled(m(lx + x0 * u, ly + y0 * u), m(lx + x1 * u, ly + y1 * u), IM_COL32(235, 235, 235, 255));
    };
    if (!right) {
        R(0, 0, 1.5f, 7);
        R(0, 5.6f, 4, 7);
    } else {
        R(0, 0, 1.5f, 7);
        R(0, 0, 3.4f, 1.3f);
        R(2.6f, 0, 4, 3.8f);
        R(0, 2.8f, 3.4f, 4.0f);
        d->AddQuadFilled(m(lx + 1.6f * u, ly + 3.4f * u), m(lx + 3.0f * u, ly + 3.4f * u), m(lx + 4.2f * u, ly + 7 * u),
                         m(lx + 2.8f * u, ly + 7 * u), IM_COL32(235, 235, 235, 255));
    }
}

void Round(ImDrawList* d, const Map& m, float x, float y, bool start) {
    const ImVec2 c = m(x + kButton * 0.5f, y);
    const float r = (m(0, kButton * 0.5f).y - m(0, 0).y);
    d->AddCircleFilled({c.x + 1, c.y + 1}, r, kShadow);
    d->AddCircleFilled(c, r, start ? IM_COL32(225, 225, 225, 255) : IM_COL32(30, 30, 32, 255));
    d->AddCircle(c, r, IM_COL32(150, 150, 150, 255), 0, std::max(1.0f, r * 0.12f));
    // Back points left, Start right
    const float t = r * 0.42f;
    const ImU32 col = start ? IM_COL32(30, 30, 32, 255) : IM_COL32(235, 235, 235, 255);
    if (start) d->AddTriangleFilled({c.x - t * 0.7f, c.y - t}, {c.x - t * 0.7f, c.y + t}, {c.x + t, c.y}, col);
    else d->AddTriangleFilled({c.x + t * 0.7f, c.y - t}, {c.x + t * 0.7f, c.y + t}, {c.x - t, c.y}, col);
}

}  // namespace

void Draw() {
    if (!g_main_menu) return;
    const app::Picture p = app::LastPicture();
    if (p.w <= 0 || p.h <= 0 || p.gx1 <= p.gx0 || p.gy1 <= p.gy0) return;
    const ImGuiIO& io = ImGui::GetIO();
    const float fx = io.DisplayFramebufferScale.x > 0 ? io.DisplayFramebufferScale.x : 1.0f;
    const float fy = io.DisplayFramebufferScale.y > 0 ? io.DisplayFramebufferScale.y : 1.0f;
    Map m;
    m.sx = p.w / (p.gx1 - p.gx0) / fx;
    m.sy = p.h / (p.gy1 - p.gy0) / fy;
    m.ox = p.x / fx - p.gx0 * m.sx;
    m.oy = p.y / fy - p.gy0 * m.sy;
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    float x = kRowX;
    Trigger(d, m, x, kRowY, false);
    x += kButton + kGap;
    Trigger(d, m, x, kRowY, true);
    x += kButton + kGap;
    Round(d, m, x, kRowY, false);
    x += kButton + kGap;
    Round(d, m, x, kRowY, true);
    x += kButton + kGap * 1.8f;
    const float ty = kRowY - kCap * 0.5f;
    Exit(d, m, x + kDrop, ty + kDrop, kShadow);
    Exit(d, m, x, ty, kText);
}

}  // namespace quit_combo
