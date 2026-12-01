# build-build.ps1
$buildDir = "build"
if (-not (Test-Path $buildDir)) { New-Item -ItemType Directory -Path $buildDir }
cmake -B $buildDir -A x64 -DCMAKE_BUILD_TYPE=Release
cmake --build $buildDir --config Release
if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED"; exit 1 }
Write-Host "DLL built: $buildDir\QTTabBarLite.dll"
