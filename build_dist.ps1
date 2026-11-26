<#
.SYNOPSIS
    Builds an optimized release distribution of HistorySearch.

.DESCRIPTION
    Configures and compiles HistorySearch in release mode using xmake, then packages
    the resulting binary and patterns.txt into a distribution directory.
    Supports running natively on Windows (PowerShell 5.1/7+) and Linux (PowerShell Core).

.PARAMETER OutputDir
    Target directory for the distribution package. Defaults to ./dist inside the project directory.

.PARAMETER Clean
    If specified, performs a clean rebuild before packaging.

.PARAMETER RunTests
    If specified, runs the test suite before building the release package.

.PARAMETER Upx
    If specified, compresses the resulting executable using UPX (upx --best --lzma).

.EXAMPLE
    .\build_dist.ps1

.EXAMPLE
    .\build_dist.ps1 -Clean -RunTests -Upx

.EXAMPLE
    pwsh ./build_dist.ps1 -Clean -RunTests
#>

[CmdletBinding()]
param(
    [string]$OutputDir,
    [switch]$Clean,
    [switch]$RunTests,
    [switch]$Upx
)

$ErrorActionPreference = "Stop"

# Detect operating system
$IsWin = $true
if ($PSVersionTable.PSEdition -eq "Core") {
    $IsWin = [bool]$IsWindows
} elseif ($env:OS -notlike "*Windows*") {
    $IsWin = $false
}

$PlatformName = if ($IsWin) { "Windows (x64)" } else { "Linux (x64)" }
$BinFileName  = if ($IsWin) { "HistorySearch.exe" } else { "HistorySearch" }

$ScriptDir = $PSScriptRoot
if (-not (Test-Path (Join-Path $ScriptDir "xmake.lua"))) {
    Write-Error "Could not find xmake.lua in $ScriptDir."
    exit 1
}

Push-Location $ScriptDir
try {
    if (-not (Get-Command xmake -ErrorAction SilentlyContinue)) {
        Write-Error "xmake was not found in PATH. Please install xmake (https://xmake.io) and try again."
        exit 1
    }

    if ([string]::IsNullOrWhiteSpace($OutputDir)) {
        $OutputDir = Join-Path $ScriptDir "dist"
    } elseif (-not [System.IO.Path]::IsPathRooted($OutputDir)) {
        $OutputDir = Join-Path (Get-Location) $OutputDir
    }

    if ($Clean -and (Test-Path $OutputDir)) {
        Remove-Item -Path $OutputDir -Recurse -Force
    }

    Write-Host "==========================================" -ForegroundColor Cyan
    Write-Host " Building HistorySearch Distribution" -ForegroundColor Cyan
    Write-Host "==========================================" -ForegroundColor Cyan
    Write-Host "Platform          : $PlatformName"
    Write-Host "Project directory : $ScriptDir"
    Write-Host "Target output dir : $OutputDir"

    # Optional: Run test suite
    if ($RunTests) {
        Write-Host "`n>>> Running unit tests..." -ForegroundColor Yellow
        & xmake -y test_history_search
        if ($LASTEXITCODE -ne 0) {
            Write-Error "Failed to build test suite. Exit code: $LASTEXITCODE"
            exit $LASTEXITCODE
        }
        & xmake run test_history_search
        if ($LASTEXITCODE -ne 0) {
            Write-Error "Unit tests failed. Aborting dist build."
            exit $LASTEXITCODE
        }
        Write-Host "Unit tests passed successfully!" -ForegroundColor Green
    }

    # Optional: Clean
    if ($Clean) {
        Write-Host "`n>>> Cleaning previous build artifacts..." -ForegroundColor Yellow
        & xmake clean -a -y
    }

    # Configure release mode with optimizations
    Write-Host "`n>>> Configuring xmake in release mode..." -ForegroundColor Yellow
    & xmake f -m release -y
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Failed to configure xmake in release mode. Exit code: $LASTEXITCODE"
        exit $LASTEXITCODE
    }

    # Build optimized release binary
    Write-Host "`n>>> Compiling HistorySearch (optimized release)..." -ForegroundColor Yellow
    & xmake build -y HistorySearch
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Failed to build HistorySearch. Exit code: $LASTEXITCODE"
        exit $LASTEXITCODE
    }

    # Locate output binary
    $binaryPath = $null
    $showOutput = & xmake show -t HistorySearch
    $targetFileMatch = $showOutput | Select-String "targetfile:\s*(.*)"
    if ($targetFileMatch) {
        $relPath = $targetFileMatch.Matches[0].Groups[1].Value.Trim()
        $candidate = Join-Path $ScriptDir $relPath
        if (Test-Path $candidate) {
            $binaryPath = $candidate
        }
    }

    if (-not $binaryPath) {
        $candidates = Get-ChildItem -Path (Join-Path $ScriptDir "build") -Recurse -Filter $BinFileName -File -ErrorAction SilentlyContinue
        if ($candidates.Count -gt 0) {
            $binaryPath = $candidates[0].FullName
        }
    }

    if (-not $binaryPath -or -not (Test-Path $binaryPath)) {
        Write-Error "Could not locate compiled binary: $BinFileName"
        exit 1
    }

    Write-Host "`n>>> Packaging distribution..." -ForegroundColor Yellow
    if (-not (Test-Path $OutputDir)) {
        New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
    }

    # Copy binary
    $destBinary = Join-Path $OutputDir $BinFileName
    Copy-Item -Path $binaryPath -Destination $destBinary -Force
    if (-not $IsWin -and (Get-Command chmod -ErrorAction SilentlyContinue)) {
        & chmod +x $destBinary
    }
    Write-Host "  [+] Copied binary: $destBinary" -ForegroundColor Green

    # Optional UPX compression
    if ($Upx) {
        $upxCmd = Get-Command upx -ErrorAction SilentlyContinue
        if ($upxCmd) {
            Write-Host "`n>>> Compressing binary with UPX..." -ForegroundColor Yellow
            & upx --best --lzma $destBinary
            if ($LASTEXITCODE -ne 0) {
                Write-Warning "UPX compression returned exit code $LASTEXITCODE"
            }
        } else {
            Write-Warning "UPX compression was requested (-Upx), but 'upx' was not found in PATH."
        }
    }

    # Copy patterns.txt
    $patternsSource = Join-Path $ScriptDir "patterns.txt"
    if (Test-Path $patternsSource) {
        $destPatterns = Join-Path $OutputDir "patterns.txt"
        Copy-Item -Path $patternsSource -Destination $destPatterns -Force
        Write-Host "  [+] Copied config: $destPatterns" -ForegroundColor Green
    } else {
        Write-Warning "patterns.txt was not found at $patternsSource!"
    }

    # Copy README.md if present
    $readmeSource = Join-Path $ScriptDir "README.md"
    if (Test-Path $readmeSource) {
        $destReadme = Join-Path $OutputDir "README.md"
        Copy-Item -Path $readmeSource -Destination $destReadme -Force
        Write-Host "  [+] Copied docs  : $destReadme" -ForegroundColor Green
    }

    $binItem = Get-Item $destBinary
    $sizeKb = [Math]::Round($binItem.Length / 1KB, 2)
    Write-Host "`n==========================================" -ForegroundColor Green
    Write-Host " Distribution Build Complete!" -ForegroundColor Green
    Write-Host "==========================================" -ForegroundColor Green
    Write-Host "Platform : $PlatformName"
    Write-Host "Location : $OutputDir"
    Write-Host "Binary   : $BinFileName ($sizeKb KB)"
    Write-Host "Patterns : patterns.txt"
    Write-Host ""
}
finally {
    Pop-Location
}
