// PE3_PAD_SCRIPT (diagnostic, off by default): presses controller buttons from a script, for unattended runs.
// Lines of "seconds buttons [seconds held]", timed from the first poll, held 0.15 s by default; # starts a comment.
// Buttons are joined by +: UP DOWN LEFT RIGHT START BACK A B X Y BLACK WHITE LT RT LTH RTH (thumbstick clicks),
// LS or LSU, LSD, LSL, LSR (left stick up, down, left, right) and RSU RSD RSL RSR (right stick). Presses add to
// a real controller; they never clear what it pressed. A press whose buttons start with P2 (P2+A) goes to port 1,
// which is connected from the first such press on. NAME=level presses an analog button (0-255) or a stick axis
// (-32767-32767, signed as the axis is) partway: LT=128.
// PE3_PAD_CMD (diagnostic, off by default): a file polled about ten times a second; "buttons [seconds held]" in
// it is pressed once from when it is read, then the file is removed. For driving a run by hand. "CAPTURE" instead of
// buttons saves the next frame as F3 does (needs XBE_CAPTURE_DIR).
#include "common/pad_script.h"

#include <chrono>
#include <cstdio>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <mutex>
#include <string>
#include <vector>

#include "core/log.h"
#include "gpu/backend.h"

namespace pad_script {

namespace {

struct Press {
    double at, len;
    std::string buttons;
};

std::vector<Press> Load() {
    std::vector<Press> v;
    const char* path = std::getenv("PE3_PAD_SCRIPT");
    if (!path || !*path) return v;
    FILE* f = std::fopen(path, "r");
    if (!f) {
        LOGW("pad script: cannot open %s", path);
        return v;
    }
    char line[160];
    while (std::fgets(line, sizeof line, f)) {
        char b[64];
        double t = 0, len = 0.15;
        if (line[0] != '#' && std::sscanf(line, "%lf %63s %lf", &t, b, &len) >= 2) v.push_back({t, len, b});
    }
    std::fclose(f);
    LOGI("pad script: %s, %zu presses", path, v.size());
    return v;
}

std::atomic<bool> g_p2{false};  // port 1 seen in a press

// the press's port: 1 when its buttons start with P2
int PortOf(const std::string& s) { return s.compare(0, 2, "P2") == 0 ? 1 : 0; }

void Press1(const std::string& s, input::Pad& p) {
    for (size_t at = PortOf(s) ? 3 : 0; at <= s.size();) {
        size_t e = s.find('+', at);
        if (e == std::string::npos) e = s.size();
        std::string b = s.substr(at, e - at);
        at = e + 1;
        // NAME=level: an analog button 0-255 or a stick -32767-32767 at that level instead of fully pressed
        int level = -1;
        if (size_t q = b.find('='); q != std::string::npos) {
            level = std::atoi(b.c_str() + q + 1);
            b.resize(q);
        }
        auto an = [&](int i) { p.analog[i] = uint8_t(level >= 0 ? std::min(level, 255) : 255); };
        auto st = [&](int16_t& v, int full) { v = int16_t(level >= 0 ? std::clamp(level, -32767, 32767) : full); };
        if (b == "UP") p.buttons |= 1;
        else if (b == "DOWN") p.buttons |= 2;
        else if (b == "LEFT") p.buttons |= 4;
        else if (b == "RIGHT") p.buttons |= 8;
        else if (b == "START") p.buttons |= 16;
        else if (b == "BACK") p.buttons |= 32;
        else if (b == "A") an(0);
        else if (b == "B") an(1);
        else if (b == "X") an(2);
        else if (b == "Y") an(3);
        else if (b == "BLACK") an(4);
        else if (b == "WHITE") an(5);
        else if (b == "LT") an(6);
        else if (b == "RT") an(7);
        else if (b == "LTH") p.buttons |= 64;
        else if (b == "RTH") p.buttons |= 128;
        else if (b == "LS" || b == "LSU") st(p.ly, 32767);
        else if (b == "LSD") st(p.ly, -32767);
        else if (b == "LSL") st(p.lx, -32767);
        else if (b == "LSR") st(p.lx, 32767);
        else if (b == "RSU") st(p.ry, 32767);
        else if (b == "RSD") st(p.ry, -32767);
        else if (b == "RSL") st(p.rx, -32767);
        else if (b == "RSR") st(p.rx, 32767);
    }
}

// the live command file, read at most every 0.1 s
void Live(double t, int port, input::Pad& pad) {
    static const char* path = std::getenv("PE3_PAD_CMD");
    static Press live{-1, 0, ""};
    static double polled = -1;
    static std::mutex m;  // polls come from any guest thread
    std::lock_guard<std::mutex> lock(m);
    if (t - polled >= 0.1) {
        polled = t;
        if (FILE* f = std::fopen(path, "r")) {
            char b[64] = {};
            double len = 0.15;
            if (std::fscanf(f, "%63s %lf", b, &len) >= 1 && std::string(b) == "CAPTURE") {
                gpu::g_capture = true;
                LOGI("pad cmd: capture");
            } else if (b[0]) {
                live = {t, len, b};
                if (PortOf(live.buttons)) g_p2 = true;
                LOGI("pad cmd: %s for %.2f s", b, len);
            }
            std::fclose(f);
            std::remove(path);
        }
    }
    if (live.at >= 0 && t >= live.at && t < live.at + live.len && PortOf(live.buttons) == port)
        Press1(live.buttons, pad);
}

}  // namespace

void Apply(int port, input::Pad& pad) {
    static const std::vector<Press> script = Load();
    static const bool live = std::getenv("PE3_PAD_CMD") != nullptr;
    if (port > 1 || (script.empty() && !live)) return;
    static const auto start = std::chrono::steady_clock::now();
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    for (const Press& s : script) {
        if (PortOf(s.buttons) && t >= s.at) g_p2 = true;
        if (t >= s.at && t < s.at + s.len && PortOf(s.buttons) == port) Press1(s.buttons, pad);
    }
    if (live) Live(t, port, pad);
    if (port == 0 || g_p2) pad.connected = true;
}

}  // namespace pad_script
