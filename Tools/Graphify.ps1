$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$tool = Join-Path $project 'Saved/GraphifyTool'
$previousPythonPath = $env:PYTHONPATH
$previousEncoding = $env:PYTHONUTF8

Push-Location -LiteralPath $project
try {
    if (-not (Test-Path -LiteralPath (Join-Path $tool 'graphify/__main__.py'))) {
        & python -m pip install --disable-pip-version-check --target $tool graphifyy==0.9.119
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    $env:PYTHONPATH = $tool
    $env:PYTHONUTF8 = '1'
    if ($args.Count -eq 0) {
        & python -m graphify extract . --code-only --max-workers 2
    } else {
        & python -m graphify @args
    }
    exit $LASTEXITCODE
} finally {
    $env:PYTHONPATH = $previousPythonPath
    $env:PYTHONUTF8 = $previousEncoding
    Pop-Location
}
