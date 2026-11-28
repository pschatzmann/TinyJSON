# Configuration

Define these before including `TinyJSON.h`:

| Macro                         | Default | Meaning                                         |
|-------------------------------|---------|-------------------------------------------------|
| `TinyJSON_MAX_DEPTH`          | 8       | default nesting for `Reader`/`Writer`; any depth: `BasicReader<N>`, `BasicWriter<N>` (1..200) |
| `TinyJSON_MAX_PATHS`          | 8       | registrations per `Reader` (1..32)              |
| `TinyJSON_MAX_VALUE_LENGTH`   | 32      | bytes for scalars and whole strings in handlers |
| `TinyJSON_CHUNK_LENGTH`       | 16      | bytes per `onString()` chunk                    |
| `TinyJSON_ENABLE_UNICODE`     | 1       | decode `\uXXXX` escapes                         |
| `TinyJSON_ENABLE_FLOAT`       | 1       | floating point conversion and output            |
| `TinyJSON_STRICT_UTF8`        | 1       | reject malformed UTF-8                          |
| `TinyJSON_ENABLE_STD_STRING`  | 0       | `std::string` targets (needs `<string>`)        |
| `TinyJSON_ENABLE_STD_VECTOR`  | 0       | `std::vector` targets (needs `<vector>`)        |
| `TinyJSON_ENABLE_ARDUINO`     | 1       | Arduino adapters (`ArduinoSource`, `PrintSink`) |
| `NO_TINYJSON_NAMESPACE`       | off     | do not add `using namespace TinyJSON;`          |

The build stops with an error if `TinyJSON_MAX_DEPTH` is outside 1..200, `TinyJSON_MAX_PATHS`
is outside 1..32, or `TinyJSON_MAX_VALUE_LENGTH` or `TinyJSON_CHUNK_LENGTH` is below 1.
