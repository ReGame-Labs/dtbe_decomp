#include "common.h"
#include "engine/system/break_stub.h"
/* PsyQ's pollhost() macro, the break 1024 this stub is; libsn.h is in the 4.3
 * SDK header set, which the build does not put on its include path. */
#include "../../../external/psyq_headers/mw_lib43/include/libsn.h"

/* Stops on a break instruction forever. */
void breakForever(void) {
    for (;;) {
        pollhost();
    }
}

/* The padding word after breakForever in break_stub.o, where main starts. */
static u32 BREAK_STUB_PADDING __attribute__((section(".text"))) = 0;
