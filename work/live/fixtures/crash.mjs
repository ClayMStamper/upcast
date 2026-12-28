// Test fixture: exits at once, every time it is started.
process.stdout.write('crashing\n');
process.exit(3);
