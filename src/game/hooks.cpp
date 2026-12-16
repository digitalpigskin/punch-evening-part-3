// Overrides for default.xbe.
//
// A strong definition replaces the recompiled function at that address; the original stays
// reachable as __imp__sub_XXXXXXXX. Each override names the guest address it replaces and says
// why it exists. Diagnostics stay off by default, behind an XBE_* or PE3_* environment switch.
//
// #include "xdk/hle.h"
//
// X86_EXTERN_FUNC(__imp__sub_00012345);
// X86_FUNC(sub_00012345) {
//     __imp__sub_00012345(ctx, base);  // the original
// }

#include "common/quit_combo.h"
#include "cpu/x86_ops.h"

// 0x262D33: the menu text setup. Each screen hands it the strings it shows when it is built, the string as the
// second stack argument; the main menu's "PLAY NOW" marks that screen for the quit combo (common/quit_combo.cpp).
X86_EXTERN_FUNC(__imp__sub_00262D33);
X86_FUNC(sub_00262D33) {
    const uint32_t text = X86_MEM32(ctx.esp + 8);
    if ((text >= 0x80000000u && text < 0x84000000u) || (text >= 0xB0000000u && text < 0xC0000000u))
        quit_combo::NoteText(base + text);
    __imp__sub_00262D33(ctx, base);
}
