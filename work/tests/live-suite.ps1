# Upcast live suite: drives the running Upcast and measures it.
#   Performance at 30 and 60 fps, every scene, a crowd of test viewers, a chat flood,
#   panel pages, helper crash recovery, and memory / handle growth across the run.
# Safe for the streamer's setup: refuses to run while live (upload above 3 Mbps), never sends
# song requests (they'd reach the real Spotify queue), never presses Test gift while voices
# are on (gifts are read aloud), and puts back the settings it changes (frame rate, Layouts,
# panel page).
# Run:  powershell -ExecutionPolicy Bypass -File work\tests\live-suite.ps1 [-Seconds 12]
param([int]$Seconds = 12, [switch]$SkipRecovery)
$ErrorActionPreference = 'Stop'
$work = Split-Path $PSScriptRoot
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$out = Join-Path $PSScriptRoot "results\live-$stamp"
New-Item -ItemType Directory -Force $out | Out-Null
$ini = "$env:LOCALAPPDATA\Upcast\layout.ini"
$perfFile = "$env:LOCALAPPDATA\Upcast\perf.txt"
$log = New-Object System.Collections.Generic.List[string]
function Say($t) { Write-Host $t; $log.Add($t) }
function Setting($name, $default) { $m = Get-Content $ini -Encoding Unicode | Select-String "^$name=(.*)$"; if ($m) { $m.Matches[0].Groups[1].Value } else { $default } }

