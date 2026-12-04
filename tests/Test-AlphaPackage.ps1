param(
    [string]$Archive = (Join-Path $PSScriptRoot '../build/qar/Qar-0.1.0-alpha-candidate-x64.zip'),
    [switch]$DisposableProfile
)

$ErrorActionPreference = 'Stop'
$archivePath = (Resolve-Path -LiteralPath $Archive).Path
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip = [IO.Compression.ZipFile]::OpenRead($archivePath)
try {
    $expected = 'LICENSE-LayerSnow', 'Qar-Setup.exe', 'README.md'
    $entries = @($zip.Entries.FullName | Sort-Object)
    if (($entries -join '|') -ne ($expected -join '|')) { throw 'Unexpected alpha archive contents' }
    foreach ($entry in $zip.Entries) {
        if ($entry.Length -eq 0) { throw "Empty package entry: $($entry.Name)" }
    }
} finally {
    $zip.Dispose()
}
Get-FileHash -LiteralPath $archivePath
if (-not $DisposableProfile) { return }

$installDir = Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'Programs/Qar'
$settingsDir = Join-Path ([Environment]::GetFolderPath('ApplicationData')) 'Qar'
$programs = [Environment]::GetFolderPath('Programs')
$menuDir = Join-Path $programs 'Qar'
$legacyMenuLink = Join-Path $programs 'Qar.lnk'
$desktopLink = Join-Path ([Environment]::GetFolderPath('DesktopDirectory')) 'Qar.lnk'
$uninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\Qar'
$startupKey = 'Software\Microsoft\Windows\CurrentVersion\Run'
function Read-RegistryValue([string]$keyName, [string]$valueName) {
    $key = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($keyName)
    if ($key) { try { $key.GetValue($valueName) } finally { $key.Dispose() } }
}

foreach ($path in @($installDir, $settingsDir, $menuDir, $legacyMenuLink, $desktopLink)) {
    if (Test-Path -LiteralPath $path) { throw "Existing Qar data: $path" }
}
$existing = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($uninstallKey)
if ($existing) { $existing.Dispose(); throw 'Existing Qar uninstall registration' }
if ($null -ne (Read-RegistryValue $startupKey 'Qar')) { throw 'Existing Qar startup entry' }

Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class QarPackageProbe {
    [DllImport("user32.dll", CharSet=CharSet.Unicode)]
    public static extern IntPtr FindWindow(string cls, string title);
    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(IntPtr hwnd, out int pid);
}
'@
if ([QarPackageProbe]::FindWindow('Qar.MsgWnd', 'Qar') -ne [IntPtr]::Zero) { throw 'Qar is already running' }

function Start-QarProcess([string]$path, [string]$arguments) {
    $info = [Diagnostics.ProcessStartInfo]::new($path, $arguments)
    $info.UseShellExecute = $false
    $info.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
    [Diagnostics.Process]::Start($info)
}

function Invoke-QarCommand([string]$path, [string]$arguments) {
    $process = Start-QarProcess $path $arguments
    try {
        if (-not $process.WaitForExit(15000)) { throw "Timed out: $path" }
        if ($process.ExitCode -ne 0) { throw "Exit code $($process.ExitCode): $path" }
    } finally {
        if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit() }
        $process.Dispose()
    }
}

$temp = Join-Path ([IO.Path]::GetTempPath()) ('QarPackage-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $temp
$installed = Join-Path $installDir 'Qar.exe'
$uninstall = Join-Path $installDir 'uninstall.exe'
$sentinels = @((Join-Path $installDir 'qa-do-not-delete.txt'), (Join-Path $menuDir 'qa-do-not-delete.txt'))
try {
    Expand-Archive -LiteralPath $archivePath -DestinationPath $temp
    $setup = Join-Path $temp 'Qar-Setup.exe'
    $version = (Get-Item -LiteralPath $setup).VersionInfo.ProductVersion
    $hash = (Get-FileHash -LiteralPath $setup).Hash
    for ($pass = 1; $pass -le 2; ++$pass) {
        Invoke-QarCommand $setup '/quiet'
        if ((Get-FileHash -LiteralPath $installed).Hash -ne $hash -or
            (Get-FileHash -LiteralPath $uninstall).Hash -ne $hash -or
            (Read-RegistryValue $uninstallKey 'DisplayVersion') -ne $version -or
            (Read-RegistryValue $uninstallKey 'InstallLocation') -ne $installDir) {
            throw "Installation files or registration failed validation on pass $pass"
        }
        foreach ($link in 'Qar.lnk', 'Uninstall Qar.lnk') {
            if (-not (Test-Path -LiteralPath (Join-Path $menuDir $link) -PathType Leaf)) { throw "Missing shortcut: $link" }
        }
        if ((Test-Path -LiteralPath $desktopLink) -or $null -ne (Read-RegistryValue $startupKey 'Qar')) {
            throw 'Quiet install changed an optional startup or desktop setting'
        }
    }

    $process = Start-QarProcess $installed ''
    try {
        $ownsWindow = $false
        for ($i = 0; $i -lt 50 -and -not $process.HasExited; ++$i) {
            $hwnd = [QarPackageProbe]::FindWindow('Qar.MsgWnd', 'Qar')
            $owner = 0
            if ($hwnd -ne [IntPtr]::Zero) { $null = [QarPackageProbe]::GetWindowThreadProcessId($hwnd,[ref]$owner) }
            if ($owner -eq $process.Id) { $ownsWindow = $true; break }
            Start-Sleep -Milliseconds 100
        }
        if (-not $ownsWindow) { throw 'Installed Qar did not create its application window' }
    } finally {
        if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit() }
        $process.Dispose()
    }

    foreach ($path in $sentinels) { Set-Content -LiteralPath $path -Value 'Preserve unrelated files' }
    Invoke-QarCommand $uninstall '/quiet'
    for ($i = 0; $i -lt 50 -and (Test-Path -LiteralPath $uninstall); ++$i) { Start-Sleep -Milliseconds 100 }
    foreach ($path in @($installed, $uninstall, $settingsDir, (Join-Path $menuDir 'Qar.lnk'), (Join-Path $menuDir 'Uninstall Qar.lnk'))) {
        if (Test-Path -LiteralPath $path) { throw "Uninstall left Qar data: $path" }
    }
    $remaining = [Microsoft.Win32.Registry]::CurrentUser.OpenSubKey($uninstallKey)
    if ($remaining) { $remaining.Dispose(); throw 'Uninstall registration was left behind' }
    foreach ($path in $sentinels) {
        if ((Get-Content -LiteralPath $path) -ne 'Preserve unrelated files') { throw "Uninstall changed an unrelated file: $path" }
    }
    "PASS: Windows build $([Environment]::OSVersion.Version.Build), Qar $version, install/reinstall/start/uninstall."
} finally {
    foreach ($path in $sentinels) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    }
    foreach ($path in @($installDir, $menuDir)) {
        if ((Test-Path -LiteralPath $path) -and -not (Get-ChildItem -LiteralPath $path -Force | Select-Object -First 1)) {
            [IO.Directory]::Delete($path)
        }
    }
    foreach ($leaf in @('Qar-Setup.exe', 'LICENSE-LayerSnow', 'README.md')) {
        $path = Join-Path $temp $leaf
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    }
    [IO.Directory]::Delete($temp)
}
