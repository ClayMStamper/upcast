# Runs every Upcast test. Offline tests always; the live suite (drives the running Upcast)
# only with -Live.
#   powershell -ExecutionPolicy Bypass -File work\tests\run-all.ps1 [-Live] [-Seconds 12]
param([switch]$Live, [int]$Seconds = 12)
$work = Split-Path $PSScriptRoot
$root = Split-Path $work
$failed = @()
function Run($name, [scriptblock]$body) {
    Write-Host "`n== $name" -ForegroundColor Cyan
    $t = Get-Date
    & $body
    $ok = $LASTEXITCODE -eq 0
    Write-Host ("   {0} in {1:N1} s" -f $(if ($ok) { 'passed' } else { 'FAILED' }), ((Get-Date) - $t).TotalSeconds) -ForegroundColor $(if ($ok) { 'Green' } else { 'Red' })
    if (-not $ok) { $script:failed += $name }
}
Push-Location $root
try {
    Run 'build: layout and panel checks' { cmd /c work\zoomtest.cmd | Out-Null }
    Run 'layout, panel, parsing (zoomcheck)' { & work\check.exe }
    Run 'build: helper and input checks' { cmd /c work\tests\helpercheck.cmd | Out-Null }
    Run 'helper link, voices, chat fuzzing (helpercheck)' { Push-Location work; & .\helpercheck.exe; Pop-Location }
    Push-Location work\live
    Run 'your room from LIVE Studio' { node tests\live-studio-test.mjs }
    Run 'request rules' { node requests-test.mjs }
    Run 'request edge cases' { node tests\requests-edge-test.mjs }
    Run 'Spotify API (fake Spotify)' { node tests\spotify-api-test.mjs }
    Run 'Spicetify bridge' { node bridge-test.mjs }
    Run 'Spicetify end to end (real extension, pretend Spotify app)' { node tests\spicetify-e2e-test.mjs }
    Run 'request helper fuzzing' { node tests\protocol-fuzz-test.mjs }
    Run 'voice picking' { node tests\voice-pick-test.mjs }
    Run 'local voices load only when needed (real model)' { node tests\tts-local-test.mjs }
    Run 'local voice files checked at start' { node tests\voice-files-test.mjs }
    Pop-Location
    if ($Live) { Run 'live suite (running Upcast)' { powershell -ExecutionPolicy Bypass -File work\tests\live-suite.ps1 -Seconds $Seconds } }
} finally { Pop-Location }
Write-Host ''
if ($failed) { Write-Host ("FAILED: " + ($failed -join ', ')) -ForegroundColor Red; exit 1 }
Write-Host 'ALL PASSED' -ForegroundColor Green
