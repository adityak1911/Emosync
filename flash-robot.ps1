# Installs what is missing, uploads one stage to the ESP32, reads the serial
# output and writes everything to logs\stageN-log.txt.
param([int]$Stage = 1, [string]$Port = 'auto', [int]$ListenSeconds = 60)

$ErrorActionPreference = 'Continue'
$root   = Split-Path -Parent $MyInvocation.MyCommand.Path
$sketch = [IO.Path]::Combine($root, 'firmware', "stage$Stage", 'EmotionSync')
$logDir = Join-Path $root 'logs'
$log    = Join-Path $logDir "stage$Stage-log.txt"
$url    = 'https://espressif.github.io/arduino-esp32/package_esp32_index.json'
$fqbn   = 'esp32:esp32:esp32:PartitionScheme=min_spiffs'  # 1.9MB per OTA app slot; stage 3 (BLE+WiFi+TLS) needs the room

New-Item -ItemType Directory -Force -Path $logDir | Out-Null
Set-Content -Path $log -Value "Stage $Stage on $Port, $(Get-Date -Format s)" -Encoding UTF8

function Say([string]$text) {
  Write-Host $text
  Add-Content -Path $log -Value $text -Encoding UTF8
}
function Stop-Here([string]$text) {
  Say "[RESULT] STOPPED: $text"
  exit 1
}
# Runs arduino-cli, shows and logs its output, and returns its exit code.
function Run-Cli([string[]]$cliArgs) {
  Say "> arduino-cli $($cliArgs -join ' ')"
  & $script:cli @cliArgs 2>&1 | ForEach-Object { Say "$_" }
  $script:code = $LASTEXITCODE
}

if (-not (Test-Path (Join-Path $sketch 'EmotionSync.ino'))) { Stop-Here "Sketch not found in $sketch" }

# 1. Find arduino-cli. Arduino IDE 2 includes a copy.
$inside = 'Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe'
$places = @()
if ($env:ARDUINO_CLI)  { $places += $env:ARDUINO_CLI }
if ($env:LOCALAPPDATA) { $places += (Join-Path $env:LOCALAPPDATA "Programs\$inside") }
if ($env:ProgramFiles) { $places += (Join-Path $env:ProgramFiles $inside) }
$cli = $places | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $cli) {
  $found = Get-Command arduino-cli -ErrorAction SilentlyContinue
  if ($found) { $cli = $found.Source }
}
if (-not $cli) { Stop-Here 'Arduino IDE 2 was not found. Install it from arduino.cc/en/software and run this again.' }
Say "Using $cli"

# 2. Find the ESP32 before the long downloads, by its USB chip.
$usbIds = 'VID_10C4|VID_1A86|VID_0403|VID_303A'  # Silicon Labs, WCH, FTDI, Espressif
$devices = @(Get-CimInstance Win32_PnPEntity -ErrorAction SilentlyContinue | Where-Object { $_.DeviceID -match $usbIds })
foreach ($d in $devices) { Say "USB device: $($d.Name) [error code $($d.ConfigManagerErrorCode)]" }
$ports = @([System.IO.Ports.SerialPort]::GetPortNames() | Sort-Object -Unique)
Say "Serial ports: $($ports -join ', ')"
if ($Port -eq 'auto') {
  $matching = @($devices | ForEach-Object { if ("$($_.Name)" -match '\((COM\d+)\)') { $Matches[1] } } | Where-Object { $ports -contains $_ } | Sort-Object -Unique)
  if ($matching.Count -eq 1) { $Port = $matching[0] }
  elseif ($matching.Count -gt 1) { Stop-Here "More than one USB serial device: $($matching -join ', '). Unplug the others and run this again." }
  elseif ($devices.Count -gt 0) { Stop-Here 'The ESP32 USB chip is connected but has no COM port. Its USB driver is probably missing.' }
  else { Stop-Here 'No ESP32 was found. Try another Micro-USB cable, one that carries data, and another USB port.' }
  Say "ESP32 found on $Port"
}
if ($ports -notcontains $Port) { Stop-Here "$Port was not found. Check the USB cable, or run flash-robot.cmd without a port." }

