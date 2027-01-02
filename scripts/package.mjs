// The Homebrew package: afna with its launcher and helpers, and rafna. See release/homebrew.mjs in the tap.
import {cpSync, mkdirSync, readdirSync, writeFileSync} from 'node:fs';
import {homedir} from 'node:os';
import {dirname, join} from 'node:path';

/** The formula puts Homebrew's own path in place of this. */
const SDL = '@rpath/libSDL2-2.0.0.dylib';
export const libraries = [SDL];

export function pack({folder, run, read, copy}) {
  const target = process.arch === 'arm64' ? 'aarch64-apple-darwin' : 'x86_64-apple-darwin';
  mkdirSync(join(folder, 'build'));
  run('blood', ['pkg', 'fetch']);
  run('blood', ['check']);
  run('blood', ['test']);
  run('blood', ['build', 'afna.main', '--release', '-o', join(folder, 'build/afna')]);

  const guest = join(folder, 'build/afna-guest.dylib');
  run('sh', ['native/build.sh', guest]);
  const sdl = /^\s+(\S*libSDL2\S*\.dylib) /m.exec(read('otool', ['-L', guest]))[1];
  run('install_name_tool', ['-change', sdl, SDL, guest]);
  run('codesign', ['--force', '--sign', '-', guest]);

  // No path of this computer in what a panic would print.
  const RUSTFLAGS = `--remap-path-prefix=${homedir()}=/home -C strip=symbols`;
  run('cargo', ['test', '--locked', '--target', target], {RUSTFLAGS});
  run('cargo', ['build', '--release', '--locked', '--target', target], {RUSTFLAGS});
  copy(`target/${target}/release/rafna`, 'rafna');
  licenses({folder, target, read});

  // npm/afna.js is the command, as it is for npm: it finds build/afna here and builds nothing.
  for (const file of ['afna', 'app', 'guest', 'index']) copy(`npm/${file}.js`);
  for (const path of ['package.json', 'assets', 'native/get-browser.sh']) copy(path);
}

/** The licences of the crates that are in rafna. */
function licenses({folder, target, read}) {
  const {packages} = JSON.parse(read('cargo', ['metadata', '--format-version', '1', '--locked', '--filter-platform', target]));
  const linked = new Set(read('cargo', ['tree', '--locked', '--target', target, '-e', 'normal', '--prefix', 'none', '-f', '{p}'])
    .split('\n').map(line => line.split(' ').slice(0, 2).join(' ')));
  const list = [];
  for (const {name, version, license, manifest_path: manifest} of packages) {
    if (name === 'afenestra' || !linked.has(`${name} v${version}`)) continue;
    list.push(`${name} ${version}: ${license}`);
    const to = join(folder, 'licenses/crates', `${name}-${version}`);
    for (const file of readdirSync(dirname(manifest)).filter(file => /^(licen[cs]e|copying|notice|unlicense)/i.test(file))) {
      cpSync(join(dirname(manifest), file), join(to, file), {recursive: true});
    }
  }
  mkdirSync(join(folder, 'licenses/crates'), {recursive: true});
  writeFileSync(join(folder, 'licenses/crates/LIST.txt'), list.sort().join('\n') + '\n');
}
