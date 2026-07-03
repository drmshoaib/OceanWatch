param(
    [string]$BuildDir = "out/build/vs2026-debug",
    [string]$BuildConfig = "Debug",
    [string]$Python = ".venv/Scripts/python.exe",
    [string]$CTestRegex = "cli_config_loading|phase3_end_to_end",
    [switch]$AllCppTests,
    [switch]$SkipCpp,
    [switch]$SkipBackend
)

$ErrorActionPreference = "Stop"

function Resolve-RepoPath([string]$PathValue) {
    if ([System.IO.Path]::IsPathRooted($PathValue)) {
        return $PathValue
    }

    return Join-Path (Get-Location) $PathValue
}

Write-Host "OceanWatchAI offline test runner"
Write-Host "Repository: $(Get-Location)"
Write-Host ""

if (-not $SkipBackend) {
    $pythonPath = Resolve-RepoPath $Python
    if (-not (Test-Path $pythonPath)) {
        throw "Python virtual environment was not found at '$pythonPath'. Create it online first with: python -m venv .venv; .\.venv\Scripts\python.exe -m pip install -r backend\requirements.txt"
    }

    Write-Host "Running backend tests with $pythonPath"
    & $pythonPath -m pytest backend/tests -q
    if ($LASTEXITCODE -ne 0) {
        throw "Backend tests failed with exit code $LASTEXITCODE"
    }
    Write-Host ""
}

if (-not $SkipCpp) {
    $buildPath = Resolve-RepoPath $BuildDir
    if (-not (Test-Path $buildPath)) {
        throw "CMake test directory was not found at '$buildPath'. Build the C++ project once before using offline tests."
    }

    $ctestArgs = @(
        "--test-dir", $buildPath,
        "--build-config", $BuildConfig,
        "--output-on-failure"
    )

    if (-not $AllCppTests) {
        $ctestArgs += @("-R", $CTestRegex)
        Write-Host "Running targeted CTest subset: $CTestRegex"
    }
    else {
        Write-Host "Running full CTest suite"
    }

    ctest @ctestArgs
    if ($LASTEXITCODE -ne 0) {
        throw "CTest failed with exit code $LASTEXITCODE"
    }
}

Write-Host ""
Write-Host "Offline tests completed successfully."