# 3. ESP32 board package, 3.x or newer.
$core = & $cli core list 2>$null | Where-Object { $_ -match '^esp32:esp32\s+(\d+)\.' } | Select-Object -First 1
$major = 0
if ("$core" -match '^esp32:esp32\s+(\d+)\.') { $major = [int]$Matches[1] }
if ($major -lt 3) {
  Say 'Installing the ESP32 board package. This is a large download.'
  Run-Cli @('core', 'update-index', '--additional-urls', $url)
  Run-Cli @('core', 'install', 'esp32:esp32', '--additional-urls', $url)
  if ($code -ne 0) { Stop-Here 'The ESP32 board package did not install.' }
} else { Say "Board package: $core" }

# 4. Display library, and NimBLE from stage 3 on, with what they need.
$libs = (& $cli lib list 2>$null) -join "`n"
if ($libs -notmatch 'Adafruit SH110X' -or $libs -notmatch 'Adafruit GFX' -or $libs -notmatch 'Adafruit BusIO') {
  Run-Cli @('lib', 'update-index')
  Run-Cli @('lib', 'install', 'Adafruit SH110X')
  if ($code -ne 0) { Stop-Here 'The display library did not install.' }
} else { Say 'Display libraries: already installed' }
if ($Stage -ge 3 -and $libs -notmatch 'NimBLE-Arduino') {
  Run-Cli @('lib', 'install', 'NimBLE-Arduino')
  if ($code -ne 0) { Stop-Here 'NimBLE-Arduino did not install.' }
} elseif ($Stage -ge 3) { Say 'NimBLE-Arduino: already installed' }
if ($Stage -ge 3 -and $libs -notmatch 'PubSubClient') {
  Run-Cli @('lib', 'install', 'PubSubClient')
  if ($code -ne 0) { Stop-Here 'PubSubClient did not install.' }
} elseif ($Stage -ge 3) { Say 'PubSubClient: already installed' }

# 5. Compile, then upload.
Run-Cli @('compile', '--fqbn', $fqbn, $sketch)
if ($code -ne 0) { Stop-Here 'The code did not compile.' }
Say 'Uploading. If you see "Connecting....", hold the BOOT button on the ESP32.'
Run-Cli @('upload', '-p', $Port, '--fqbn', $fqbn, $sketch)
if ($code -ne 0) { Stop-Here 'Upload failed. Close the Serial Monitor in Arduino IDE, hold BOOT, and run this again.' }

# 6. Restart the board and read what it prints.
$serial = New-Object System.IO.Ports.SerialPort $Port, 115200
$serial.ReadTimeout = 500
$serial.DtrEnable = $false
$serial.RtsEnable = $false
try { $serial.Open() } catch { Stop-Here "Uploaded, but $Port could not be opened: $($_.Exception.Message)" }
$serial.RtsEnable = $true
Start-Sleep -Milliseconds 150
$serial.RtsEnable = $false
Say "--- Serial output, $ListenSeconds seconds ---"
Write-Host ''
Write-Host '>>> Wait 3 seconds, tap the touch sensor 5 times, then hold it for 2 seconds. <<<' -ForegroundColor Yellow
Write-Host ''
$lines = New-Object System.Collections.Generic.List[string]
$end = (Get-Date).AddSeconds($ListenSeconds)
while ((Get-Date) -lt $end) {
  try {
    $line = $serial.ReadLine().Trim()
    if ($line) { $lines.Add($line); Say $line }
  } catch [System.TimeoutException] {
  } catch { Say "Serial read stopped: $($_.Exception.Message)"; break }
}
$serial.Close()

# 7. Summary. The picture and the LED still need a person's eyes.
$all = $lines -join "`n"
function Check([string]$name, [bool]$ok) {
  if ($ok) { Say "[PASS] $name" } else { Say "[FAIL] $name" }
}
Say '--- Summary ---'
Check 'ESP32 started' ($all -match '\[BOOT\]')
Check 'OLED answered' ($all -match '\[OLED\] Ready')
if ($Stage -eq 1) {
  Check 'Short touch seen' ($all -match 'Short touch')
  Check 'Long touch seen'  ($all -match 'Long touch')
}
Say '[RESULT] FINISHED'
