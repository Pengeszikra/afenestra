// afna install-app: Afenestra.app for the Finder, the Dock and Spotlight, made of the program built here.
import { chmodSync, copyFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, realpathSync, renameSync, rmSync, writeFileSync } from 'node:fs';
import { homedir } from 'node:os';
import { delimiter, dirname, join } from 'node:path';
import { spawnSync } from 'node:child_process';
import { version } from './index.js';
import { GUEST, ensureGuest } from './guest.js';

export const BUNDLE_ID = 'com.github.pengeszikra.afenestra';
const HELPERS = [GUEST, 'blood-browser'];

export const infoPlist = () => `<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
${Object.entries({
  CFBundleDevelopmentRegion: 'en',
  CFBundleDisplayName: 'Afenestra',
  CFBundleExecutable: 'afna',
  CFBundleIconFile: 'afenestra',
  CFBundleIdentifier: BUNDLE_ID,
  CFBundleInfoDictionaryVersion: '6.0',
  CFBundleName: 'Afenestra',
  CFBundlePackageType: 'APPL',
  CFBundleShortVersionString: version,
  CFBundleVersion: version,
  LSApplicationCategoryType: 'public.app-category.developer-tools',
  // What a program in a tile asks for, macOS asks in the name of the app. Without these it is ended instead.
  NSAppleEventsUsageDescription: 'A program in Afenestra wants to control another app.',
  NSCameraUsageDescription: 'A program in Afenestra wants to use the camera.',
  NSMicrophoneUsageDescription: 'A program in Afenestra wants to use the microphone.',
}).map(([key, value]) => `  <key>${key}</key>\n  <string>${value}</string>`).join('\n')}
  <key>NSHighResolutionCapable</key>
  <true/>
</dict>
</plist>
`;

const hasEditor = home => ['editor/native.mjs', 'bloo3d-ray'].every(path => existsSync(join(home, path)));

/** The Bloo3D-Ray to use from the app: the one BLOO3D_RAY names, the checkout beside this one, or the one on the
 *  PATH that has the editor, as Homebrew's does (the one from npm has not). */
export function findRay(root, env = process.env) {
  const given = env.BLOO3D_RAY || join(dirname(root), 'bloo3D-ray');
  if (hasEditor(given)) return realpathSync(given);
  if (env.BLOO3D_RAY) return '';
  for (const folder of (env.PATH ?? '').split(delimiter)) {
    const program = join(folder, 'bloo3d-ray');
    if (!folder || !existsSync(program)) continue;
    // Homebrew's own name for the newest version: the app must still find it after an update.
    const steady = join(dirname(folder), 'opt/bloo3d-ray/libexec');
    for (const home of [steady, dirname(realpathSync(program))]) if (hasEditor(home)) return home;
  }
  return '';
}

function tool(command, argv) {
  const { status, error, stderr } = spawnSync(command, argv, { encoding: 'utf8' });
  if (error || status) throw Error(command + ': ' + (error?.message || stderr.trim()));
}

/** Makes `folder`/Afenestra.app with the native program in it, in place of an older one. Returns its path,
 *  and why SDL2 programs cannot run in it, or ''. */
export function makeApp({ native, root, folder, ray = '' }) {
  const app = join(folder, 'Afenestra.app');
  if (existsSync(app)) {
    const plist = join(app, 'Contents', 'Info.plist');
    if (!existsSync(plist) || !readFileSync(plist, 'utf8').includes(`<string>${BUNDLE_ID}</string>`)) {
      throw Error(app + ' is something else; it was left as it is');
    }
  }
  mkdirSync(folder, { recursive: true });
  const tmp = mkdtempSync(join(folder, '.afenestra-'));
  try {
    const made = join(tmp, 'Afenestra.app');
    const programs = join(made, 'Contents', 'MacOS');
    const resources = join(made, 'Contents', 'Resources');
    mkdirSync(programs, { recursive: true });
    mkdirSync(resources);
    writeFileSync(join(made, 'Contents', 'Info.plist'), infoPlist());
    copyFileSync(join(root, 'assets', 'afenestra.icns'), join(resources, 'afenestra.icns'));
    if (ray) writeFileSync(join(resources, 'bloo3d-ray'), ray + '\n');
    const real = realpathSync(native);
    // One that is beside the program is taken as it is.
    const noGuest = existsSync(join(dirname(real), GUEST)) ? '' : ensureGuest(root, programs);
    for (const [from, name] of [[real, 'afna'], ...HELPERS.map(name => [join(dirname(real), name), name])]) {
      if (existsSync(from)) copyFileSync(from, join(programs, name));
      if (!existsSync(join(programs, name))) continue;
      chmodSync(join(programs, name), 0o755);
      if (name !== 'afna') tool('/usr/bin/codesign', ['--force', '--sign', '-', join(programs, name)]);
    }
    tool('/usr/bin/codesign', ['--force', '--sign', '-', made]);
    if (existsSync(app)) renameSync(app, join(tmp, 'old.app'));
    renameSync(made, app);
    return { app, noGuest };
  } finally {
    rmSync(tmp, { recursive: true, force: true });
  }
}

export function installApp(native, root) {
  if (process.platform !== 'darwin') { console.error('afna: install-app is for macOS'); return 1; }
  try {
    const ray = findRay(root);
    const { app, noGuest } = makeApp({ native, root, folder: join(homedir(), 'Applications'), ray });
    // So that Spotlight and the Dock know it at once. The app is fine without it.
    spawnSync('/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister', ['-f', app]);
    console.log('Installed ' + app + '\nStart it from Spotlight or the Finder. After an update run afna install-app again.');
    console.log(ray ? 'Scenes open in ' + ray : 'Bloo3D-Ray was not found, so scenes open in the viewer. To use it: BLOO3D_RAY=FOLDER afna install-app');
    if (noGuest) console.log('SDL2 programs cannot run in a tile yet: ' + noGuest + '\nThen run afna install-app again.');
    return 0;
  } catch (error) {
    console.error('afna: ' + error.message);
    return 1;
  }
}
