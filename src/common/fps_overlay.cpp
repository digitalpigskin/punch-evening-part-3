// settings.toml show_fps (off by default): the frame rate in the top right corner of the game picture.
// The renderers count presents over half a second and hand the rate to GameInfo::ui each frame. Windowed runs
// only: headless runs present offscreen and draw no overlay (XBE_PERF logs the rate there).
#include "common/fps_overlay.h"

#include <cmath>
#include <cstdio>

#include "imgui.h"

#include "app/app.h"
#include "common/quit_combo.h"
#include "launcher/launcher.h"

bool g_show_fps = false;

void DrawOverlay(double fps) {
    if (launcher::PausePanel()) return;  // the in-game panel, over the paused game
    quit_combo::Draw();
    if (!g_show_fps || fps <= 0) return;
    const app::Picture p = app::LastPicture();
    if (p.w <= 0 || p.h <= 0) return;
    // the picture is in window pixels; ImGui works in points
    const ImGuiIO& io = ImGui::GetIO();
    const float fx = io.DisplayFramebufferScale.x > 0 ? io.DisplayFramebufferScale.x : 1.0f;
    const float fy = io.DisplayFramebufferScale.y > 0 ? io.DisplayFramebufferScale.y : 1.0f;
    const float px = p.x / fx, py = p.y / fy, pw = p.w / fx, ph = p.h / fy;
    ImFont* font = ImGui::GetFont();
    const float size = std::fmax(14.0f, ph * 0.028f);
    char text[16];
    std::snprintf(text, sizeof text, "%d FPS", int(std::lround(fps)));
    const ImVec2 t = font->CalcTextSizeA(size, 1e9f, 0, text);
    const float padX = size * 0.45f, padY = size * 0.18f, margin = size * 0.6f;
    const ImVec2 b{px + pw - margin, py + margin + t.y + 2 * padY};
    const ImVec2 a{b.x - t.x - 2 * padX, py + margin};
    ImDrawList* d = ImGui::GetForegroundDrawList();
    d->AddRectFilled(a, b, IM_COL32(0, 0, 0, 120), size * 0.3f);
    d->AddText(font, size, {a.x + padX, a.y + padY}, IM_COL32(255, 255, 255, 225), text);
}
