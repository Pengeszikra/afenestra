#!/bin/sh
# Builds the library `afna run` needs, beside the program. macOS, with SDL2 from Homebrew.
set -e
cd "$(dirname "$0")/.."
mkdir -p build
cc -O2 -Wall -Wextra -Wno-deprecated-declarations -dynamiclib native/guest.c \
  $(sdl2-config --cflags --libs) -framework OpenGL -o build/afna-guest.dylib
echo "built build/afna-guest.dylib"
