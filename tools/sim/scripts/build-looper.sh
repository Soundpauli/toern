#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
firmware=../../platformio
em++ -std=c++17 -Oz -fno-exceptions -fno-rtti -I native/include -I "$firmware" \
    native/looper.cpp "$firmware/apps/looper/app.cpp" "$firmware/toern_wsola.cpp" \
    -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=web -sFILESYSTEM=1 -lidbfs.js \
    -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,HEAPU8,HEAP16 -sALLOW_MEMORY_GROWTH \
    -o src/firmware/looperNative.js
