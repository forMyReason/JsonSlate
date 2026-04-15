param(
    [string]$RiderConfigDir = "",
    [switch]$AllVersions,
    [switch]$Force
)

$ErrorActionPreference = "Stop"

$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$sourceXml = Join-Path $toolsDir "JsonSlate.LiveTemplates.xml"

if (-not (Test-Path -LiteralPath $sourceXml)) {
    throw "Template source file not found: $sourceXml"
}

function Get-RiderConfigDirs {
    param([string]$ManualDir, [switch]$InstallAll)

    if ($ManualDir -ne "") {
        $resolved = (Resolve-Path -LiteralPath $ManualDir).Path
        return @($resolved)
    }

    $jetbrainsRoot = Join-Path $env:APPDATA "JetBrains"
    if (-not (Test-Path -LiteralPath $jetbrainsRoot)) {
        throw "JetBrains config root not found: $jetbrainsRoot"
    }

    $dirs = Get-ChildItem -LiteralPath $jetbrainsRoot -Directory | Where-Object { $_.Name -like "Rider*" }
    if (-not $dirs -or $dirs.Count -eq 0) {
        throw "No Rider config directories found under: $jetbrainsRoot"
    }

    if ($InstallAll) {
        return $dirs.FullName
    }

    return @(($dirs | Sort-Object LastWriteTime -Descending | Select-Object -First 1).FullName)
}

$targetConfigDirs = Get-RiderConfigDirs -ManualDir $RiderConfigDir -InstallAll:$AllVersions
$installed = @()

foreach ($configDir in $targetConfigDirs) {
    $templatesDir = Join-Path $configDir "templates"
    if (-not (Test-Path -LiteralPath $templatesDir)) {
        New-Item -ItemType Directory -Path $templatesDir | Out-Null
    }

    $targetFile = Join-Path $templatesDir "JsonSlate.xml"
    if ((Test-Path -LiteralPath $targetFile) -and (-not $Force)) {
        throw "Target already exists: $targetFile`nUse -Force to overwrite."
    }

    Copy-Item -LiteralPath $sourceXml -Destination $targetFile -Force
    $installed += $targetFile
}

Write-Host "[JsonSlate] Installed Rider Live Templates:" -ForegroundColor Green
$installed | ForEach-Object { Write-Host ("  - " + $_) }
Write-Host "[JsonSlate] Restart Rider (or File -> Invalidate Caches / Restart) to ensure templates appear." -ForegroundColor Yellow
