# publish-firmware.ps1 - builds the firmware WITHOUT broker_secrets.h and publishes it for automatic OTA updates.
#
# The .bin becomes public on GitHub Pages, so the build is made from a temporary copy of the sketch that leaves
# out broker_secrets.h. Bump FIRMWARE_VERSION in config.h first: bots only install a strictly newer version.
# Run from the repository root:  .\publish-firmware.ps1
$ErrorActionPreference = 'Stop'
$env:PATH += ';C:\Windows\System32\WindowsPowerShell\v1.0'   # arduino-cli's build steps call powershell
$root   = $PSScriptRoot
$sketch = Join-Path $root 'firmware\stage3\EmotionSync'
$cli    = 'C:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
$fqbn   = 'esp32:esp32:esp32:PartitionScheme=min_spiffs'

$version = (Select-String -Path (Join-Path $sketch 'config.h') -Pattern 'FIRMWARE_VERSION\s*=\s*"([^"]+)"').Matches[0].Groups[1].Value
Write-Host "Publishing firmware $version"

$tmp = Join-Path ([IO.Path]::GetTempPath()) ("emosync-publish-" + [guid]::NewGuid().ToString('N'))
$clean = Join-Path $tmp 'EmotionSync'
New-Item -ItemType Directory -Path $clean | Out-Null
Copy-Item (Join-Path $sketch '*') $clean -Recurse
Remove-Item (Join-Path $clean 'broker_secrets.h') -ErrorAction SilentlyContinue   # never ship the broker login
if (Get-ChildItem $clean -Recurse -Filter 'broker_secrets.h') { throw 'broker_secrets.h is still in the build folder' }

& $cli compile --fqbn $fqbn --output-dir (Join-Path $tmp 'out') $clean
if ($LASTEXITCODE -ne 0) { throw 'compile failed' }
$bin = Join-Path $tmp 'out\EmotionSync.ino.bin'
$sha = (Get-FileHash $bin -Algorithm SHA256).Hash.ToLower()

$ErrorActionPreference = 'Continue'   # git writes harmless warnings to stderr; exit codes are checked instead
function Invoke-Git { & git @args; if ($LASTEXITCODE -ne 0) { throw "git $args failed" } }
Push-Location $root
try {
  Invoke-Git fetch -q origin
  $wt = Join-Path $tmp 'pages'
  Invoke-Git worktree add -q $wt origin/gh-pages --detach
  Copy-Item $bin (Join-Path $wt "firmware-$version.bin")
  $manifest = "{`n  `"version`": `"$version`",`n  `"url`": `"https://adityak1911.github.io/Emosync/firmware-$version.bin`",`n  `"sha256`": `"$sha`"`n}`n"
  [IO.File]::WriteAllText((Join-Path $wt 'manifest.json'), $manifest)
  Push-Location $wt
  Invoke-Git add "firmware-$version.bin" manifest.json
  Invoke-Git commit -q -m "Publish firmware $version"
  Invoke-Git push -q origin HEAD:gh-pages
  Pop-Location
  Invoke-Git worktree remove --force $wt
} finally { Pop-Location }
Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
Write-Host "Done. Bots will pick up $version within about 6 hours (or at their next check after boot)."