Add-Type -AssemblyName System.Drawing
Add-Type -Language CSharp -TypeDefinition @'
using System;using System.Text;using System.Runtime.InteropServices;
public static class U{
 delegate bool CB(IntPtr h,IntPtr l);
 [DllImport("user32.dll")] static extern bool EnumWindows(CB f,IntPtr l);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h,StringBuilder s,int n);
 [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
 [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
 [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h,int id);
 [DllImport("user32.dll",CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h,uint m,IntPtr w,string l);
 [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h,uint m,IntPtr w,IntPtr l);
 [DllImport("user32.dll")] public static extern bool SendMessageTimeoutW(IntPtr h,uint m,IntPtr w,IntPtr l,uint flags,uint ms,out IntPtr r);
 public static IntPtr Find(int pid,string title,bool exact){IntPtr r=IntPtr.Zero;EnumWindows((h,l)=>{uint p;GetWindowThreadProcessId(h,out p);if(p!=pid)return true;var s=new StringBuilder(256);GetWindowTextW(h,s,256);var t=s.ToString();if(exact?t==title:t.Contains(title)){r=h;return false;}return true;},IntPtr.Zero);return r;}
 public static void Click(IntPtr p,double x,double y,double f){var l=(IntPtr)(((int)Math.Round(y*f)<<16)|(int)Math.Round(x*f));SendMessageW(p,0x201,(IntPtr)1,l);SendMessageW(p,0x202,IntPtr.Zero,l);}
 public static void Key(IntPtr h,int vk){SendMessageW(h,0x100,(IntPtr)vk,IntPtr.Zero);SendMessageW(h,0x101,(IntPtr)vk,(IntPtr)unchecked((int)0xC0000001));}
 // True when the window answers within ms (a frozen Upcast doesn't).
 public static bool Responds(IntPtr h,uint ms){IntPtr r;return SendMessageTimeoutW(h,0,IntPtr.Zero,IntPtr.Zero,2,ms,out r);}
}
'@

# ---- Preconditions
$proc = Get-Process Upcast -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $proc) { throw 'Upcast is not running' }
$up = ((Get-Counter '\Network Interface(*)\Bytes Sent/sec' -SampleInterval 2 -MaxSamples 2).CounterSamples | Measure-Object CookedValue -Sum).Sum / 2 * 8 / 1e6
if ($up -ge 3) { throw ("Upload is {0:N1} Mbps: you look live. Not running." -f $up) }
$viewer = [U]::Find($proc.Id, 'Upcast', $true)
if ($viewer -eq [IntPtr]::Zero) { throw 'Viewer window not found' }
$f = [double](Setting 'UIScale' 100) / 100
$orig = @{ FrameRate = [int](Setting 'FrameRate' 30); Layouts = [int](Setting 'Layouts' 63); PanelTab = [int](Setting 'PanelTab' 0)
           VoiceOn = [int](Setting 'VoiceOn' 0); VoiceAll = [int](Setting 'VoiceAll' 0); Viewers = [int](Setting 'Viewers' 0) }
Say "Upcast live suite  $stamp  (upload $([math]::Round($up,2)) Mbps, UI scale $f)"
Say ("Settings at start: frame rate {0}, layouts {1}, voices {2} (all chat {3}), characters {4}" -f $orig.FrameRate, $orig.Layouts, $orig.VoiceOn, $orig.VoiceAll, $orig.Viewers)

function Panel {
    $p = [U]::Find($proc.Id, 'Upcast controls', $false)
    if ($p -eq [IntPtr]::Zero -or -not [U]::IsWindowVisible($p)) { [U]::Key($viewer, 0x53); Start-Sleep -Milliseconds 700; $p = [U]::Find($proc.Id, 'Upcast controls', $false) }
    $p
}
function Tab($i) { [U]::Click((Panel), (56 + 67 * $i), 27, $f); Start-Sleep -Milliseconds 400 }
function Click($x, $y) { [U]::Click((Panel), $x, $y, $f); Start-Sleep -Milliseconds 150 }

# ---- Measuring
$results = New-Object System.Collections.Generic.List[object]
function PerfReset { [U]::SendMessageW($viewer, 0x8000 + 77, [IntPtr]0, [IntPtr]0) | Out-Null }
function Measure-Step($name, $secs = $Seconds, [scriptblock]$during = $null) {
    PerfReset
    $p = Get-Process -Id $proc.Id; $cpu0 = $p.TotalProcessorTime; $t0 = Get-Date
    $frozen = 0
    if ($during) { & $during }
    while (((Get-Date) - $t0).TotalSeconds -lt $secs) {
        if (-not [U]::Responds($viewer, 1000)) { $frozen++ }
        Start-Sleep -Milliseconds 250
    }
    $p.Refresh(); $cpu = ($p.TotalProcessorTime - $cpu0).TotalMilliseconds / ((Get-Date) - $t0).TotalMilliseconds * 100
    [U]::SendMessageW($viewer, 0x8000 + 77, [IntPtr]0, [IntPtr]0) | Out-Null
    $txt = Get-Content $perfFile -Raw
    $r = [ordered]@{ step = $name; cpuCore = [math]::Round($cpu, 1); frozenChecks = $frozen }
    foreach ($m in [regex]::Matches($txt, '(\w+)=([\d.]+)')) { if (-not $r.Contains($m.Groups[1].Value)) { $r[$m.Groups[1].Value] = [double]$m.Groups[2].Value } }
    foreach ($row in 'tick', 'tickGap', 'paint', 'frameGap') {
        $m = [regex]::Match($txt, "(?m)^$row count=(\d+) mean=([\d.]+) p50=([\d.]+) p95=([\d.]+) p99=([\d.]+) max=([\d.]+)")
        if ($m.Success) { $r["${row}P95"] = [double]$m.Groups[4].Value; $r["${row}Max"] = [double]$m.Groups[6].Value; $r["${row}Mean"] = [double]$m.Groups[2].Value }
    }
    $o = [pscustomobject]$r; $results.Add($o)
    Say ("  {0,-34} fps {1,5:N1}  cpu {2,5:N1}% core  tick p95 {3,5:N2} ms max {4,6:N1}  paint p95 {5,5:N2} max {6,6:N1}  gap max {7,6:N1}  mem {8,6:N1} MB  handles {9}  gdi {10}{11}" -f `
        $name, $o.framesPerSec, $o.cpuCore, $o.tickP95, $o.tickMax, $o.paintP95, $o.paintMax, $o.frameGapMax, $o.privateMB, $o.handles, $o.gdi, $(if ($frozen) { "  NOT RESPONDING x$frozen" } else { '' }))
    $o
}
function Shot($name) {
    $bmp = Join-Path $out "$name.bmp"
    & (Join-Path $work 'grab.exe') '=Upcast' $bmp | Out-Null
    if (Test-Path $bmp) {
        $b = [System.Drawing.Bitmap]::FromFile($bmp); $s = New-Object System.Drawing.Bitmap(270, 480)
        $g = [System.Drawing.Graphics]::FromImage($s); $g.InterpolationMode = 'HighQualityBicubic'; $g.DrawImage($b, 0, 0, 270, 480)
        $s.Save((Join-Path $out "$name.png"), [System.Drawing.Imaging.ImageFormat]::Png); $g.Dispose(); $b.Dispose(); $s.Dispose(); Remove-Item $bmp
    }
}
function Helpers { Get-CimInstance Win32_Process -Filter "Name='node.exe'" | Where-Object { $_.CommandLine -match 'Upcast\\live\\(\w+)\.mjs' } | ForEach-Object { [pscustomobject]@{ Id = $_.ProcessId; Script = $Matches[1] } } }

$start = Measure-Step 'idle, 30 fps (start)'
Shot '00-start'

# ---- Frame rate
Say 'Frame rate'
Tab 3; Click 300 508
$r60 = Measure-Step 'idle, 60 fps'
Click 200 508
Measure-Step 'idle, back to 30 fps' | Out-Null

# ---- Scenes (all six shown for the test, then your Layouts choice back)
Say 'Scenes'
Tab 3
$chips = @(); for ($s = 0; $s -lt 6; $s++) { if (-not ($orig.Layouts -band (1 -shl $s))) { $chips += $s; Click (69 + ($s % 3) * 107) (111 + 39 * [math]::Floor($s / 3)) } }
$names = 'LeetCode', 'Game', 'Algro', 'CSES', 'Chrome', 'Readest'
# Key 5 (other Chrome tabs) also turns Auto on, so the Chrome scene isn't swept here.
foreach ($s in 0, 1, 2, 3, 5) {
    [U]::Key($viewer, 0x31 + $s); Start-Sleep -Milliseconds 1500
    Measure-Step "scene $($names[$s])" ([math]::Max(5, [int]($Seconds / 2))) | Out-Null
    Shot ("10-scene-{0}" -f $names[$s])
}
# Back to the scene (or Auto) it was on.
if ($start.auto -eq 1) { [U]::Key($viewer, 0x41) } elseif ($start.scene -ge 0 -and $start.scene -ne 4) { [U]::Key($viewer, 0x31 + [int]$start.scene) }
Start-Sleep -Milliseconds 500
foreach ($s in $chips) { Click (69 + ($s % 3) * 107) (111 + 39 * [math]::Floor($s / 3)) }
Start-Sleep -Milliseconds 900   # Upcast saves settings a moment after a change
$back = [int](Setting 'Layouts' -1)
Say ("  Layouts put back: {0} (was {1})" -f $back, $orig.Layouts)

# ---- Crowd: 25 test viewers, then commands
Say 'Viewers'
Tab 1
$crowd = Measure-Step 'crowd of 25 test viewers' $Seconds { for ($i = 0; $i -lt 25; $i++) { Click 256 363 } }
Shot '20-crowd'
Measure-Step 'crowd + 12 test commands' $Seconds { for ($i = 0; $i -lt 12; $i++) { Click 296 441; Start-Sleep -Milliseconds 300 } } | Out-Null
Shot '21-crowd-commands'

# ---- Chat flood through the test chat (never "." lines, never !request)
Say 'Chat flood'
$panel = Panel; $edit = [U]::GetDlgItem($panel, 900)
$lines = 'gg', 'that was clean', 'what language is this', 'lol', 'nice one', '!dance', 'first time here', 'W stream', '!wave', 'how long have you been coding'
$flood = Measure-Step 'chat flood, 300 lines' $Seconds {
    for ($i = 0; $i -lt 300; $i++) {
        [U]::SendMessageW($edit, 0x000C, [IntPtr]0, ($lines[$i % $lines.Count] + " $i")) | Out-Null
        [U]::SendMessageW($edit, 0x100, [IntPtr]0x0D, [IntPtr]0) | Out-Null; [U]::SendMessageW($edit, 0x102, [IntPtr]0x0D, [IntPtr]0) | Out-Null
    }
}

# ---- Panel pages
Say 'Panel pages'
Measure-Step 'switching panel pages' 6 { for ($i = 0; $i -lt 12; $i++) { Tab ($i % 4) } } | Out-Null
Tab $orig.PanelTab

# ---- Helper recovery: end each helper, time until Upcast has it running again
if (-not $SkipRecovery) {
    Say 'Helper recovery'
    foreach ($h in Helpers) {
        $t0 = Get-Date; Stop-Process -Id $h.Id -Force
        $back = $null
        while (((Get-Date) - $t0).TotalSeconds -lt 20) {
            $n = Helpers | Where-Object { $_.Script -eq $h.Script -and $_.Id -ne $h.Id }
            if ($n) { $back = ((Get-Date) - $t0).TotalSeconds; break }
            Start-Sleep -Milliseconds 100
        }
        $results.Add([pscustomobject]@{ step = "recover $($h.Script)"; seconds = $back })
        Say ("  {0,-10} {1}" -f $h.Script, $(if ($back) { "back in {0:N1} s" -f $back } else { 'NOT BACK after 20 s' }))
    }
}

# ---- Settling: viewers leave, memory should come back down
Say 'Settling (60 s)'
Start-Sleep 45
Start-Sleep -Milliseconds 900
$end = Measure-Step 'idle at the end'
Shot '90-end'
Say ("Memory: {0:N1} MB at start, {1:N1} MB with the crowd, {2:N1} MB at the end; handles {3} -> {4}; GDI {5} -> {6}" -f `
    $start.privateMB, $crowd.privateMB, $end.privateMB, $start.handles, $end.handles, $start.gdi, $end.gdi)
Say ("Settings at the end: frame rate {0}, layouts {1}, scene {2} (was {3}), auto {4} (was {5})" -f (Setting 'FrameRate' '?'), (Setting 'Layouts' '?'), $end.scene, $start.scene, $end.auto, $start.auto)

$results | ConvertTo-Json -Depth 3 | Set-Content (Join-Path $out 'results.json') -Encoding UTF8
$log | Set-Content (Join-Path $out 'summary.txt') -Encoding UTF8
Say "Results: $out"
