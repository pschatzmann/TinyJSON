// TinyJSON: small, header-only JSON reader and writer for Arduino and C++11.
// Include this header only; everything else lives in TinyJSON/.
#ifndef TINYJSON_H
#define TINYJSON_H

#include "TinyJSON/Config.h"
#include "TinyJSON/Types.h"
#include "TinyJSON/Input.h"
#include "TinyJSON/Output.h"
#include "TinyJSON/Scanner.h"
#include "TinyJSON/Convert.h"
#include "TinyJSON/Reader.h"
#include "TinyJSON/Array.h"
#include "TinyJSON/Desktop.h"
#include "TinyJSON/Writer.h"

#if defined(ARDUINO) && TinyJSON_ENABLE_ARDUINO
#include "TinyJSON/Arduino.h"
#endif

// Unqualified use of the TinyJSON names (Reader, Writer, Status, ...). Define
// NO_TINYJSON_NAMESPACE before including this header to keep the names qualified.
#if !defined(NO_TINYJSON_NAMESPACE)
using namespace TinyJSON;
#endif

#endif  // TINYJSON_H
