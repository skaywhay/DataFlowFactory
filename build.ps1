param(
    [switch]$Clean,
    [switch]$Run
)

$ErrorActionPreference = "Stop"
$ProjectDir = (Resolve-Path $PSScriptRoot).Path

function Refresh-ToolchainPath {
    $machinePath = [System.Environment]::GetEnvironmentVariable("Path", "Machine")
    $userPath = [System.Environment]::GetEnvironmentVariable("Path", "User")
    $extra = @()

    if (Test-Path "C:\Program Files\CMake\bin") {
        $extra += "C:\Program Files\CMake\bin"
    }

    $wingetPkgs = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
    if (Test-Path $wingetPkgs) {
        $mingwBins = Get-ChildItem -Path $wingetPkgs -Directory -Filter "BrechtSanders.WinLibs*" -ErrorAction SilentlyContinue |
            ForEach-Object { Join-Path $_.FullName "mingw64\bin" } |
            Where-Object { Test-Path $_ }
        $extra += $mingwBins
    }

    if (Test-Path "C:\mingw64\bin") { $extra += "C:\mingw64\bin" }
    if (Test-Path "C:\msys64\ucrt64\bin") { $extra += "C:\msys64\ucrt64\bin" }

    $parts = @($extra) + ($machinePath -split ';') + ($userPath -split ';') + ($env:PATH -split ';')
    $unique = $parts | Where-Object { $_ -and (Test-Path $_) } | Select-Object -Unique
    $env:PATH = ($unique -join ';')
}

Refresh-ToolchainPath

$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
$gppCmd = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $cmakeCmd) {
    throw "cmake not found in PATH. Please install CMake first."
}
if (-not $gppCmd) {
    throw "g++ not found in PATH. Please install WinLibs MinGW-w64 first."
}

$ninjaCmd = Get-Command ninja -ErrorAction SilentlyContinue
$makeCmd = Get-Command mingw32-make -ErrorAction SilentlyContinue

Write-Host "CMake: $($cmakeCmd.Source)"
Write-Host "G++:   $($gppCmd.Source)"

$needsSubst = $ProjectDir -match '[^\x00-\x7F]'
$substDrive = $null
$workRoot = $ProjectDir

try {
    if ($needsSubst) {
        $used = (Get-PSDrive -PSProvider FileSystem).Name
        foreach ($letter in @('Z','Y','X','W','V','U','T','S')) {
            if ($used -notcontains $letter) {
                $substDrive = "${letter}:"
                break
            }
        }
        if (-not $substDrive) {
            throw "No free drive letter available for subst workaround."
        }
        Write-Host "Mapping non-ASCII path '$ProjectDir' -> $substDrive"
        cmd /c "subst $substDrive `"$ProjectDir`"" | Out-Null
        if ($LASTEXITCODE -ne 0) {
            throw "Failed to map $substDrive via subst."
        }
        $workRoot = "$substDrive\"
    }

    $buildDir = Join-Path $workRoot "build"
    if ($Clean -and (Test-Path $buildDir)) {
        Remove-Item -Recurse -Force $buildDir
    }

    $cmakeArgs = @(
        "-S", $workRoot,
        "-B", $buildDir,
        "-DCMAKE_BUILD_TYPE=Release",
        "-DCMAKE_POLICY_VERSION_MINIMUM=3.5",
        "-DCMAKE_C_COMPILER=gcc",
        "-DCMAKE_CXX_COMPILER=g++"
    )

    if ($ninjaCmd) {
        $cmakeArgs += @("-G", "Ninja")
        Write-Host "Generator: Ninja ($($ninjaCmd.Source))"
    } elseif ($makeCmd) {
        $cmakeArgs += @("-G", "MinGW Makefiles")
        Write-Host "Generator: MinGW Makefiles ($($makeCmd.Source))"
    }

    Write-Host "Configuring CMake..."
    & cmake @cmakeArgs
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

    Write-Host "Building DataflowFactory..."
    & cmake --build $buildDir --parallel
    if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }

    $builtExe = Join-Path $buildDir "DataflowFactory.exe"
    if (-not (Test-Path $builtExe)) {
        $builtExe = Join-Path $buildDir "Release\DataflowFactory.exe"
    }
    if (-not (Test-Path $builtExe)) {
        throw "DataflowFactory.exe not found after build."
    }

    $destExe = Join-Path $workRoot "DataflowFactory.exe"
    Copy-Item -Force $builtExe $destExe
    Write-Host "Build succeeded: $(Join-Path $ProjectDir 'DataflowFactory.exe')"
}
finally {
    if ($substDrive) {
        cmd /c "subst $substDrive /D" | Out-Null
    }
}

if ($Run) {
    & (Join-Path $ProjectDir "DataflowFactory.exe")
}
