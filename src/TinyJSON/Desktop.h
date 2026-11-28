// exitOnDesktop(): ends a desktop run of an example sketch. On a board it does nothing.
// Desktop builds of the examples define TinyJSON_DESKTOP (see examples/CMakeLists.txt).
#ifndef TINYJSON_DESKTOP_H
#define TINYJSON_DESKTOP_H

#if defined(TINYJSON_DESKTOP)
#include <stdlib.h>

inline void exitOnDesktop() { exit(0); }
#else
inline void exitOnDesktop() {}
#endif

#endif  // TINYJSON_DESKTOP_H
