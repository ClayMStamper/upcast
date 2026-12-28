// Test fixture: echoes each stdin line back as "echo <fields...>"; prints its arguments first.
process.stdout.write(['args', ...process.argv.slice(2)].join('\t') + '\n');
let pending = '';
process.stdin.setEncoding('utf8');
process.stdin.on('data', c => {
    pending += c; let e;
    while ((e = pending.indexOf('\n')) >= 0) { process.stdout.write('echo\t' + pending.slice(0, e) + '\n'); pending = pending.slice(e + 1); }
});
process.stdin.on('end', () => process.exit(0));
