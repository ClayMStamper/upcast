# Prints a few non-secret Upcast settings as the user's own shell sees them (never keys or tokens).
$ini = "$env:LOCALAPPDATA\Upcast\layout.ini"
$i = Get-Item $ini; Write-Host ("{0}  {1} bytes, written {2}" -f $ini, $i.Length, $i.LastWriteTime)
Get-Content $ini -Encoding Unicode | Where-Object { $_ -match '^(TikTokUser|Problem|Scene|Auto|Structy|Layouts|Pointer|Divider|PanelTab|UIScale|ZoomTop|ZoomBottom|Viewers|VoiceOn)\w*=' } | ForEach-Object { Write-Host "   $_" }
Get-ChildItem "$env:LOCALAPPDATA\Upcast" -Filter 'layout*' | ForEach-Object { Write-Host ("   file {0}  {1}  {2}" -f $_.Name, $_.Length, $_.LastWriteTime) }
