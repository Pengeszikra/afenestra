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
