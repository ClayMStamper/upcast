# Builds Upcast-Setup.exe: the setup program with core.zip, voices.zip and a trailer appended.
# Run after building Upcast.exe:  powershell -File work\setup\build-setup.ps1
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot; $work = Split-Path $here; $root = Split-Path $work
& "$here\stage.ps1" | Write-Host

# Compile the setup program (its icon is the Upcast icon).
cmd /c ""$here\build-stub.cmd"" | Out-Host
if ($LASTEXITCODE) { throw 'setup build failed' }

# Pack the two parts with Windows' tar (zip format, deflate).
foreach ($part in 'core', 'voices') {
    $zip = "$here\$part.zip"; if (Test-Path $zip) { Remove-Item $zip }
    tar.exe -a -cf $zip -C "$here\stage\$part" .
    if ($LASTEXITCODE) { throw "zip failed: $part" }
}

# Glue: stub + core + voices + trailer (magic, offsets and lengths).
$out = "$root\outputs\Upcast-Setup.exe"
$stub = [IO.File]::ReadAllBytes("$here\setup-stub.exe")
$fs = [IO.File]::Create($out)
try {
    $fs.Write($stub, 0, $stub.Length)
    $coreOff = $fs.Position
    $c = [IO.File]::OpenRead("$here\core.zip");   $c.CopyTo($fs); $coreLen = $c.Length; $c.Close()
    $voiceOff = $fs.Position
    $v = [IO.File]::OpenRead("$here\voices.zip"); $v.CopyTo($fs); $voiceLen = $v.Length; $v.Close()
    $bw = New-Object IO.BinaryWriter($fs)
    $magic = [Text.Encoding]::ASCII.GetBytes("UPCAST-PAYLOAD2"); $bw.Write($magic); $bw.Write([byte]0)
    $bw.Write([uint64]$coreOff); $bw.Write([uint64]$coreLen); $bw.Write([uint64]$voiceOff); $bw.Write([uint64]$voiceLen)
    foreach ($part in 'core', 'voices') { $bw.Write([uint64]((Get-ChildItem "$here\stage\$part" -Recurse -File | Measure-Object Length -Sum).Sum)) }
    $bw.Flush()
} finally { $fs.Close() }
"Upcast-Setup.exe: {0:N0} MB  (core {1:N0} MB, voices {2:N0} MB)" -f ((Get-Item $out).Length/1MB), ($coreLen/1MB), ($voiceLen/1MB)
