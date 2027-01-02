param([string]$Python = 'python')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
if (!(Test-Path define_parameter.h)) { Copy-Item define_parameter.example.h define_parameter.h }
$env:PYTHONUTF8='1'
$env:PIP_CACHE_DIR=Join-Path $PSScriptRoot '.cache/pip'
if (!(Test-Path .venv/Scripts/python.exe)) {
    & $Python -c "import sys; assert sys.version_info[:2] == (3,11), 'Use Python 3.11'"
    if ($LASTEXITCODE) { throw "Python 3.11 required" }
    & $Python -m venv .venv
    if ($LASTEXITCODE) { throw "venv failed" }
}
$py = '.\.venv\Scripts\python.exe'
& $py -m pip install --timeout 180 -r requirements.txt
if ($LASTEXITCODE) { throw "Python dependencies failed" }
# Only the built-in Nano voices are used, without the Gradio UI and cloning features.
& $py -m pip install --timeout 180 --no-deps vieneu==3.9.2
if ($LASTEXITCODE) { throw "VieNeu install failed" }
& $py download_models.py
if ($LASTEXITCODE) { throw "Model verification failed" }
& $py -m pytest -q
if ($LASTEXITCODE) { throw "Tests failed" }
