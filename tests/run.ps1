$ErrorActionPreference='Stop'
$root = Split-Path $PSScriptRoot -Parent
Push-Location $root
try {
    New-Item -ItemType Directory -Force build | Out-Null
    foreach ($name in 'fields','audio') {
        $files = @("tests/${name}_test.cpp")
        if ($name -eq 'fields') { $files += 'src/gravity.cpp' }
        $program = "$root/build/${name}_test.exe"
        & g++.exe -std=c++17 -O2 -Wall -Wextra -Isrc @files -o $program
        if ($LASTEXITCODE) {throw "Build failed for $name"}
        & $program
        if ($LASTEXITCODE) {throw "Test failed for $name"}
    }
} finally {Pop-Location}
