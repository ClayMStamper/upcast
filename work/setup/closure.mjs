// Prints, one per line, the node_modules paths needed by a root dependency (from package-lock.json).
import fs from 'node:fs';
const [,, lockPath, root] = process.argv;
const lock = JSON.parse(fs.readFileSync(lockPath, 'utf8')).packages;
const seen = new Set();
function resolve(from, name) {          // node resolution: nearest node_modules up the tree
  let base = from;
  for (;;) {
    const p = (base ? base + '/' : '') + 'node_modules/' + name;
    if (lock[p]) return p;
    if (!base) return null;
    const i = base.lastIndexOf('/node_modules/');
    base = i < 0 ? '' : base.slice(0, i);
  }
}
function walk(p) {
  if (seen.has(p)) return; seen.add(p);
  const e = lock[p];
  for (const d of Object.keys({ ...(e.dependencies || {}), ...(e.optionalDependencies || {}), ...(e.peerDependencies || {}) })) {
    const r = resolve(p, d); if (r) walk(r);
  }
}
walk(resolve('', root));
for (const p of [...seen].sort()) console.log(p);
