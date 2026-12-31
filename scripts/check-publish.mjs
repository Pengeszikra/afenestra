import {readFileSync} from 'node:fs';
const {version} = JSON.parse(readFileSync('package.json', 'utf8'));
if (process.env.npm_config_dry_run !== 'true' && process.env.AFENESTRA_RELEASE_VERSION !== version) {
  console.error('Use npm run release to assign the shared Afenestra version before publishing.');
  process.exitCode = 1;
}
