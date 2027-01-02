![Afenestra](https://raw.githubusercontent.com/Pengeszikra/afenestra/main/assets/afenestra.svg)

# Afenestra

**A KISS terminal shell.** Built on [3Draft Nexus](https://github.com/Pengeszikra/3draft-nexus), powered by 🩸 Blood and 🦀 Rust.

*Sine fenestris* means “without windows.” Start with your shell. Split the workspace, run a build on one side and open a 3Draft scene on the other. In the Blood app, closing the scene brings back the terminal behind it.

| Command | What runs today | Install after publication |
| --- | --- | --- |
| `afna` | Blood desktop application with terminal, scene, program and web tiles | `npm install -g afenestra` |
| `rafna` | Rust terminal multiplexer with its own PTYs and VT parser | `cargo install afenestra --locked` |

With [Homebrew](https://brew.sh) on a Mac with Apple silicon (macOS 15 or newer) you get both, ready to run, without a compiler:

```sh
brew install pengeszikra/tap/afenestra
brew install pengeszikra/tap/bloo3d-ray pengeszikra/tap/markblood   # optional: the scene editor, and colours in afna files
```

Both commands can coexist. This is a preview. Rust runs in your current terminal without Blood. It forwards graphical requests to the separately installed `afna`, which can open a separate window. The two interfaces have different shortcuts.

## Try it from source

From the repository root, choose either path. For Rust, use a current stable Rust toolchain.

```sh
cargo install --path . --locked
rafna
```

Press **Ctrl+B**, release it, then press **%** for columns or **"** for rows. All panes share the chosen direction. Use **Ctrl+B** then **n** or **p** to switch, and type `exit` to close the active shell. Press **Ctrl+B** twice to send it through. Try `rafna --run 'pwd'` to start with a command. New shells start in the directory where you launched rafna.

### Blood requirements

Use [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25), Git and the [native UI prerequisites](https://github.com/anomalyco/blood/tree/v0.0.25/pkg/ui). On macOS use Xcode Command Line Tools 16.3 or newer. On Linux install Clang 19+, Vulkan, wgpu-native v29 and development headers for Wayland, XCB, xkbcommon, FreeType, HarfBuzz and Fontconfig **before** building. Windows support is unverified.

```sh
mkdir -p build
blood pkg fetch
blood build afna.main --release -o build/afna
./build/afna
```

For the npm launcher use Node.js 22+. Run `npm install -g .` from the checkout or install the published package. On first launch it fetches locked Blood dependencies and compiles locally into `~/.cache/afenestra/<platform>-<arch>/<version>/build`. No compiler runs during npm installation. To reuse a local build and its optional helpers, set `export AFNA_BIN="$PWD/build/afna"` in the checkout. Both launchers accept this path to a **native** executable. Leave it unset when using the default npm build.

### As a macOS app

```sh
afna install-app
```

This puts `Afenestra.app` into `~/Applications`, so it starts from Spotlight, the Finder or the Dock, without another
terminal. The app is a copy of the program `afna` starts, with `blood-browser` when that is
beside it, and the library for [graphical programs](#graphical-programs) when SDL2 is installed. It is built and signed on your Mac, for your Mac: run the command again after an update.

Scenes open in the Bloo3D-Ray checkout beside Afenestra's, or in the one from Homebrew. For one elsewhere:
`BLOO3D_RAY=~/code/bloo3D-ray afna install-app`. The app finds `node` through your login shell.

## Using afna

```sh
afna                       # start with one shell
afna --view scene.3draft   # watch a file while another tool edits it
afna scene.3draft          # use Bloo3D-Ray if available
afna run ./game            # optional macOS guest library
afna web https://example.com
```

The window opens with the name and the version, and gives way to the shell when that writes its first words, or to any
key or click. On macOS the version also stays in the corner of the title bar. Most of the wait is the shell reading its
own start files: `time zsh -lic exit` tells how long that takes.

Inside Afenestra the last three use the tile you type them in, and the terminal is back when they end.
Anywhere else they open a new window. `afna open SCENE`, `afna run PROGRAM` and `afna web ADDRESS` say which one you mean.

| Keys on macOS | Elsewhere | |
| --- | --- | --- |
| Cmd+D | Ctrl+Shift+O | split to the right |
| Shift+Cmd+D | Ctrl+Shift+E | split down |
| Cmd+W | Ctrl+Shift+W | close the tile |
| Cmd+Alt+arrows | Ctrl+Alt+arrows | go to the tile on that side |
| Cmd+[, Cmd+] | Ctrl+Shift+[, Ctrl+Shift+] | go to the previous, the next tile |
| Cmd+1 to Cmd+9 | Ctrl+Shift+1 to 9 | go to a tile by its number |
| Shift+Cmd+Enter | Ctrl+Shift+Enter | fill the window with the tile, and back |
| Cmd+J | Ctrl+Shift+J | the terminal behind a scene or a program, and back |
| Shift+Cmd+G | Ctrl+Shift+G | record the terminals as an animated GIF, and stop |
| Shift+Cmd+R | Ctrl+Shift+R | record the window as a movie, and stop |
| Cmd+. | Ctrl+Shift+. | send Ctrl+C to the tile's shell, which ends a program |

Drag the line between two tiles to resize them. A new tile starts in the folder of the one it came from, and
`exit` closes a tile. Closing one where something still runs asks first. The original desktop workflow was tested on macOS.

### Recording

Shift+Cmd+G starts an animated GIF and Shift+Cmd+R a movie; either of them ends it. The title bar says afterwards where
the file is: in `~/Movies`, or in the home folder if there is none. From a shell in a tile:

```sh
afna record gif            # the whole window, all its tiles
afna record movie --tile   # only this tile
afna record demo.mp4       # a file of your own: .gif or .mp4
afna record 2 --duration 30 --output demo.mp4   # tile 2, for half a minute
afna record 3 --fps 15 --output demo.gif
afna record stop
afna screenshot            # the window as a .png in ~/Pictures
afna screenshot 4 --output preview.png
```

Tiles have the numbers that Cmd+1 to Cmd+9 go by: in reading order. The commands come back at once and say where the file
goes, or why there is none, with an exit code for scripts. There is one recording at a time.

**The red sign:** while something is recorded, a red strip with REC and the time lies over it: over the tile, or over all
of them. Afenestra draws it outside the tile, so no program can cover it, and it is not in the film. When another tile asked
for the recording, the strip says which one. The tile is a little lower meanwhile, so its text may move by a row. A
screenshot shows a strip for a moment after it was taken.

- **GIF:** for terminals. It has one pixel a point, 12 pictures a second (`--fps` up to 50) and 256 colours in each, and only what
  changed is stored, so it stays small. If other tiles show a program, a scene or a web page, only the tile with the
  keyboard is recorded; such a tile itself needs a movie.
- **Movie:** everything a tile can show, in full resolution and 30 pictures a second (`--fps` up to 60), as an `.mp4` (H.264; HEVC for
  very large windows) that QuickTime and browsers play. It has no sound, and works only on macOS so far.

Afenestra records its own drawing, so macOS asks for no permission, and neither the title bar nor other windows get into
it. Anything a terminal shows does, passwords and addresses included: look at a recording before you share it. The size
stays as it was at the start: when the window grows, the rest is cut off. Closing the window or the recorded tile saves it.

### Files

```sh
afna files                 # this folder
afna files --below ~/Movies
```

The list is text, in the tile of the shell. The file under the bar is shown in a second tile: right of the list in a wide
tile, otherwise below (`--beside` and `--below` choose). The preview goes with the list.

| File | Preview |
| --- | --- |
| code and other texts | coloured by [markblood](https://github.com/Pengeszikra/markblood) if it is installed, markdown drawn |
| pictures: PNG, JPEG, WebP, HEIC, TIFF, BMP and more | by Afenestra (HEIC, TIFF, ICO and AVIF on macOS) |
| GIFs and movies | by Afenestra, over and over, without sound |
| HTML and SVG | in Blood Browser; the scripts of a page run as soon as the bar is on it |
| folders | what is in them |

| Key | |
| --- | --- |
| up, down, j, k, g, G, wheel | choose |
| Enter, right, l | open: a folder in the list, a text in markblood, a film or a page in this tile, a scene in the editor |
| left, h, Backspace | the folder above |
| / | only names with these letters; Escape shows all again |
| J, K, space | scroll the preview of a text; the wheel over it does too |
| . | hidden files |
| p | the preview, off and on |
| q | quit |

Texts over 1 MB are shown without colours, and only their start.

### Playing recordings

```sh
afna play demo.mp4         # also without "play"
afna play --loop demo.gif  # again and again
afna play --mute demo.mp4  # without its sound
afna play photo.jpg        # a picture, until q
```

The film plays in the tile, and the terminal is back when it is over. Any `.gif` works, and on macOS any `.mp4`, `.mov` or
`.m4v` that the system can decode, with its sound.

| Key | |
| --- | --- |
| space, or a click | pause, go on |
| left, right | back, forward: a tenth of the film, at most five seconds |
| Home | the start |
| q, Escape | close |

A bar along the lower edge shows how far the film is while it is paused and after each of these keys. A click on the bar goes there.

### The editor

Scenes open in [Bloo3D-Ray](https://github.com/Pengeszikra/bloo3D-ray). Afenestra looks where `BLOO3D_RAY` points, or
for its checkout beside its own, then for the one from Homebrew on the `PATH`. A checkout needs the built `bloo3d-ray`
program, and both need `node` (22 or newer) on the `PATH`.
The editor has all its own keys and commands; its [README](https://github.com/Pengeszikra/bloo3D-ray#editor) lists them.
`/save NAME` writes the scene to Downloads, and `/quit` brings the terminal back.

Closing a tile or the window with unsaved changes warns first; closing again within 30 seconds gives them up.
The editor does not read a scene again when its file changes, because that could undo your work.

The editor draws in a hidden window and Afenestra shows its frames, about 30 a second.

### Graphical programs

Programs that draw with SDL2 and OpenGL run in a tile:

```sh
afna ./game
afna --light ./game
```

The program needs no changes. Its window stays hidden, its frames appear in the tile, and the pointer and the
keyboard go back to it. Several can run at once, one in each tile.

`--light` draws one pixel a point instead of the full Retina resolution. The picture is coarser and much faster:
[Wyoming](https://github.com/Pengeszikra/wyoming-space-station) runs at about 55 frames a second on an M1, against 16 to 25 without it.

This needs macOS, SDL2 from Homebrew and the Command Line Tools:

```sh
brew install sdl2
```

The npm launcher and `afna install-app` then build a small library beside the program by themselves. If you start
`build/afna` directly, build it with `sh native/build.sh`.

- Only a program's first OpenGL window is shown.
- The program has to load SDL2 as a shared library, the same one the library was built with. Programs with SDL2
  built in, or protected by a hardened runtime, open their own window as usual. So does a program that a script starts
  through a system tool such as `/bin/sh`.
- A program that holds the mouse gets its movement, but the pointer stays free. At the edge of the tile the look
  goes on turning by itself.

### Web pages

```sh
afna https://example.com
afna web example.com
afna web                # an empty page, with the keyboard in the address bar
```

Pages are drawn by [Blood Browser](https://github.com/context-dot-dev/blood-browser), which has no window of its own.
`native/get-browser.sh` fetches the release this was tried with (13 MB, for Apple silicon) and checks its SHA-256.
Afenestra also takes the program `BLOOD_BROWSER` names, or a `blood-browser` on the `PATH`.

| Keys on macOS | Elsewhere | |
| --- | --- | --- |
| Cmd+L | Ctrl+L | type an address, or words to search for with DuckDuckGo |
| Cmd+[, Cmd+] | Ctrl+[, Ctrl+] | back, forward |
| Cmd+R | Ctrl+R | load the page again, or stop loading |
| Cmd+C, Cmd+X, Cmd+V | Ctrl+C, Ctrl+X, Ctrl+V | copy, cut, paste |

- There is no sound or video, and heavy web apps can be slow or broken. Some sites turn the browser away as a bot.
- Its authors say it had no security audit yet. Do not sign in to accounts that matter, and do not open pages you do
  not trust.
- Every page starts without cookies, and they are gone when it closes. Downloads are refused.
- A link that wants a new window opens in the same tile. Questions a page asks in a dialog are answered with no.

### The viewer

With `--view`, or without bloo3D-ray, scenes open in a plain viewer. It reads a scene again whenever its file
changes and the camera stays where it is, so a tool in the terminal can edit what you see.

| Keys and pointer | |
| --- | --- |
| drag, arrows | turn the scene |
| right drag, Shift+drag | move it |
| wheel, `+`, `-` | closer, away |
| `0`, `F` | the saved view, the whole model |
| `q`, Escape | back to the terminal |

`afna --screenshot out.png scene.3draft` draws the window to a file without opening it.

The viewer reads `3draft-scene` versions 1 to 3 and only displays them. It does not edit scenes or play
joints and animations. Of the saved view it uses only the camera and the background.

## Development and releases

Blood sources live in `src/`, optional native helpers in `native/`, the npm launcher in `npm/` and the Rust binary in `rust/`. The npm module also exports frozen project metadata and `afenestra/logo.svg`.

Run from a clean `main` checkout with npm publish access. Preview the next version: this runs the tests, builds the Homebrew package into `dist/` and shows it, and publishes nothing.

```sh
npm run release -- --dry-run
```

The version uses the local date and a three-digit daily counter. For example, `26.12.31001` becomes `26.12.31002` on the same day and `27.1.1001` on January 1, 2027.

```sh
blood pkg fetch
blood test
cargo test --locked
npm run release
```

The release script pulls with fast-forward only, runs npm tests, updates the shared version in the npm, Blood and Rust sources and lockfiles, builds the Homebrew package and publishes to npm. Then it commits and tags the version, pushes both, puts the package on GitHub and its formula into [homebrew-tap](https://github.com/Pengeszikra/homebrew-tap#releases), which is expected beside this folder and is cloned there when it is missing. It needs a logged in `gh`. If publishing to npm fails, it restores the local versions. If anything fails after that, this does the rest, and with a version after it repairs an older one:

```sh
npm run release -- --homebrew
```

It does not publish to crates.io.

To publish the same version on crates.io, use the resulting clean checkout.

```sh
cargo publish --dry-run --locked
cargo publish --locked
```

Adapted from [3Draft Nexus](https://github.com/Pengeszikra/3draft-nexus/tree/9c2b1d841dd3839d732b82483d68a4ae8d3bb725), which builds on [mesh3ll](https://github.com/Pengeszikra/mesh3ll). The original Nexus artwork remains in `assets/3draft-nexus.svg`.

[MIT license](LICENSE) · [Disclaimer](DISCLAIMER.md) · [Felelősségi nyilatkozat](DISCLAIMER.hu.md)
