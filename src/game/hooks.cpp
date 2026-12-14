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
