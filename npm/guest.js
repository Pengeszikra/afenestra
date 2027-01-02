// The library that brings SDL2 programs into a tile (native/guest.c). macOS only.
import { existsSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { spawnSync } from 'node:child_process';

export const GUEST = 'afna-guest.dylib';

/** Builds the library into `folder` unless a current one is there. Returns why it could not, or ''. */
export function ensureGuest(root, folder) {
  if (process.platform !== 'darwin') return 'it is for macOS';
  const source = join(root, 'native', 'guest.c');
  const library = join(folder, GUEST);
  // A package from Homebrew has the library ready, without its source.
  if (existsSync(library) && (!existsSync(source) || statSync(library).mtimeMs >= statSync(source).mtimeMs)) return '';
  const { status, error, stderr } = spawnSync('/bin/sh', [join(root, 'native', 'build.sh'), library], { encoding: 'utf8' });
  return status === 0 ? '' : error?.message || stderr.trim() || 'the compiler failed';
}
