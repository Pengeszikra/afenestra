#!/bin/sh
# Builds the library `afna run` needs, beside the program or as OUT. macOS, with SDL2 from Homebrew.
#   sh native/build.sh [OUT]
set -e
cd "$(dirname "$0")/.."
out=${1:-build/afna-guest.dylib}
mkdir -p "$(dirname "$out")"
# Homebrew's folders, for when the PATH does not have them.
PATH="$PATH:/opt/homebrew/bin:/usr/local/bin"
command -v sdl2-config >/dev/null || { echo "SDL2 is missing: brew install sdl2" >&2; exit 3; }
# A name of its own until it is ready: a program may be starting with the old one.
trap 'rm -f "$out.$$"' EXIT
cc -O2 -Wall -Wextra -Wno-deprecated-declarations -dynamiclib native/guest.c \
  $(sdl2-config --cflags --libs) -framework OpenGL -install_name "@rpath/afna-guest.dylib" -o "$out.$$"
mv -f "$out.$$" "$out"
echo "built $out"
