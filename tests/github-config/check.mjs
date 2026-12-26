// Checks .coderabbit.yaml against its schema, and .github/labeler.yml
// against sample paths. Run: npm install --ignore-scripts && npm test
import { readFileSync } from 'node:fs';
import Ajv from 'ajv/dist/2020.js';
import { load } from 'js-yaml';
import { minimatch } from 'minimatch';

const SCHEMA = 'https://coderabbit.ai/integrations/schema.v2.json';
const read = (p) => readFileSync(new URL(p, import.meta.url), 'utf8');
const errors = [];

// CodeRabbit
const response = await fetch(SCHEMA);
if (!response.ok) throw new Error(`${SCHEMA}: HTTP ${response.status}`);
const ajv = new Ajv({ strict: false, allErrors: true, validateFormats: false });
const validate = ajv.compile(await response.json());
if (!validate(load(read('../../.coderabbit.yaml'))))
  for (const e of validate.errors)
    errors.push(`.coderabbit.yaml ${e.instancePath}: ${e.message}`);

// Labels. Same matching as actions/labeler: minimatch with dot files.
const match = (file, glob) => minimatch(file, glob, { dot: true });
const matchers = {
  'any-glob-to-any-file': (file, globs) => globs.some((g) => match(file, g)),
  'all-globs-to-any-file': (file, globs) => globs.every((g) => match(file, g)),
};

const labels = Object.entries(load(read('../../.github/labeler.yml')))
  .filter(([name]) => name.startsWith('module/'));

function labelsFor(file) {
  return labels.filter(([, rules]) => rules.some((rule) =>
    rule['changed-files'].some((option) =>
      Object.entries(option).some(([kind, globs]) => {
        if (!matchers[kind]) throw new Error(`unsupported rule ${kind}`);
        return matchers[kind](file, [globs].flat());
      })))).map(([name]) => name).sort();
}

const used = new Set();
const cases = Object.entries(JSON.parse(read('label-cases.json')));
for (const [file, expected] of cases) {
  const actual = labelsFor(file);
  actual.forEach((name) => used.add(name));
  if (actual.join() !== [...expected].sort().join())
    errors.push(`${file}: expected [${expected}], got [${actual}]`);
}
for (const [name] of labels)
  if (!used.has(name)) errors.push(`${name}: no sample path`);

errors.forEach((e) => console.error(`FAIL ${e}`));
console.log(`${labels.length} labels, ${cases.length} paths, ${errors.length} errors`);
process.exit(errors.length ? 1 : 0);
