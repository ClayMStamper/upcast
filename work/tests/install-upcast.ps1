# Installs the freshly built Upcast.exe (and any helper files named) and reopens Upcast.
# Run from the user's own shell, so Upcast uses the real settings folder:
#   powershell -ExecutionPolicy Bypass -File work\tests\install-upcast.ps1 [live\tts.mjs ...]
#   -NotLive skips the upload check (when the user says they're not streaming).
param([switch]$NotLive, [Parameter(ValueFromRemainingArguments = $true)][string[]]$Live = @())
$work = Split-Path $PSScriptRoot -Parent
$dst = "$env:LOCALAPPDATA\Programs\Upcast"

$up = ((Get-Counter '\Network Interface(*)\Bytes Sent/sec' -SampleInterval 2 -MaxSamples 2).CounterSamples | Measure-Object CookedValue -Sum).Sum / 2 * 8 / 1e6
Write-Host ("upload {0:N2} Mbps" -f $up)
if ($up -ge 3 -and -not $NotLive) { Write-Host 'Looks live: not restarting Upcast.'; exit 1 }

# Ask Upcast to save its settings first (its save timer), then close it.
Add-Type -Namespace UpcastInstall -Name W -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern System.IntPtr FindWindowW(string c, string t);
[DllImport("user32.dll")] public static extern System.IntPtr SendMessageW(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l);
'@
$viewer = [UpcastInstall.W]::FindWindowW($null, 'Upcast')
if ($viewer -ne [IntPtr]::Zero) { [void][UpcastInstall.W]::SendMessageW($viewer, 0x113, [IntPtr]2, [IntPtr]::Zero); Start-Sleep -Milliseconds 500 }
Get-Process Upcast -ErrorAction SilentlyContinue | ForEach-Object { Write-Host "closing Upcast $($_.Id)"; Stop-Process -Id $_.Id -Force }
Start-Sleep 1

Copy-Item "$work\Upcast.exe" "$dst\Upcast.exe" -Force
foreach ($f in $Live) { Copy-Item (Join-Path "$work\live" ($f -replace '^live\\', '')) "$dst\live\" -Force }
Write-Host ("installed Upcast.exe{0}" -f $(if ($Live) { ' and ' + ($Live -join ', ') } else { '' }))
Start-Process "$dst\Upcast.exe"
Write-Host 'Upcast reopened'
