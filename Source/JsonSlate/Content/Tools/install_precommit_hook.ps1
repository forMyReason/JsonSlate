param(
    [switch]$Force
)

$ErrorActionPreference = "Stop"

$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$repoRoot = (Resolve-Path (Join-Path $toolsDir "..\..\..\..\..")).Path
$gitHooksDir = Join-Path $repoRoot ".git\hooks"
$hookFile = Join-Path $gitHooksDir "pre-commit"

if (-not (Test-Path -LiteralPath $gitHooksDir)) {
    throw "Git hooks directory not found: $gitHooksDir"
}

if ((Test-Path -LiteralPath $hookFile) -and (-not $Force)) {
    throw "Hook already exists: $hookFile. Use -Force to overwrite."
}

$hookContent = @'
#!/bin/sh
set -e

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "JsonSlate/Source/JsonSlate/Content/Tools/update_jsonslate_schema.ps1"
git add "JsonSlate/Source/JsonSlate/Content/JsonSlate.schema.json"
'@

Set-Content -LiteralPath $hookFile -Value $hookContent -Encoding Ascii -NoNewline
Write-Host "[JsonSlate] Installed pre-commit hook: $hookFile" -ForegroundColor Green
