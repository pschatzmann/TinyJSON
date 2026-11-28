# Arduino

For installation see the [README](../README.md#arduino-installation).

## Examples

The four examples in `examples/` are the reference for typical use:

- **BasicParsing:** fills variables from a JSON buffer, including an array.
- **NestedObjects:** reads values in nested objects and arrays with paths.
- **StreamParsing:** prints values from JSON arriving on `Serial`, one byte at a time.
- **FixedBufferWriter:** writes JSON into a caller-owned buffer.

## Boards

| Board | Status |
|-------|--------|
| Raspberry Pi Pico-class RP2040 (Viyalab Mizu) | all four examples run on hardware |
| Arduino Uno (AVR) | the examples compile (`arduino:avr:uno`) |
| Arduino Nano clone (CH340, old bootloader) | all four examples run on hardware with `arduino:avr:nano:cpu=atmega328old` |
| ESP32 DevKit (CP2102 bridge) | all four examples run on hardware |

For PSRAM-backed arrays on ESP32 see [Arrays](arrays.md#esp32-psram).

## Desktop

The examples also build on the desktop against the
[Arduino-Emulator](https://github.com/pschatzmann/Arduino-Emulator), which provides `Serial` on
stdin and stdout. See [Building and testing](building.md).

Each example ends with `exitOnDesktop()`. On a board it does nothing. In the desktop build
(`TINYJSON_DESKTOP`, set by the examples' CMake file) it calls `exit(0)`, so a run stops once
its work is done.

For the Nano, data sent over USB must wait until the board has booted: opening the port resets the
board, and bytes sent during the bootloader are read as errors.

