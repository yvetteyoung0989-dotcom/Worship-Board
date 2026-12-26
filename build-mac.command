#!/bin/bash
# Needs: xcode-select --install   and CMake (cmake.org)
cd "$(dirname "$0")" || exit 1
cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release --target WorshipBoard_All --parallel 4 \
  && echo "DONE. Look in build/WorshipBoard_artefacts/Release" || echo "BUILD FAILED - copy the error above and send it for help."
