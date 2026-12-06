<#
.SYNOPSIS
    Thu log serial esp_wifi_template qua UART. Cong COM lay tu .vscode\arduino.yaml.

.DESCRIPTION
    Khong hardcode COMx: port duoc resolve boi script\flash\ComPort.ps1.

    -Seconds > 0 : thu log trong N giay roi kill (agent dung de soi boot).
    -Seconds 0   : chay lien tuc (Ctrl+C de dung) - dung cho VS Code task.
    Luon kill tien trinh sau khi thu xong: chi 1 tien trinh duoc giu cong COM.

.PARAMETER NoReset
    Khong toggle DTR/RTS khi mo cong (arduino-cli: -c dtr=off -c rts=off).
    Mac dinh mo cong se reset board de bat log tu bootloader; tren vai board
    tren vai board viec giu DTR/RTS lam board nam im trong reset va khong in
    gi -> dung -NoReset de doc log luc board dang chay.

.EXAMPLE
    .\script\flash\Monitor-Uart.ps1                  # 15 s roi kill
    .\script\flash\Monitor-Uart.ps1 -Seconds 0       # chay lien tuc
    .\script\flash\Monitor-Uart.ps1 -ComPort <COMx> -Out .build\monitor_out.txt
#>
[CmdletBinding()]
param(
    [int]    $Seconds   = 15,
    [int]    $Baud      = 115200,
    [string] $ComPort   = '',
    [switch] $Auto,
    [switch] $NoReset,
    [string] $Out       = '',
    [switch] $Timestamp,
    [string] $Root      = ''
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'ComPort.ps1')

function Write-Step { param([string]$m) Write-Host "==> $m" -ForegroundColor Cyan }
function Write-Warn { param([string]$m) Write-Host "!!  $m" -ForegroundColor Yellow }
function Write-Err  { param([string]$m) Write-Host "XX  $m" -ForegroundColor Red }

if (-not $Root) { $Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path }

$cli = if ($env:ARDUINO_CLI) { $env:ARDUINO_CLI } else { 'C:\ArduinoCLI\arduino-cli.exe' }
if (-not (Test-Path -LiteralPath $cli)) {
    $cmd = Get-Command 'arduino-cli' -ErrorAction SilentlyContinue
    if (-not $cmd) { Write-Err "Khong thay arduino-cli ($cli). Dat bien ARDUINO_CLI."; exit 1 }
    $cli = $cmd.Source
}

$port = Get-ConfiguredComPort -Root $Root -ComPort $ComPort -AllowAuto:$Auto

$args = @('monitor', '-p', $port, '-c', "baudrate=$Baud", '-q')
if ($NoReset) { $args += @('-c', 'dtr=off', '-c', 'rts=off') }
if ($Timestamp) { $args += '--timestamp' }

$resetNote = if ($NoReset) { ' (no reset)' } else { '' }
Write-Step "Serial Monitor $port @ $Baud$resetNote"
Write-Warn 'Chi 1 tien trinh duoc giu cong COM (dong Serial Monitor / Tera Term / Teleplot khac).'

if ($Seconds -le 0) {
    Write-Host '    Chay lien tuc - Ctrl+C de dung.' -ForegroundColor DarkGray
    & $cli @args
    exit $LASTEXITCODE
}

if (-not $Out) { $Out = Join-Path $Root '.build\monitor_out.txt' }
$outDir = Split-Path -Parent $Out
if ($outDir -and -not (Test-Path -LiteralPath $outDir)) { New-Item -ItemType Directory -Path $outDir -Force | Out-Null }
$errFile = "$Out.err"

$proc = Start-Process -FilePath $cli -ArgumentList $args -RedirectStandardOutput $Out `
                      -RedirectStandardError $errFile -PassThru -NoNewWindow
Write-Host "    thu $Seconds s -> $Out" -ForegroundColor DarkGray
Start-Sleep -Seconds $Seconds
if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }
Start-Sleep -Milliseconds 300

if (Test-Path -LiteralPath $Out) { Get-Content -LiteralPath $Out }
Write-Host ''
Write-Host '    (da kill monitor - cong COM da duoc giai phong)' -ForegroundColor DarkGray
exit 0
