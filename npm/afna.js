#!/usr/bin/env node
import { cpSync, existsSync, mkdirSync, mkdtempSync, renameSync, rmSync } from 'node:fs';
import { homedir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';
import { version } from './index.js';
import { installApp } from './app.js';

const root = dirname(dirname(fileURLToPath(import.meta.url)));
const args = process.argv.slice(2);
const cache = join(homedir(), '.cache', 'afenestra', process.platform + '-' + process.arch);
const target = join(cache, version, 'build', 'afna');

function run(command, argv, cwd) {
  const result = spawnSync(command, argv, { stdio: 'inherit', cwd });
  if (result.error) {
    console.error('afna:', result.error.message);
    if (command === 'blood') console.error('Install Blood 0.0.25 or set AFNA_BIN to a native afna executable.');
    return 127;
  }
  return result.status ?? 1;
}

function main() {
  if (args[0] === '--version') { console.log('afna', version); return 0; }
  // The app is made of the program that afna would start.
  const start = args[0] === 'install-app' ? native => installApp(native, root) : native => run(native, args);
  const native = process.env.AFNA_BIN || join(root, 'build', 'afna');
  if (process.env.AFNA_BIN || existsSync(native)) return start(native);
  if (!existsSync(target)) {
    if (args[0] === '--help') {
      console.log('Afenestra — afna [--view] [SCENE.3draft] | run PROGRAM | web URL | install-app\nFirst launch builds with Blood 0.0.25. Set AFNA_BIN to use an existing build.');
      return 0;
    }
    mkdirSync(cache, {recursive:true, mode:0o700});
    const tmp = mkdtempSync(join(cache, 'build-'));
    try {
      for (const path of ['src','package.blood','package.lock']) cpSync(join(root,path),join(tmp,path),{recursive:true});
      mkdirSync(join(tmp,'build'));
      for (const step of [['pkg','fetch'],['build','afna.main','--release','-o','build/afna']]) {
        const status = run('blood', step, tmp);
        if (status) return status;
      }
      if (!existsSync(target)) renameSync(tmp, dirname(dirname(target)));
    } finally { rmSync(tmp,{recursive:true,force:true}); }
  }
  return start(target);
}
process.exitCode = main();
