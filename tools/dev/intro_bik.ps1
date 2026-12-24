# Makes an added arena's own show intro (arena\intro.bik) from a recording of it (any video), for the Universe.
#   tools\dev\intro_bik.ps1 -Video <recording.mp4> -Out <arena mod>\arena\intro.bik [-Start 3.5] [-Seconds 15] [-Crop W:H:X:Y]
# The picture is squeezed to 1024 x 512, as the game's own intros are. Needs ffmpeg and clang-cl (tools\env.ps1).
param([Parameter(Mandatory)][string]$Video, [Parameter(Mandatory)][string]$Out, [double]$Start = 0,
      [double]$Seconds = 15, [string]$Crop = "",
      [string]$Matrix = "bt709")  # (a recording in HD that names no colours is BT.709; the games' own movies: bt601)
$ErrorActionPreference = "Stop"
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$tmp = Join-Path $env:TEMP "wwe12_intro_bik"
New-Item -ItemType Directory -Force $tmp | Out-Null
. "$root\tools\env.ps1"
$exe = Join-Path $tmp "intro_bik.exe"
& clang-cl /nologo /O2 /D_CRT_SECURE_NO_WARNINGS "$PSScriptRoot\intro_bik.c" "/Fo$tmp\" "/Fe$exe"
if ($LASTEXITCODE) { throw "intro_bik.exe could not be built" }
$ff = (Get-Command ffmpeg -ErrorAction SilentlyContinue).Source
if (-not $ff) {
  $ff = (Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Recurse -Filter ffmpeg.exe -ErrorAction SilentlyContinue |
         Select-Object -First 1).FullName
}
if (-not $ff) { throw "ffmpeg not found" }
$inv = [Globalization.CultureInfo]::InvariantCulture
if ($Seconds -gt 23) { $Seconds = 23 }  # (the game's longest: WrestleMania's, 23 s)
$frames = [int]($Seconds * 30)
$filter = "fps=30000/1001,scale=1024:512:flags=lanczos:in_color_matrix=$Matrix"
if ($Crop) { $filter = "crop=$Crop,$filter" }
$line = '""{0}" -v error -ss {1} -i "{2}" -t {3} -an -vf "{4}" -f rawvideo -pix_fmt bgra - | "{5}" "{6}" {7}"' -f `
  $ff, $Start.ToString($inv), $Video, $Seconds.ToString($inv), $filter, $exe, $Out, $frames
[IO.File]::WriteAllText("$tmp\run.cmd", "@echo off`r`nchcp 65001 >nul`r`n" + $line.Substring(1, $line.Length - 2) + "`r`n",
                        (New-Object Text.UTF8Encoding $false))
& cmd /c "$tmp\run.cmd"
if ($LASTEXITCODE) { throw "the intro could not be made" }
Get-Item $Out | Select-Object FullName, Length
