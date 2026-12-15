#pragma once

#include "core/input.h"

// PE3_PAD_SCRIPT and PE3_PAD_CMD: scripted presses on ports 0 and 1 (pad_script.cpp)
namespace pad_script {

// app::GameInfo::pad: any guest thread, each poll
void Apply(int port, input::Pad& pad);

}  // namespace pad_script
