// The in-game settings panel (settings_panel.h).
#include "common/settings_panel.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <vector>

#include "imgui.h"

#include "app/app.h"
#include "common/fps_overlay.h"
#include "core/log.h"
#include "kernel/kernel.h"

namespace settings_panel {
namespace {

std::atomic<bool> g_open{false};
// controller presses for the panel, from the pad hook to the UI frame
enum : uint32_t { kToggle = 1, kUp = 2, kDown = 4, kA = 8, kB = 16, kLeft = 32, kRight = 64 };
std::atomic<uint32_t> g_presses{0};
int g_focus = 0;

// a flag, or a choice among values (the first is the default, shown as "Off" when 0)
struct Item {
    const char* label;
    const char* help;
    bool* flag;
    uint32_t* value = nullptr;
    std::initializer_list<uint32_t> choices = {};
    const char* unit = "";
    uint32_t running = 0;  // a choice the renderer read at start: a different one applies on the next start
    const char* zero = "Off";   // how a value of 0 reads
    void (*after)() = nullptr;  // runs after the value changed
    int startFlag = -1;         // a flag the renderer read at start (0 or 1): a different one applies on the next start
};

// a choice one step on (dir 1) or back (-1), wrapping; a value not among them goes to the first
void Step(const Item& it, int dir) {
    const std::vector<uint32_t> c(it.choices);
    auto at = std::find(c.begin(), c.end(), *it.value);
    int i = at == c.end() ? 0 : int(at - c.begin()) + dir;
    *it.value = c[size_t((i + int(c.size())) % int(c.size()))];
    if (it.after) it.after();
}

// the resolution is a 16:9 height (0 the desktop's): the width follows, and the window is told
void ApplyResolution() {
    app::Settings& s = app::Get();
    s.width = s.height ? s.height * 16 / 9 : 0;
    app::ApplyDisplay();
}

// the MSAA sample count the renderer started with
uint32_t StartMsaa() {
    static const uint32_t v = app::Get().msaa;
    return v;
}

// whether the renderer started with temporal upscaling
int StartUpscaling() {
    static const int v = app::Get().temporal_upscaling ? 1 : 0;
    return v;
}

}  // namespace

bool Open() { return g_open.load(); }

namespace {

// The game's fight clock: seconds of the fight scene, a float at 0x596668. It runs from the intro
// on, stops while the pause menu is up, and stays put on the menus (docs/findings.md).
constexpr uint32_t kFightClock = 0x596668;

std::atomic<bool> g_clock_running{false};
// ports whose buttons were maybe held when the panel closed: hidden from the game until released,
// so the B that closed the panel can't also back out of the pause menu underneath
std::atomic<uint32_t> g_settle{0};

// once a UI frame: whether the fight clock moved in the last 300 ms. The pad hook runs only when
// the game reads a controller, which it does rarely on some screens, so it can't keep this itself.
void WatchClock() {
    using Clock = std::chrono::steady_clock;
    static uint32_t last = 0;
    static Clock::time_point moved{};
    const uint32_t now = kernel::R32(kFightClock);
    if (now != last) {
        last = now;
        moved = Clock::now();
    }
    g_clock_running = Clock::now() - moved < std::chrono::milliseconds(300);
}

// opening or closing: on closing, what is still held stays hidden from the game until released
void SetOpen(bool open) {
    if (open == g_open) return;
    g_open = open;
    if (!open) g_settle = 0xF;
    LOGI("settings panel %s", open ? "opened" : "closed");
}

}  // namespace

void Pad(int port, input::Pad& pad) {
    if (port < 0 || port > 3) return;
    static uint16_t lastButtons[4] = {};
    static bool lastA = false, lastB = false;
    const bool a = pad.analog[0] > 128, b = pad.analog[1] > 128;
    const uint16_t pressed = uint16_t(pad.buttons & ~lastButtons[port]);
    lastButtons[port] = pad.buttons;
    uint32_t e = 0;
    // both thumbsticks clicked on any controller: the second of the two going down opens or closes
    // the panel. While the fight clock runs, the clicks are the game's and open nothing.
    const bool chord = (pad.buttons & 0xC0) == 0xC0;
    const bool sticks = chord && (g_open || !g_clock_running);
    if (sticks && (pressed & 0xC0)) e |= kToggle;
    if (chord && !sticks && (pressed & 0xC0)) LOGI("settings panel: both sticks clicked while the fight clock runs; left to the game");
    if (g_open && port == 0) {
        if (pressed & 1) e |= kUp;
        if (pressed & 2) e |= kDown;
        if (pressed & 4) e |= kLeft;
        if (pressed & 8) e |= kRight;
        if (a && !lastA) e |= kA;
        if (b && !lastB) e |= kB;
    }
    if (port == 0) {
        lastA = a;
        lastB = b;
    }
    if (e) g_presses |= e;
    // a port settles once it reads with no button held
    bool settling = false;
    if (g_settle & (1u << port)) {
        bool held = pad.buttons & 0xFF;
        for (uint8_t v : pad.analog) held |= v > 30;
        if (held) settling = true;
        else g_settle &= ~(1u << port);
    }
    // the game sees a controller with nothing held while the panel is up, not the clicks that open it,
    // and not what was still held when it closed
    if (g_open || sticks || settling) {
        const bool connected = pad.connected;
        pad = input::Pad{};
        pad.connected = connected;
    }
}

void Draw() {
    WatchClock();
    app::Settings& s = app::Get();
    StartMsaa();
    StartUpscaling();
    const Item items[] = {
        {"Show frame rate", "The presented frames a second, top right.", &g_show_fps},
        {"Resolution", "The 16:9 picture the game is drawn for. Borderless shows it scaled to the screen, so 4K on a 1080p "
                       "screen is drawn at 4K and scaled down.", nullptr, &s.height, {0, 720, 1080, 1440, 2160}, "p", s.height,
         "Desktop", ApplyResolution},
        {"Render resolution", "Of the resolution above. Lower draws fewer pixels on a GPU that cannot keep up.", nullptr,
         &s.render_percent, {100, 75, 67, 50}, "%", s.render_percent},
        {"Temporal upscaling", "Gathers detail over several frames, so a render resolution below 100% comes out close to the "
                               "full one, with smooth edges. Not with MSAA.", &s.temporal_upscaling, nullptr, {}, "", 0,
         "Off", nullptr, StartUpscaling()},
        {"Frame rate", "30 draws every second frame, for a GPU that cannot hold 60; the game keeps its full speed.", nullptr,
         &s.frame_lock, {60, 30}, " fps", s.frame_lock},
        {"Anti-aliasing (MSAA)", "Smooths edges and thin lines such as the ring ropes. About 2x the GPU time at 4x.", nullptr,
         &s.msaa, {0, 2, 4, 8}, "x", StartMsaa()},
        {"Texture pack", "Draws textures/<name>.png beside the executable in place of the game's own textures.", &s.texture_pack},
        {"Dump textures", "Writes each texture the game draws to textures/dump, once, to make a pack from.", &s.texture_dump},
    };
    const int n = int(std::size(items));

    uint32_t e = g_presses.exchange(0);
    if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) e |= kToggle;
    if (e & kToggle) {
        SetOpen(!g_open);
        e = 0;
    }
    if (!g_open) return;
    bool changed = false;
    if (e & kUp) g_focus = (g_focus + n - 1) % n;
    if (e & kDown) g_focus = (g_focus + 1) % n;
    const Item& f = items[g_focus];
    if (e & (kA | kLeft | kRight)) {
        if (f.flag && (e & kA)) *f.flag = !*f.flag, changed = true;
        if (f.value) Step(f, e & kLeft ? -1 : 1), changed = true;
    }
    if (e & kB || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
        SetOpen(false);
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    const float scale = std::max(1.0f, io.DisplaySize.y / 720.0f);
    ImGui::SetNextWindowPos({io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(520 * scale, io.DisplaySize.x * 0.92f), 0});
    ImGui::SetNextWindowBgAlpha(0.92f);
    if (ImGui::Begin("Recomp settings", nullptr,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::SetWindowFontScale(scale);
        for (int i = 0; i < n; i++) {
            ImGui::PushID(i);
            if (i == g_focus) ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(255, 210, 90, 255));
            const Item& it = items[i];
            if (it.flag) {
                if (ImGui::Checkbox(it.label, it.flag)) {
                    g_focus = i;
                    changed = true;
                }
            } else {
                char shown[32];
                if (*it.value) std::snprintf(shown, sizeof shown, "%u%s", *it.value, it.unit);
                else std::snprintf(shown, sizeof shown, "%s", it.zero);
                char line[96];
                std::snprintf(line, sizeof line, "%s:  < %s >", it.label, shown);
                if (ImGui::Selectable(line, false)) {
                    g_focus = i;
                    Step(it, 1);
                    changed = true;
                }
            }
            if (i == g_focus) ImGui::PopStyleColor();
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("%s", it.help);
            ImGui::PopStyleColor();
            const auto norm = [](uint32_t v) { return v < 2 ? 0u : v; };
            if ((it.value && norm(*it.value) != norm(it.running)) || (it.flag && it.startFlag >= 0 && int(*it.flag) != it.startFlag))
                ImGui::TextColored(ImVec4(1.0f, 0.6f, 0.3f, 1.0f), "Applies the next time the game starts.");
            ImGui::Spacing();
            ImGui::PopID();
        }
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("Saved to settings.toml. Defaults: desktop resolution, 100%%, 60 fps, the rest off.");
        ImGui::TextWrapped("D-pad: move, left/right change   A: toggle   B, F1 or both sticks: close");
        ImGui::PopStyleColor();
    }
    ImGui::End();
    if (changed) app::Save();
}

}  // namespace settings_panel
