import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import project, { name, version, tagline, status } from "afenestra";

test("public exports match the package and release date format", () => {
  const pkg = JSON.parse(readFileSync(new URL("../package.json", import.meta.url), "utf8"));
  assert.equal(name, pkg.name);
  assert.equal(pkg.name, "afenestra");
  assert.equal(pkg.bin.afna, "npm/afna.js");
  assert.equal(pkg.publishConfig.access, "public");
  assert.equal(version, pkg.version);
  assert.match(version, /^\d{2}\.([1-9]|1[0-2])\.([1-9]|[12]\d|3[01])\d{3}$/);
  assert.equal(status, "preview");
  assert.deepEqual(project, { name, version, tagline, status });
  assert.ok(Object.isFrozen(project));
});

test("the exported logo identifies Afenestra", () => {
  const svg = readFileSync(new URL(import.meta.resolve("afenestra/logo.svg")), "utf8");
  assert.match(svg, /Afenestra/);
});

import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
const cli = fileURLToPath(new URL('./afna.js', import.meta.url));

test('all manifests and the Blood CLI agree', () => {
  for (const file of ['../package.blood','../src/main.blood','../Cargo.toml']) {
    assert.ok(readFileSync(new URL(file, import.meta.url),'utf8').includes('"' + version + '"'));
  }
  assert.equal(spawnSync(process.execPath,[cli,'--version'],{encoding:'utf8'}).stdout.trim(),'afna '+version);
});

test('native arguments and nonzero exit codes survive the launcher', () => {
  const result = spawnSync(process.execPath,[cli,'-e','console.log(process.argv[1]);process.exit(7)','a b.3draft'],
    {encoding:'utf8', env:{...process.env, AFNA_BIN:process.execPath}});
  assert.equal(result.stdout.trim(),'a b.3draft');
  assert.equal(result.status,7);
});

import {nextVersion, plan} from '../scripts/version.mjs';

test('calendar releases increment locally and reset on a new day or year', () => {
  const dec31 = new Date(2026, 11, 31);
  assert.equal(nextVersion('26.12.31001', dec31), '26.12.31002');
  assert.equal(nextVersion('26.12.30999', dec31), '26.12.31001');
  assert.equal(nextVersion('26.12.31002', new Date(2027, 0, 1)), '27.1.1001');
  assert.throws(() => nextVersion('26.12.31999', dec31), /999/);
  assert.throws(() => nextVersion('27.1.1001', dec31), /backwards/);
});

test('one bump updates all six project versions including the Cargo lock entry', () => {
  const next = '99.12.31999';
  const changes = plan(version, next);
  assert.ok(changes.length >= 6);
  for (const {path, after} of changes) assert.ok(after.includes('"' + next + '"'), path);
});

