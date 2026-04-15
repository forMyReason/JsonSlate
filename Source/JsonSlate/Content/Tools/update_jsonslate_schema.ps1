param(
    [switch]$Check,
    [string]$PythonExe = "python"
)

$ErrorActionPreference = "Stop"

$toolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$generator = Join-Path $toolsDir "generate_jsonslate_schema.py"
$schema = Join-Path (Split-Path -Parent $toolsDir) "JsonSlate.schema.json"

if (-not (Test-Path -LiteralPath $generator)) {
    throw "Generator not found: $generator"
}

$args = @($generator)
if ($Check) {
    $args += "--check"
}

Write-Host "[JsonSlate] Running schema generator..." -ForegroundColor Cyan
& $PythonExe @args
if ($LASTEXITCODE -ne 0) {
    throw "Schema generator failed with exit code $LASTEXITCODE"
}

if (-not $Check) {
    if (-not (Test-Path -LiteralPath $schema)) {
        throw "Schema output not found: $schema"
    }

    # Validate generated JSON syntax
    & $PythonExe -m json.tool $schema *> $null
    if ($LASTEXITCODE -ne 0) {
        throw "Generated schema JSON is invalid: $schema"
    }
    Write-Host "[JsonSlate] Schema updated and validated: $schema" -ForegroundColor Green
}
else {
    Write-Host "[JsonSlate] Schema check passed." -ForegroundColor Green
}
