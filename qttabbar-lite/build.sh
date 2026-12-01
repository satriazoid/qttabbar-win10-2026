# Build QTTabBarLite.dll (x64).
# Uses MSVC if cl is on PATH, otherwise MinGW Makefiles.
$buildDir = "build"
if (-not (Test-Path $buildDir)) { New-Item -ItemType Directory -Path $buildDir | Out-Null }
$hasCl = $null -ne (Get-Command cl -ErrorAction SilentlyContinue)
if ($hasCl) {
    cmake -B $buildDir -A x64 -DCMAKE_BUILD_TYPE=Release
} else {
    cmake -G "MinGW Makefiles" -B $buildDir -DCMAKE_BUILD_TYPE=Release
}
if ($LASTEXITCODE -ne 0) { Write-Host "CONFIGURE FAILED"; exit 1 }
cmake --build $buildDir
if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED"; exit 1 }
Write-Host "DLL built: $buildDir\QTTabBarLite.dll"