param(
    [string]$Toolchain = (Join-Path $PSScriptRoot 'build/stage2/llvm-mingw-20261202-ucrt-x86_64')
)

$ErrorActionPreference = 'Stop'
$tools = Join-Path (Resolve-Path -LiteralPath $Toolchain).Path 'bin'
$output = New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'build/qar')
$sources = @(Get-ChildItem (Join-Path $PSScriptRoot 'src/*.cpp') | ForEach-Object FullName)

Push-Location $PSScriptRoot
try {
    & "$tools/llvm-windres.exe" -I res res/app.rc "$output/app.res"
    if ($LASTEXITCODE -ne 0) { throw 'Resource compilation failed' }

    & "$tools/clang++.exe" --target=x86_64-w64-windows-gnu `
        -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -DNTDDI_VERSION=0x0A000002 `
        -include dxgi1_3.h -std=c++17 -O2 -DNDEBUG -municode -mwindows -static `
        @sources "$output/app.res" -o "$output/Qar-Setup.exe" `
        -ld3d11 -ldxgi -ld2d1 -ldwrite -ldcomp -ldwmapi -lshcore `
        -luser32 -lgdi32 -lshell32 -lole32 -luuid -ladvapi32 -lcomctl32
    if ($LASTEXITCODE -ne 0) { throw 'Qar build failed' }
} finally {
    Pop-Location
}
