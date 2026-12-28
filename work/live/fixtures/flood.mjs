// Test fixture: prints 20,000 lines as fast as it can, then a last line, then idles.
let s = '';
for (let i = 0; i < 20000; i++) s += `line\t${i}\t${'x'.repeat(40)}\n`;
process.stdout.write(s);
process.stdout.write('done\n');
setInterval(() => {}, 1 << 30);
