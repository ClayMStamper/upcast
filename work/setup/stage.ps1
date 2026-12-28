# Builds the two setup payloads from the working app:
#   core.zip   - Upcast, icon, avatars, quick start, Node.js, TikTok chat and song request helpers
#   voices.zip - the text to speech helper and its voice engine (optional in setup)
param([string]$Out = "$PSScriptRoot\stage")
$ErrorActionPreference = 'Stop'
$work = Split-Path $PSScriptRoot
$app  = "$env:LOCALAPPDATA\Programs\Upcast"          # avatars and node_modules as tested
$guide = "$app\Quick-start.txt"
if (-not (Test-Path "$app\live\node_modules")) {      # not installed: use this folder's own files
    $app = $work; $guide = "$(Split-Path $work)\outputs\Quick-start.txt"
}
$live = "$app\live"
if (-not (Test-Path "$live\node_modules")) { throw 'The Node packages are missing. Run "npm ci" in work\live first.' }
if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
$core = "$Out\core"; $voice = "$Out\voices"
New-Item -ItemType Directory -Force "$core\live\node_modules","$voice\live\node_modules" | Out-Null

Copy-Item "$work\Upcast.exe","$work\brand\upcast.ico" $core
Copy-Item $guide $core
Copy-Item "$app\avatars" "$core\avatars" -Recurse
Copy-Item (Get-Command node).Source "$core\live\node.exe"
Copy-Item "$work\live\tiktok.mjs","$work\live\live-studio.mjs","$work\live\package.json" "$core\live"
# Song requests: the Spotify helper, its modules and the Spicetify extension (tests stay out).
Copy-Item "$work\live\spotify.mjs","$work\live\spotify-api.mjs","$work\live\requests-core.mjs","$work\live\spicetify-bridge.mjs","$work\live\spicetify-install.mjs","$work\live\spicetify-extension.js" "$core\live"
Copy-Item "$work\live\tts.mjs","$work\live\voice-pick.mjs","$work\live\voice-files.mjs" "$voice\live"

$coreList  = node "$PSScriptRoot\closure.mjs" "$live\package-lock.json" tiktok-live-connector
$voiceList = node "$PSScriptRoot\closure.mjs" "$live\package-lock.json" kokoro-js
function Copy-Package($rel, $dest) {
    $from = Join-Path $live ($rel -replace '/', '\')
    if (-not (Test-Path $from)) { return }   # optional, for other platforms: not installed
    $to   = Join-Path $dest ('live\' + ($rel -replace '/', '\'))
    New-Item -ItemType Directory -Force (Split-Path $to) | Out-Null
    # Only the package itself; nested node_modules are listed (and copied) on their own.
    robocopy $from $to /E /XD node_modules /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "copy failed: $rel" }
}
foreach ($p in $coreList) { Copy-Package $p $core }
foreach ($p in $voiceList) { if ($coreList -notcontains $p) { Copy-Package $p $voice } }

# The voice engine ships native builds for every platform: keep Windows x64 only.
$bin = "$voice\live\node_modules\onnxruntime-node\bin\napi-v3"
Get-ChildItem $bin -Directory | ? Name -ne 'win32' | Remove-Item -Recurse -Force
Get-ChildItem "$bin\win32" -Directory | ? Name -ne 'x64' | Remove-Item -Recurse -Force

foreach ($part in 'core','voices') {
    $mb = (Get-ChildItem "$Out\$part" -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
    "{0}: {1:N0} MB" -f $part, $mb
}
