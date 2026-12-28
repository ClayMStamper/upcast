# Shows what Upcast really has on this PC (settings and installed files), as seen from the
# user's own shell. Secret values are never printed, only whether they are there.
$ini = "$env:LOCALAPPDATA\Upcast\layout.ini"
$prog = "$env:LOCALAPPDATA\Programs\Upcast"
Write-Host "== settings: $ini"
if (Test-Path $ini) {
    $i = Get-Item $ini; Write-Host ("   {0} bytes, written {1}" -f $i.Length, $i.LastWriteTime)
    Get-Content $ini -Encoding Unicode | Where-Object { $_ -match '^(VoiceKey|SpotifyToken|SpotifyClient|SpicetifyKey|VoiceVolume|VoiceEngine|FrameRate|Layouts)=' } | ForEach-Object {
        $k, $v = $_ -split '=', 2
        if ($k -match 'Key|Token|Client') { Write-Host ("   {0}: {1}" -f $k, $(if ($v) { "present ($($v.Length) chars)" } else { 'EMPTY' })) }
        else { Write-Host "   $_" }
    }
} else { Write-Host '   (missing)' }
Write-Host "== installed: $prog"
foreach ($f in 'Upcast.exe', 'live\tts.mjs', 'live\voice-pick.mjs', 'live\spotify.mjs', 'live\requests-core.mjs') {
    $p = Join-Path $prog $f
    if (Test-Path $p) { $i = Get-Item $p; $h = (Get-FileHash $p -Algorithm SHA256).Hash.Substring(0, 12); Write-Host ("   {0,-22} {1,9} bytes  {2}  {3}" -f $f, $i.Length, $i.LastWriteTime, $h) }
    else { Write-Host ("   {0,-22} (missing)" -f $f) }
}
