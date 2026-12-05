<#
.SYNOPSIS
    Resolver cong COM dung chung cho esp_wifi_template (nguon duy nhat: .vscode\arduino.yaml).

.DESCRIPTION
    Khong hardcode COMx o bat ky script / tai lieu nao. Thu tu uu tien:
      1. -ComPort <COMx>        tham so goi (override 1 lan)
      2. $env:ESP_WIFI_COM        bien moi truong (override 1 lan, khong sua file)
      3. .vscode\arduino.yaml   truong 'port:'  <-- NGUON DUY NHAT
      4. -AllowAuto             CHI khi co dung 1 cong serial (uu tien USB); >=2 cong => tu choi doan
    Khong tim duoc => throw kem danh sach cong dang co (hoac tra '' khi -Quiet).

    File nay KHONG tu chay gi khi dot-source, khong ghi file, khong mo cong.

.EXAMPLE
    . .\script\flash\ComPort.ps1
    $port = Get-ConfiguredComPort -Root (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
#>

function Get-ArduinoYamlPath {
    param([Parameter(Mandatory)][string] $Root)
    return (Join-Path $Root '.vscode\arduino.yaml')
}

function Get-ArduinoYamlValue {
    param(
        [Parameter(Mandatory)][string] $Key,
        [Parameter(Mandatory)][string] $Root
    )
    $yaml = Get-ArduinoYamlPath -Root $Root
    if (-not (Test-Path -LiteralPath $yaml)) { return '' }
    $pattern = '^\s*' + [regex]::Escape($Key) + ':\s*(.+?)\s*$'
    $hit = Select-String -LiteralPath $yaml -Pattern $pattern | Select-Object -First 1
    if (-not $hit) { return '' }
    return $hit.Matches[0].Groups[1].Value.Trim().Trim('"').Trim("'")
}

function Get-YamlPort {
    param([Parameter(Mandatory)][string] $Root)
    return (Get-ArduinoYamlValue -Key 'port' -Root $Root)
}

function Get-AvailableComPorts {
    param([string] $ArduinoCli = '')

    $list = @()
    $cli = $ArduinoCli
    if (-not $cli) {
        $cmd = Get-Command 'arduino-cli' -ErrorAction SilentlyContinue
        if ($cmd) { $cli = $cmd.Source }
        elseif (Test-Path -LiteralPath 'C:\ArduinoCLI\arduino-cli.exe') { $cli = 'C:\ArduinoCLI\arduino-cli.exe' }
    }

    if ($cli) {
        try {
            $raw = & $cli board list 2>$null
            foreach ($line in @($raw)) {
                if ($line -match '^(COM\d+)\s+serial\s+Serial Port\s*(\(USB\))?\s*(.*)$') {
                    $list += [pscustomobject]@{
                        Port = $Matches[1]
                        Usb  = [bool]$Matches[2]
                        Info = $Matches[3].Trim()
                    }
                }
            }
        }
        catch { }
    }

    if ($list.Count -eq 0) {
        try {
            foreach ($p in [System.IO.Ports.SerialPort]::GetPortNames()) {
                $list += [pscustomobject]@{ Port = $p; Usb = $false; Info = '' }
            }
        }
        catch { }
    }

    return @($list | Sort-Object -Property Port -Unique)
}

function Format-AvailableComPorts {
    param($Ports)
    $arr = @($Ports)
    if ($arr.Count -eq 0) { return '(khong thay cong serial nao)' }
    return ($arr | ForEach-Object {
        if ($_.Info -and $_.Info -ne 'Unknown') { "$($_.Port) ($($_.Info))" } else { $_.Port }
    }) -join ', '
}

function Get-ConfiguredComPort {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory)][string] $Root,
        [string] $ComPort = '',
        [switch] $AllowAuto,
        [switch] $Quiet,
        [string] $ArduinoCli = ''
    )

    $port   = ''
    $origin = ''

    if ($ComPort) {
        $port = $ComPort.Trim();        $origin = '-ComPort'
    }
    elseif ($env:ESP_WIFI_COM) {
        $port = $env:ESP_WIFI_COM.Trim(); $origin = 'ESP_WIFI_COM'
    }
    else {
        $fromYaml = Get-YamlPort -Root $Root
        if ($fromYaml) { $port = $fromYaml; $origin = '.vscode\arduino.yaml (port)' }
    }

    if (-not $port -and $AllowAuto) {
        $all = @(Get-AvailableComPorts -ArduinoCli $ArduinoCli)
        $usb = @($all | Where-Object { $_.Usb })
        if ($usb.Count -eq 1) {
            $port = $usb[0].Port; $origin = 'auto-detect (1 cong USB)'
        }
        elseif ($usb.Count -eq 0 -and $all.Count -eq 1) {
            $port = $all[0].Port; $origin = 'auto-detect (1 cong)'
        }
    }

    if (-not $port) {
        if ($Quiet) { return '' }
        $available = Format-AvailableComPorts -Ports (Get-AvailableComPorts -ArduinoCli $ArduinoCli)
        throw ('Khong xac dinh duoc cong COM. Sua ''port:'' trong .vscode\arduino.yaml, ' +
               'hoac dat $env:ESP_WIFI_COM / -ComPort. Dang thay: ' + $available)
    }

    Write-Verbose "COM = $port (nguon: $origin)"
    return $port
}
