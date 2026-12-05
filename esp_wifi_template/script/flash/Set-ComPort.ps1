<#
.SYNOPSIS
    Doi cong COM cho esp_wifi_template bang cach sua DUNG 1 dong 'port:' trong .vscode\arduino.yaml.

.DESCRIPTION
    Cong COM chi ton tai o mot noi: .vscode\arduino.yaml ('port:'). Tat ca task VS Code,
    script nap va tai lieu deu resolve dong nay luc chay => doi cong = chay script nay,
    KHONG phai sua file nao khac.

    -ComPort <COMx>  cong moi (bat buoc neu khong dung -Auto)
    -Auto            chon cong khi may chi co DUNG 1 cong serial (uu tien USB)
    -WhatIf          chi in thay doi, khong ghi file

.EXAMPLE
    .\script\flash\Set-ComPort.ps1 -ComPort <COMx>
    .\script\flash\Set-ComPort.ps1 -Auto
    .\script\flash\Set-ComPort.ps1 -ComPort <COMx> -WhatIf
#>
[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [string] $ComPort = '',
    [switch] $Auto,
    [string] $Root = ''
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'ComPort.ps1')

function Write-Step { param([string]$m) Write-Host "==> $m" -ForegroundColor Cyan }
function Write-Ok   { param([string]$m) Write-Host "OK  $m" -ForegroundColor Green }
function Write-Warn { param([string]$m) Write-Host "!!  $m" -ForegroundColor Yellow }
function Write-Err  { param([string]$m) Write-Host "XX  $m" -ForegroundColor Red }

if (-not $Root) { $Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path }
$yaml = Get-ArduinoYamlPath -Root $Root
if (-not (Test-Path -LiteralPath $yaml)) { Write-Err "Khong thay $yaml"; exit 1 }

$new = ''
if ($ComPort) {
    $new = $ComPort.Trim()
}
elseif ($Auto) {
    $all = @(Get-AvailableComPorts)
    $usb = @($all | Where-Object { $_.Usb })
    if ($usb.Count -eq 1) { $new = $usb[0].Port }
    elseif ($usb.Count -eq 0 -and $all.Count -eq 1) { $new = $all[0].Port }
    if (-not $new) {
        Write-Err ('Khong tu chon duoc cong: ' + (Format-AvailableComPorts -Ports $all) +
                   '. Hay dung -ComPort de chi dinh ro.')
        exit 1
    }
}
else {
    Write-Err 'Thieu -ComPort <COMx> (hoac -Auto). Khong doan cong.'
    exit 1
}

if ($new -notmatch '^COM\d+$') {
    Write-Err "Cong '$new' khong hop le (dang ky vong COM + so, vi du COMx)."
    exit 1
}

$old = Get-YamlPort -Root $Root

# Giu nguyen BOM / kieu xuong dong cua file goc.
$bytes = [IO.File]::ReadAllBytes($yaml)
$hasBom = ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF)
$text = [IO.File]::ReadAllText($yaml)

$pattern = '(?m)^(?<pre>[ \t]*port:[ \t]*)(?<val>[^\r\n]*?)(?<post>[ \t]*)$'
$matches = [regex]::Matches($text, $pattern)

if ($matches.Count -gt 1) {
    Write-Err "File co $($matches.Count) dong 'port:' - khong tu dong sua de tranh hong cau hinh."
    exit 1
}

if ($matches.Count -eq 0) {
    $eol = if ($text -match "`r`n") { "`r`n" } else { "`n" }
    if (-not $text.EndsWith("`n")) { $text += $eol }
    $text += "port: $new$eol"
    Write-Warn "File chua co 'port:' - da them dong moi."
}
else {
    if ($old -eq $new) {
        Write-Ok "Cong COM da la '$new' - khong doi gi."
        exit 0
    }
    $text = [regex]::Replace($text, $pattern, '${pre}' + $new + '${post}', 1)
}

Write-Step "port: '$old' -> '$new'   ($yaml)"
if (-not $PSCmdlet.ShouldProcess($yaml, "dat port: $new")) {
    Write-Warn 'WhatIf - khong ghi file.'
    exit 0
}

$enc = New-Object System.Text.UTF8Encoding($hasBom)
[IO.File]::WriteAllText($yaml, $text, $enc)

$check = Get-YamlPort -Root $Root
if ($check -ne $new) {
    Write-Err "Ghi xong nhung doc lai duoc '$check' (mong doi '$new')."
    exit 1
}
Write-Ok "Da doi cong thanh '$check'. Moi task/script se dung cong nay ngay lan chay sau."
exit 0
