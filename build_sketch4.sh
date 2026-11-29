#!/usr/bin/env bash
# Build sketch4 (Arduino UVC via vendored IDF usb_stream driver) reproducibly.
# The extra_flags inject Kconfig-style macros that usb_stream.c needs but
# Arduino Core does not define.
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
CLI="/d/software/Arduino IDE/resources/app/lib/backend/resources/arduino-cli.exe"
CFG="C:/Users/Administrator/.arduinoIDE/arduino-cli.yaml"
CFGFILE="$ROOT/sketch4/usb_stream_config.h"
FQBN="esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,CPUFreq=240,FlashMode=qio,DebugLevel=debug"

# Arduino CLI wants Windows-style paths for -include on this host.
WINCFG="$(cygpath -w "$CFGFILE")"

"$CLI" --config-file "$CFG" compile \
  --fqbn "$FQBN" \
  --build-property "compiler.c.extra_flags=-include $WINCFG" \
  --build-property "compiler.cpp.extra_flags=-include $WINCFG" \
  --build-path "$ROOT/build4dbg" \
  "$ROOT/sketch4"
