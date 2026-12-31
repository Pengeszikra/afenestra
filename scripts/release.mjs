import {execFileSync} from 'node:child_process';
import {readFileSync, writeFileSync} from 'node:fs';
import {nextVersion, displayVersion, plan} from './version.mjs';

const git = (...args) => execFileSync('git', args, {encoding:'utf8'}).trim();
const run = (cmd, args, env = process.env) => execFileSync(cmd, args, {stdio:'inherit', env});
const npm = (args, env) => run(process.execPath, [process.env.npm_execpath, ...args], env);

function checkTree() {
  if (git('branch','--show-current') !== 'main') throw Error('Run release on main.');
  if (git('status','--porcelain','--untracked-files=no')) throw Error('Commit or stash tracked changes first.');
  const tracked = new Set(git('ls-files','-z').split('\0'));
  const [pkg] = JSON.parse(execFileSync(process.execPath,
    [process.env.npm_execpath, 'pack','--dry-run','--json','--ignore-scripts'], {encoding:'utf8'}));
  for (const {path} of pkg.files) {
    if (!tracked.has(path)) throw Error('Untracked npm package file: ' + path);
  }
  return tracked;
}

function release() {
  const args = process.argv.slice(2);
  if (args.some(arg => arg !== '--dry-run')) throw Error('Usage: npm run release [-- --dry-run]');
  const dry = args.includes('--dry-run') || process.env.npm_config_dry_run === 'true';
  if (!dry) {
    checkTree();
    const before = git('rev-parse','HEAD');
    run('git',['pull','--ff-only','origin','main']);
    if (before !== git('rev-parse','HEAD')) throw Error('Updated main. Run npm run release again.');
  }

  const {name, version} = JSON.parse(readFileSync('package.json','utf8'));
  const next = nextVersion(version);
  const files = plan(version, next);
  console.log(name + ': ' + version + ' -> ' + next + ' (' + displayVersion(next) + ')');
  if (dry) return;

  npm(['test']);
  const tracked = checkTree();
  const paths = files.map(f => f.path).filter(path => tracked.has(path));
  try {
    for (const {path, after} of files) writeFileSync(path, after);
    // prepack runs npm test again against the new version.
    npm(['publish','--access=public'], {...process.env, AFENESTRA_RELEASE_VERSION: next});
  } catch (error) {
    for (const {path, before} of files) writeFileSync(path, before);
    console.error('Restored local version files. Check the registry before retrying.');
    throw error;
  }

  const label = name + '@' + next;
  console.log('Published ' + label + ' to npm.');
  try {
    run('git',['commit','-m','release: ' + label,'--',...paths]);
    run('git',['push','origin','main']);
  } catch (error) {
    console.error('Already on npm. Finish the commit or push without republishing.');
    throw error;
  }
  console.log('To release the same version on crates.io, run cargo publish --locked');
}

try { release(); }
catch (error) {
  console.error('release: ' + error.message);
  process.exitCode = 1;
}