import {existsSync, mkdirSync, mkdtempSync, readdirSync, realpathSync, rmSync, symlinkSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {BUNDLE_ID, findRay, makeApp} from './app.js';

const root = fileURLToPath(new URL('..', import.meta.url));

test('Bloo3D-Ray is where BLOO3D_RAY says, or beside the checkout', () => {
  const folder = mkdtempSync(join(tmpdir(), 'afna-ray-'));
  try {
    const ray = join(folder, 'bloo3D-ray');
    assert.equal(findRay(join(folder, 'afenestra'), {}), '');
    mkdirSync(join(ray, 'editor'), {recursive: true});
    writeFileSync(join(ray, 'editor/native.mjs'), '');
    writeFileSync(join(ray, 'bloo3d-ray'), '');
    assert.match(findRay(join(folder, 'afenestra'), {}), /bloo3D-ray$/);
    assert.match(findRay('/nowhere/afenestra', {BLOO3D_RAY: ray}), /bloo3D-ray$/);
    assert.equal(findRay(join(folder, 'afenestra'), {BLOO3D_RAY: '/nowhere'}), '');
    // On the PATH: a link to the program beside its editor. Homebrew's lasting name for it comes first.
    const brew = join(folder, 'brew');
    mkdirSync(join(brew, 'bin'), {recursive: true});
    symlinkSync(join(ray, 'bloo3d-ray'), join(brew, 'bin/bloo3d-ray'));
    const path = {PATH: '/nowhere:' + join(brew, 'bin')};
    assert.equal(findRay('/nowhere/afenestra', path), realpathSync(ray));
    mkdirSync(join(brew, 'opt/bloo3d-ray'), {recursive: true});
    symlinkSync(ray, join(brew, 'opt/bloo3d-ray/libexec'));
    assert.equal(findRay('/nowhere/afenestra', path), join(brew, 'opt/bloo3d-ray/libexec'));
    rmSync(join(ray, 'editor'), {recursive: true});
    assert.equal(findRay('/nowhere/afenestra', path), '');
  } finally { rmSync(folder, {recursive: true, force: true}); }
});

test('install-app makes a signed app, replaces its own and nothing else', {skip: process.platform !== 'darwin'}, () => {
  const folder = mkdtempSync(join(tmpdir(), 'afna-app-'));
  try {
    const make = ray => makeApp({native: '/usr/bin/true', root, folder, ray});
    const {app, noGuest} = make('/some/bloo3D-ray');
    const inside = path => join(app, 'Contents', path);
    assert.equal(readFileSync(inside('Resources/bloo3d-ray'), 'utf8'), '/some/bloo3D-ray\n');
    const plist = JSON.parse(spawnSync('/usr/bin/plutil', ['-convert', 'json', '-o', '-', inside('Info.plist')], {encoding: 'utf8'}).stdout);
    assert.equal(plist.CFBundleIdentifier, BUNDLE_ID);
    assert.equal(plist.CFBundleShortVersionString, version);
    assert.ok(existsSync(inside('MacOS/' + plist.CFBundleExecutable)));
    assert.ok(existsSync(inside('Resources/' + plist.CFBundleIconFile + '.icns')));
    assert.equal(spawnSync('/usr/bin/codesign', ['--verify', '--strict', app]).status, 0);
    assert.equal(existsSync(inside('MacOS/afna-guest.dylib')), noGuest === '');
    make('');
    assert.ok(!existsSync(inside('Resources/bloo3d-ray')));
    assert.deepEqual(readdirSync(folder), ['Afenestra.app']);
    writeFileSync(inside('Info.plist'), 'another app');
    assert.throws(() => make(''), /something else/);
    assert.equal(readFileSync(inside('Info.plist'), 'utf8'), 'another app');
  } finally { rmSync(folder, {recursive: true, force: true}); }
});

import {utimesSync} from 'node:fs';
import {ensureGuest} from './guest.js';

test('the library for SDL2 programs is built once, and again when its source is newer', {skip: process.platform !== 'darwin'}, () => {
  const folder = mkdtempSync(join(tmpdir(), 'afna guest-'));
  try {
    mkdirSync(join(folder, 'native'));
    writeFileSync(join(folder, 'native/guest.c'), '');
    writeFileSync(join(folder, 'native/build.sh'), 'echo x >>"$1"; echo built');
    const library = join(folder, 'afna-guest.dylib');
    assert.equal(ensureGuest(folder, folder), '');
    assert.equal(ensureGuest(folder, folder), '');
    assert.equal(readFileSync(library, 'utf8'), 'x\n');
    utimesSync(library, 1, 1);
    ensureGuest(folder, folder);
    assert.equal(readFileSync(library, 'utf8'), 'x\nx\n');
    writeFileSync(join(folder, 'native/build.sh'), 'echo "SDL2 is missing" >&2; exit 3');
    rmSync(library);
    assert.equal(ensureGuest(folder, folder), 'SDL2 is missing');
    writeFileSync(library, '');
    rmSync(join(folder, 'native'), {recursive: true});
    assert.equal(ensureGuest(folder, folder), '');
  } finally { rmSync(folder, {recursive: true, force: true}); }
});
