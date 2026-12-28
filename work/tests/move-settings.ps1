# Run from the user's own shell: puts the settings file prepared beside this script
# (transfer-layout.ini) in place of Upcast's real one, with a backup, and reopens Upcast.
# The keys in it stay encrypted for this Windows user; nothing is printed.
$here = $PSScriptRoot
$src = Join-Path $here 'transfer-layout.ini'
$dir = "$env:LOCALAPPDATA\Upcast"
$ini = "$dir\layout.ini"
if (-not (Test-Path $src)) { Write-Host 'No transfer file; nothing done.'; exit 1 }

# Never while streaming.
$up = ((Get-Counter '\Network Interface(*)\Bytes Sent/sec' -SampleInterval 2 -MaxSamples 2).CounterSamples | Measure-Object CookedValue -Sum).Sum / 2 * 8 / 1e6
Write-Host ("upload {0:N2} Mbps" -f $up)
if ($up -ge 3) { Write-Host 'Looks live: not closing Upcast.'; exit 1 }

Get-Process Upcast -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "closing Upcast $($_.Id)"; Stop-Process -Id $_.Id -Force }
Start-Sleep 2
if (Test-Path $ini) { Copy-Item $ini "$dir\layout.before-copy.ini" -Force; Write-Host "backup: $dir\layout.before-copy.ini" }
Copy-Item $src $ini -Force
Remove-Item $src -Force
Write-Host 'settings copied'
foreach ($f in 'voice-blocked.txt', 'tts-models') { Write-Host ("   {0}: {1}" -f $f, $(if (Test-Path "$dir\$f") { 'present' } else { 'missing' })) }
Start-Process "$env:LOCALAPPDATA\Programs\Upcast\Upcast.exe"
Write-Host 'Upcast reopened'
Start-Sleep 3
& (Join-Path $here 'where-settings.ps1')
