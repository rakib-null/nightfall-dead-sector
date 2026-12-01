$ErrorActionPreference = "Stop"

$mingw64Bin = "C:\Program Files\CodeBlocks\MinGW\bin"
if (Test-Path $mingw64Bin) {
    $env:PATH = "$mingw64Bin;$env:PATH"
}

Push-Location $PSScriptRoot
try {
    & g++ -std=c++11 -O2 -Wall -Wextra -DFREEGLUT_STATIC main.cpp -o horror_fps.exe `
        -lfreeglut_static -lopengl32 -lglu32 -lwinmm -lgdi32 -static-libgcc -static-libstdc++
    if ($LASTEXITCODE -ne 0) {
        throw "Compilation failed with exit code $LASTEXITCODE"
    }
    Write-Host "Build succeeded: $(Join-Path $PSScriptRoot 'horror_fps.exe')" -ForegroundColor Green
} finally {
    Pop-Location
}
