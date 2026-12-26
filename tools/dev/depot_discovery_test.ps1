# Fake community repository for the launcher's DISCOVERY tab (no network, no game data).
# Makes Documents\wwe12_test\discovery_test\ with index.json, small .svrmod files of our own and thumbnails, plus bad
# entries the launcher must refuse (wrong SHA-256, too big, unsafe path, private mod, program inside).
# Then: set WWE12_DISCOVERY_DIR to that folder and open the launcher (tools\dev\lancer_test_discovery.bat).
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
Add-Type -AssemblyName System.Drawing

$root = Join-Path $env:USERPROFILE "Documents\wwe12_test\discovery_test"
if (Test-Path $root) { Remove-Item $root -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $root "mods"), (Join-Path $root "pics") | Out-Null

function New-Picture($path, $w, $h, $r, $g, $b, $text) {
  $bmp = New-Object System.Drawing.Bitmap $w, $h
  $gr = [System.Drawing.Graphics]::FromImage($bmp)
  $gr.Clear([System.Drawing.Color]::FromArgb($r, $g, $b))
  $font = New-Object System.Drawing.Font "Arial", ([int]($h / 8)), ([System.Drawing.FontStyle]::Bold)
  $gr.DrawString($text, $font, [System.Drawing.Brushes]::White, 6, [int]($h / 3))
  $gr.Dispose(); $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
}

function New-Mod($file, $manifest, $extra) {
  if (Test-Path $file) { Remove-Item $file }
  $zip = [System.IO.Compression.ZipFile]::Open($file, "Create")
  function Add-Text($name, $text) {
    $e = $zip.CreateEntry($name); $s = $e.Open(); $b = [System.Text.Encoding]::UTF8.GetBytes($text); $s.Write($b, 0, $b.Length); $s.Close()
  }
  Add-Text "manifest.txt" $manifest
  foreach ($k in $extra.Keys) { Add-Text $k $extra[$k] }
  $zip.Dispose()
}

$entries = @()
function Add-Entry($id, $name, $author, $type, $tags, $file, $created, $desc, [switch]$BadSha, [switch]$Private, [string]$UrlOverride) {
  $path = Join-Path $root "mods\$file"
  $hash = (Get-FileHash $path -Algorithm SHA256).Hash.ToLower()
  if ($BadSha) { $hash = "0" * 64 }
  $thumb = "pics/$id-thumb.png"; New-Picture (Join-Path $root $thumb) 256 144 (40 + $id.Length * 7 % 160) 60 120 $name
  New-Picture (Join-Path $root "pics/$id-big.png") 640 360 (40 + $id.Length * 7 % 160) 60 120 $name
  $url = if ($UrlOverride) { $UrlOverride } else { "mods/$file" }
  $script:entries += [ordered]@{
    id = $id; name = $name; author = $author; version = "1.0"; types = @($type); tags = $tags
    size = (Get-Item $path).Length; sha256 = $hash; url = $url; downloads = 0; upvotes = 0
    created = $created; updated = $created; description = $desc
    preview = $thumb; preview_size = (Get-Item (Join-Path $root $thumb)).Length; pics = @("pics/$id-big.png")
    port_version = "2.0.0"; private = [bool]$Private
  }
}

# Good mods (textures: one fake picture of ours inside; nothing from any game).
for ($i = 1; $i -le 30; $i++) {
  $id = "test-mod-{0:D2}" -f $i
  New-Mod (Join-Path $root "mods\$id.svrmod") "game=wwe12`ntype=textures`nid=$id`nname=Test mod $i`nauthor=Test`nversion=1.0`n" @{ "textures/test_$i.png" = "not a real picture $i" }
  Add-Entry $id "Test mod $i" ("Author " + ($i % 4)) "textures" @("test", "tag$($i % 3)") "$id.svrmod" ("2026-12-{0:D2}" -f (($i % 28) + 1)) "A harmless test mod number $i. It holds one fake file."
}

# Bad ones: the launcher must refuse each of them.
New-Mod (Join-Path $root "mods\bad-sha.svrmod") "game=wwe12`ntype=textures`nid=bad-sha`n" @{ "textures/x.png" = "x" }
Add-Entry "bad-sha" "BAD checksum" "Test" "textures" @("bad") "bad-sha.svrmod" "2026-12-01" "Index says another SHA-256: refused after download." -BadSha

New-Mod (Join-Path $root "mods\has-exe.svrmod") "game=wwe12`ntype=textures`nid=has-exe`n" @{ "textures/x.png" = "x"; "textures/run.exe" = "MZ" }
Add-Entry "has-exe" "BAD program inside" "Test" "textures" @("bad") "has-exe.svrmod" "2026-12-01" "Holds a .exe: refused at install."

New-Mod (Join-Path $root "mods\private-in-zip.svrmod") "game=wwe12`ntype=textures`nid=private-in-zip`nprivate=1`n" @{ "textures/x.png" = "x" }
Add-Entry "private-in-zip" "BAD private manifest" "Test" "textures" @("bad") "private-in-zip.svrmod" "2026-12-01" "Index forgot private; the manifest says private=1: refused at install."

New-Mod (Join-Path $root "mods\private-listed.svrmod") "game=wwe12`ntype=textures`nid=private-listed`nprivate=1`n" @{ "textures/x.png" = "x" }
Add-Entry "private-listed" "PRIVATE listed" "Test" "textures" @("bad") "private-listed.svrmod" "2026-12-01" "Index says private: never shown." -Private

New-Mod (Join-Path $root "mods\unsafe.svrmod") "game=wwe12`ntype=textures`nid=unsafe`n" @{ "textures/x.png" = "x" }
Add-Entry "unsafe-path" "BAD path" "Test" "textures" @("bad") "unsafe.svrmod" "2026-12-01" "url has '..': never shown." -UrlOverride "../outside/unsafe.svrmod"

$index = [ordered]@{ format = 1; name = "Test repository"; entries = $entries }
$json = $index | ConvertTo-Json -Depth 6
[System.IO.File]::WriteAllText((Join-Path $root "index.json"), $json, (New-Object System.Text.UTF8Encoding $false))
Write-Host "Done: $root ($($entries.Count) entries; 33 should show, the 3 'BAD' ones are refused when installed; 'PRIVATE listed' and 'BAD path' must stay hidden)"
