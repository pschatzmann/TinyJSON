# Limitations

- **Path segments** cannot contain `.`, `[`, `]` or a backslash.
- **Typed targets** cover only the types listed in [Reader](reader.md). Other types need a handler.
- **One target or handler per path.** Registering a second one on the same path fails with `InvalidState`.
- **One document per parse.** A parse ends where its top-level value ends; more data is
  `TrailingData` until `parse()` is called again (see [Streams](streams.md)).
- **Byte order mark and lone surrogates** are rejected: a file that starts with a BOM is an error,
  and so is a lone `\uD800`-style surrogate escape.
- **Integers** must be written as integers. `1.0` or `1e3` into an integer target is a `TypeMismatch`.
- **Doubles** are not exactly rounded: compare them with a tolerance (see [Reader](reader.md)).
- **`onString` chunks** are byte positions, so one multi-byte UTF-8 character can span two chunks.
- **Long values** in handlers are limited to `TinyJSON_MAX_VALUE_LENGTH`; use a `String` target
  or `onString` for long text.
- **Arduino streams** have no end-of-input signal, so a `Stream` source never ends on its own.
  Use `BufferSource` or a custom `Source` for finite input.
- **`StaticBuffer<T, N>`** needs a plain value type, because its buffer is not constructed.
- **Pretty printing** is not implemented: the writer produces compact JSON only.
- **Nesting depth** is fixed per type at compile time; a deeper limit costs memory in that type.
