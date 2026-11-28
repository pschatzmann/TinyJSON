// TinyJSON configuration. Override any macro before including TinyJSON.h.
#ifndef TINYJSON_CONFIG_H
#define TINYJSON_CONFIG_H

// Maximum nesting depth of objects/arrays (1..255).
#ifndef TinyJSON_MAX_DEPTH
#define TinyJSON_MAX_DEPTH 8
#endif

// Maximum number of paths registered on one Reader (1..32).
#ifndef TinyJSON_MAX_PATHS
#define TinyJSON_MAX_PATHS 8
#endif

// Bytes buffered for scalars and whole strings delivered by on().
#ifndef TinyJSON_MAX_VALUE_LENGTH
#define TinyJSON_MAX_VALUE_LENGTH 32
#endif

// Bytes per chunk delivered by onString().
#ifndef TinyJSON_CHUNK_LENGTH
#define TinyJSON_CHUNK_LENGTH 16
#endif

// \uXXXX escapes are decoded (0 = decode() returns InvalidUnicode).
#ifndef TinyJSON_ENABLE_UNICODE
#define TinyJSON_ENABLE_UNICODE 1
#endif

// Floating point conversion and output (0 = no float code is compiled).
#ifndef TinyJSON_ENABLE_FLOAT
#define TinyJSON_ENABLE_FLOAT 1
#endif

// Reject malformed UTF-8 in strings (reader and writer).
#ifndef TinyJSON_STRICT_UTF8
#define TinyJSON_STRICT_UTF8 1
#endif

// Accept std::string as a typed target of Reader::on() (needs <string>; the core stays STL-free).
#ifndef TinyJSON_ENABLE_STD_STRING
#define TinyJSON_ENABLE_STD_STRING 0
#endif

// Accept std::vector<E> as a typed target of Reader::on() (needs <vector>).
#ifndef TinyJSON_ENABLE_STD_VECTOR
#define TinyJSON_ENABLE_STD_VECTOR 0
#endif

// Arduino Stream/Print adapters (only active when ARDUINO is defined).
#ifndef TinyJSON_ENABLE_ARDUINO
#define TinyJSON_ENABLE_ARDUINO 1
#endif

#if TinyJSON_MAX_DEPTH < 1 || TinyJSON_MAX_DEPTH > 200
#error "TinyJSON_MAX_DEPTH must be between 1 and 200"
#endif
// Character that separates a parent key from a child key in a path, e.g. "battery/voltage"
// with '/'. Default '.'. It must not be one of the characters the path syntax uses.
#ifndef TinyJSON_PATH_SEPARATOR
#define TinyJSON_PATH_SEPARATOR '.'
#endif
#if TinyJSON_PATH_SEPARATOR == '[' || TinyJSON_PATH_SEPARATOR == ']' || TinyJSON_PATH_SEPARATOR == '\\' || TinyJSON_PATH_SEPARATOR == 0
#error "TinyJSON_PATH_SEPARATOR must not be '[', ']', '\\' or NUL"
#endif

#if TinyJSON_MAX_VALUE_LENGTH < 1
#error "TinyJSON_MAX_VALUE_LENGTH must be at least 1"
#endif
#if TinyJSON_CHUNK_LENGTH < 1
#error "TinyJSON_CHUNK_LENGTH must be at least 1"
#endif
#if TinyJSON_MAX_PATHS < 1 || TinyJSON_MAX_PATHS > 32
#error "TinyJSON_MAX_PATHS must be between 1 and 32"
#endif

#endif  // TINYJSON_CONFIG_H
