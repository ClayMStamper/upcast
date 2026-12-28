# Measures the running Upcast for a few seconds and prints its perf.txt (frames painted per
# second, tick timing). Run from the user's own shell, which sees Upcast's real perf.txt.
param([int]$Seconds = 10)
Add-Type -Namespace UpcastPerf -Name W -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern System.IntPtr FindWindowW(string c, string t);
[DllImport("user32.dll")] public static extern System.IntPtr SendMessageW(System.IntPtr h, uint m, System.IntPtr w, System.IntPtr l);
'@
$viewer = [UpcastPerf.W]::FindWindowW('LCStreamPortraitV1', 'Upcast')
if ($viewer -eq [IntPtr]::Zero) { Write-Host 'Upcast is not running'; exit 1 }
$dump = 0x8000 + 77
[void][UpcastPerf.W]::SendMessageW($viewer, $dump, [IntPtr]::Zero, [IntPtr]::Zero)   # start fresh
Start-Sleep $Seconds
[void][UpcastPerf.W]::SendMessageW($viewer, $dump, [IntPtr]::Zero, [IntPtr]::Zero)
Get-Content "$env:LOCALAPPDATA\Upcast\perf.txt"
