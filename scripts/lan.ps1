# Windows PowerShell 5.1 / PowerShell 7. WSL 2 NAT only.
[CmdletBinding(SupportsShouldProcess)]
param(
    [ValidateSet('Check', 'Enable', 'Disable')]
    [string]$Action = 'Check',
    [Parameter(Mandatory)]
    [string]$LanIP,
    [ValidateRange(1, 65535)]
    [int]$Port = 8080,
    [string]$Distro = 'Ubuntu-24.04'
)

$ErrorActionPreference = 'Stop'
function Test-GamePrivateIPv4([string]$Address) {
    $parsed = $null
    return [IPAddress]::TryParse($Address, [ref]$parsed) -and
        $parsed.ToString() -eq $Address -and
        $Address -match '^(10\.|172\.(1[6-9]|2[0-9]|3[01])\.|192\.168\.)'
}

function Invoke-GamePortProxy([string[]]$Options) {
    $output = netsh.exe interface portproxy @Options
    if ($LASTEXITCODE -ne 0) { throw "netsh failed: $output" }
    return $output
}

function Get-GameProxy {
    $lines = Invoke-GamePortProxy @('show', 'v4tov4')
    foreach ($line in $lines) {
        $fields = $line.Trim() -split '\s+'
        if ($fields.Count -ne 4 -or $fields[1] -ne "$Port") { continue }
        if ($fields[0] -eq $LanIP) { return "$($fields[2])/$($fields[3])" }
    }
}

function Test-GameHttp([string]$TargetIP) {
    $mapping = "$($LanIP):$($Port):$($TargetIP):$Port"
    $body = curl.exe --noproxy '*' --silent --max-time 4 --connect-to $mapping "$url/test.html"
    return $LASTEXITCODE -eq 0 -and ($body -join '') -match '/js/socket\.js'
}

function Assert-GameAdmin {
    $user = [Security.Principal.WindowsIdentity]::GetCurrent()
    $principal = [Security.Principal.WindowsPrincipal]::new($user)
    if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        throw 'Open PowerShell as Administrator to enable or disable LAN access.'
    }
}

if (-not (Test-GamePrivateIPv4 $LanIP)) { throw 'Specify a private Windows LAN IPv4 address.' }
$url = "http://$($LanIP):$Port"
$name = "IT4062-MaSoi-$LanIP-$Port"
$marker = "IT4062 MaSoi NAT $LanIP/$Port to "
$listener = @('v4tov4', "listenaddress=$LanIP", "listenport=$Port", 'protocol=tcp')
$proxy = Get-GameProxy
$rule = Get-NetFirewallRule -Name $name -ErrorAction SilentlyContinue

# Cleanup must also work after Wi-Fi changes or WSL stops.
if ($Action -eq 'Disable') {
    if (-not $rule -and -not $proxy) { Write-Output 'Already disabled.'; return }
    if (-not $rule -or -not $rule.Description.StartsWith($marker) -or
        ($proxy -and $rule.Description -ne "$marker$proxy")) {
        throw 'Mapping ownership mismatch. No changes made. Inspect netsh interface portproxy show v4tov4.'
    }
    if ($PSCmdlet.ShouldProcess($url, 'Remove the IT4062 NAT mapping and firewall rule')) {
        Assert-GameAdmin
        if ($proxy) { Invoke-GamePortProxy (@('delete') + $listener) }
        Remove-NetFirewallRule -Name $name
        Write-Output 'LAN access removed.'
    }
    return
}

$ip = Get-NetIPAddress -AddressFamily IPv4 -IPAddress $LanIP -AddressState Preferred
if (@($ip).Count -ne 1) { throw 'Select one active Windows LAN IPv4 address.' }
$profile = Get-NetConnectionProfile -InterfaceIndex $ip.InterfaceIndex
$mode = wsl.exe -d $Distro --exec wslinfo --networking-mode
if ($LASTEXITCODE -ne 0 -or "$mode".Trim() -ne 'nat') {
    throw 'This helper requires WSL 2 NAT. See docs/lan.md for other configurations.'
}
$route = wsl.exe -d $Distro --exec ip -4 route get $LanIP
if ($LASTEXITCODE -ne 0 -or ($route -join ' ') -notmatch '\bsrc\s+([0-9.]+)') {
    throw 'Unable to determine the WSL IPv4 address.'
}
$wslIP = $Matches[1]
if (-not (Test-GamePrivateIPv4 $wslIP) -or $wslIP -eq $LanIP) { throw 'Invalid WSL NAT address.' }
$backend = Test-GameHttp $wslIP
$category = $profile.NetworkCategory
Write-Output "Windows: $LanIP ($($ip.InterfaceAlias), $category)"
Write-Output "WSL: $wslIP, HTTP backend ready: $backend"
Write-Output "LAN URL: $url/"
Write-Output "Portproxy target: $proxy | IT4062 firewall rule: $([bool]$rule)"
if ($Action -eq 'Check') {
    if ($proxy) { Write-Output "HTTP via Windows LAN IP: $(Test-GameHttp $LanIP)" }
    if ($category -ne 'Private') { Write-Warning 'Use a trusted Private network before enabling LAN.' }
    return
}

if ($category -ne 'Private') { throw 'LAN access requires a trusted Private network.' }
if (-not $backend) { throw 'Start make run-lan or make demo-lan with the same LAN_IP and PORT first.' }
if ((Get-Service iphlpsvc).Status -ne 'Running') { throw 'Windows IP Helper is not running.' }
$destination = "$wslIP/$Port"
if ($proxy -or $rule) {
    if ($proxy -eq $destination -and $rule -and $rule.Description -eq "$marker$destination") {
        Write-Output 'This mapping is already configured. Run Check to verify it.'
        return
    }
    throw 'Existing mapping or rule found. Disable the previous IT4062 mapping or use another port.'
}
$busy = Get-NetTCPConnection -State Listen -LocalPort $Port -ErrorAction SilentlyContinue |
    Where-Object { $_.LocalAddress -in @($LanIP, '0.0.0.0', '::') }
if ($busy) { throw 'Windows port already in use. Choose another port.' }
if (-not $PSCmdlet.ShouldProcess($url, "Forward to $destination and allow Private LAN TCP")) { return }
Assert-GameAdmin
$settings = @{
    Name = $name
    DisplayName = "IT4062 Ma Soi TCP $Port ($LanIP)"
    Description = "$marker$destination"
    Direction = 'Inbound'
    Action = 'Allow'
    Protocol = 'TCP'
    LocalAddress = $LanIP
    LocalPort = $Port
    InterfaceAlias = $ip.InterfaceAlias
    RemoteAddress = 'LocalSubnet'
    Profile = 'Private'
}
New-NetFirewallRule @settings | Out-Null
try {
    Invoke-GamePortProxy (@('add') + $listener + @("connectaddress=$wslIP", "connectport=$Port"))
} catch {
    Remove-NetFirewallRule -Name $name
    throw
}
Write-Output "Configured $url/ . Run Check and test from a second computer."
