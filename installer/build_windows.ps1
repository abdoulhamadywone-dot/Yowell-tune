param(
    [ValidateSet("All", "x64", "x86")]
    [string]$Arch = "All",
    [ValidateSet("Release", "Debug")]
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot

function Build-Target([string]$Preset) {
    Write-Host "`n=== [YO WELL] Configuring $Preset ===" -ForegroundColor Cyan
    cmake --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed for $Preset" }

    Write-Host "`n=== [YO WELL] Building $Preset ===" -ForegroundColor Cyan
    cmake --build --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw "CMake build failed for $Preset" }

    Write-Host "`n=== [YO WELL] Running Unit Tests ($Preset) ===" -ForegroundColor Cyan
    ctest --preset $Preset
    if ($LASTEXITCODE -ne 0) { throw "Unit tests failed for $Preset" }
}

Push-Location $Root
try {
    if ($Arch -eq "All" -or $Arch -eq "x64") {
        Build-Target ("win-x64-" + $Config.ToLower())
    }
    if ($Arch -eq "All" -or $Arch -eq "x86") {
        Build-Target ("win-x86-" + $Config.ToLower())
    }

    $iscc = Get-Command iscc.exe -ErrorAction SilentlyContinue
    if ($iscc) {
        if ($Arch -eq "All" -or $Arch -eq "x64") { & $iscc.Source "$Root\installer\yowell_x64.iss" }
        if ($Arch -eq "All" -or $Arch -eq "x86") { & $iscc.Source "$Root\installer\yowell_x86.iss" }
    } else {
        Write-Host "`n[INFO] Inno Setup (iscc.exe) non trouvé : scripts .iss prêts dans installer\." -ForegroundColor Yellow
    }
}
finally {
    Pop-Location
}
