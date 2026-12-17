param(
    [switch]$Force
)

$ErrorActionPreference = "Stop"

$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = (Resolve-Path -LiteralPath $toolsDir).Path
while (-not (Test-Path -LiteralPath (Join-Path $repoRoot ".git"))) {
    $parentDir = Split-Path -Parent $repoRoot
    if ([string]::IsNullOrEmpty($parentDir) -or $parentDir -eq $repoRoot) {
        throw "Git repository root not found from: $toolsDir"
    }
    $repoRoot = $parentDir
}

$updateSchemaScript = Join-Path $toolsDir "update_jsonslate_schema.ps1"
$schemaFile = (Resolve-Path -LiteralPath (Join-Path $toolsDir "..\JsonSlate.schema.json")).Path
$relativeScript = $updateSchemaScript.Substring($repoRoot.Length).TrimStart("\", "/").Replace("\", "/")
$relativeSchema = $schemaFile.Substring($repoRoot.Length).TrimStart("\", "/").Replace("\", "/")
$gitHooksDir = Join-Path $repoRoot ".git\hooks"
$hookFile = Join-Path $gitHooksDir "pre-commit"

if (-not (Test-Path -LiteralPath $gitHooksDir)) {
    throw "Git hooks directory not found: $gitHooksDir"
}

if ((Test-Path -LiteralPath $hookFile) -and (-not $Force)) {
    throw "Hook already exists: $hookFile. Use -Force to overwrite."
}

$hookContent = @"
#!/bin/sh
set -e

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$relativeScript"
git add "$relativeSchema"
"@

Set-Content -LiteralPath $hookFile -Value $hookContent -Encoding Ascii -NoNewline
Write-Host "[JsonSlate] Installed pre-commit hook: $hookFile" -ForegroundColor Green
