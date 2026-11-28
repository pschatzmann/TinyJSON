# Errors

`Status` carries an `Error` and the byte position:

| Error                  | Meaning                                              |
|------------------------|------------------------------------------------------|
| `UnexpectedCharacter`  | byte not allowed here (comments, `NaN`, a trailing comma before `}`) |
| `UnexpectedEnd`        | input ended inside a value                            |
| `MissingValue`         | `,` `]` or `}` where a value was expected (a trailing comma in an array) |
| `InvalidNumber`        | malformed number (`1.`, `01`, `-`)                   |
| `InvalidEscape`, `InvalidUnicode`, `InvalidUtf8` | bad string content                |
| `NestingTooDeep`       | nesting beyond `TinyJSON_MAX_DEPTH`                  |
| `TrailingData`         | non-whitespace after the top-level value             |
| `TypeMismatch`         | value of the wrong kind for its target               |
| `OutOfRange`           | number outside the target's range                    |
| `BufferTooSmall`       | value longer than its buffer, too many paths, output full |
| `Aborted`              | a handler returned `false`                           |
| `Timeout`              | the source had no data; call `resume()`              |
| `InvalidState`         | `on()` during a parse, the same path registered twice, or `resume()` without a timeout |
| `OutputError`          | the Arduino `Print` did not accept all bytes         |
