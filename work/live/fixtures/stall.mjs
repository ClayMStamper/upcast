// Test fixture: starts, says so, then never reads stdin (like a helper stuck on heavy work).
process.stdout.write('ready\n');
setInterval(() => {}, 1 << 30);
