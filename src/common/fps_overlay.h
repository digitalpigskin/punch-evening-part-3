#pragma once

// settings.toml show_fps: the frame rate readout (fps_overlay.cpp)
extern bool g_show_fps;

// app::GameInfo::ui: everything the game draws over the picture
void DrawOverlay(double fps);
