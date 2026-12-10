#include "pfc-lite.h"
#include "debug.h"

#ifdef _WIN32
namespace pfc {
    static volatile const char* g_msg;
    [[noreturn]] void crashWithMessageOnStack(const char* msg) {
        // fb2k crash reporter will get it reliably
        g_msg = msg;
        crash();
    }
}
#else

namespace pfc {
    // No known useful way of delivering message
    [[noreturn]] void crashWithMessageOnStack( const char * msg ) { pfc::crash(); }
}

#endif
