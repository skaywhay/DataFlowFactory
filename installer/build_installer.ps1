param(
    [string]$Version = ""
)

$ErrorActionPreference = "Stop"
$ProjectDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

if ([string]::IsNullOrWhiteSpace($Version)) {
    $cmakeText = Get-Content -Raw (Join-Path $ProjectDir "CMakeLists.txt")
    if ($cmakeText -match 'project\(DataflowFactory\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)') {
        $Version = $Matches[1]
    } else {
        $Version = "1.0.0"
    }
}

Write-Host "Building DataFlowFactory v$Version..."
& powershell -ExecutionPolicy Bypass -File (Join-Path $ProjectDir "build.ps1")
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

$distDir = Join-Path $ProjectDir "dist"
$releaseDir = Join-Path $ProjectDir "release"
if (Test-Path $distDir) { Remove-Item -Recurse -Force $distDir }
New-Item -ItemType Directory -Force -Path $distDir, $releaseDir | Out-Null

Copy-Item -Force (Join-Path $ProjectDir "DataflowFactory.exe") $distDir
Copy-Item -Force (Join-Path $ProjectDir "README.md") $distDir
Copy-Item -Force (Join-Path $ProjectDir "LICENSE") $distDir

$zipPath = Join-Path $releaseDir "DataFlowFactory-v$Version-win64-portable.zip"
if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
Compress-Archive -Path (Join-Path $distDir "*") -DestinationPath $zipPath
Write-Host "Portable archive: $zipPath"

$isccCandidates = @(
    "C:\Program Files (x86)\Inno Setup 6\ISCC.exe",
    "C:\Program Files\Inno Setup 6\ISCC.exe"
)
$iscc = $isccCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) {
    $cmd = Get-Command iscc -ErrorAction SilentlyContinue
    if ($cmd) { $iscc = $cmd.Source }
}
if (-not $iscc) {
    throw "ISCC.exe (Inno Setup 6) not found. Install Inno Setup 6 or push a v* tag to build via GitHub Actions."
}

$issPath = Join-Path $PSScriptRoot "DataFlowFactory.iss"
& $iscc "/DMyAppVersion=$Version" "/DMySourceDir=$distDir" "/DMyOutputDir=$releaseDir" $issPath
if ($LASTEXITCODE -ne 0) { throw "Inno Setup compilation failed." }

Write-Host "Installer built: $(Join-Path $releaseDir "DataFlowFactory-Setup-v$Version.exe")"
