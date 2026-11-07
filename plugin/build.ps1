# Builds 09-rules (Visual Studio generator, x64, Release) into plugin\build\Release\.
#   powershell -ExecutionPolicy Bypass -File plugin\build.ps1 [-Toolkit <d2rAI-toolkit checkout>]
# The toolkit defaults to the sibling ..\d2rAI-toolkit; check out the commit README.md names first.
param([string]$Toolkit = "")
$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot "build"
$configure = @("-S", $PSScriptRoot, "-B", $build, "-A", "x64")
if ($Toolkit) { $configure += "-DR09_TOOLKIT_DIR=$((Resolve-Path $Toolkit).Path)" }
cmake @configure
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed ($LASTEXITCODE)" }
cmake --build $build --config Release
if ($LASTEXITCODE -ne 0) { throw "cmake build failed ($LASTEXITCODE)" }
Write-Output "built: $(Join-Path $build 'Release\09-rules.dll')"
