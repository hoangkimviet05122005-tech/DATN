$ErrorActionPreference = "Stop"
$root = Split-Path $PSScriptRoot
Push-Location $root
try {
    $json = Join-Path $env:IDF_PATH "components/json/cJSON"
    New-Item -ItemType Directory -Force build | Out-Null
    gcc -std=c11 -Itests/mock -Icomponents/define_parameter/include -Icomponents/sensor/include `
        -Icomponents/device_control/include -Icomponents/http_home/include -Icomponents/sensor `
        "-I$json" tests/test_home.c components/http_home/http_home.c components/http_home/command.c `
        components/sensor/sensor_data.c "$json/cJSON.c" -o build/test_home.exe
    if ($LASTEXITCODE) { throw "Test build failed" }
    ./build/test_home.exe
    if ($LASTEXITCODE) { throw "Home tests failed" }
} finally {
    Pop-Location
}
