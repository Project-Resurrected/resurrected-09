# Builds 09-rules (Visual Studio generator, x64, Release) into plugin\build\Release\.
#   powershell -ExecutionPolicy Bypass -File plugin\build.ps1
# The toolkit comes from the toolkit finder (D2R_TOOLKIT, else the d2rAI-toolkit beside the project or a parent folder, worktrees included); toolkit.version
# names the commit to check out, and the configure step warns when it is another one.
$ErrorActionPreference = 'Stop'
$build = Join-Path $PSScriptRoot "build"
cmake -S $PSScriptRoot -B $build -A x64
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed ($LASTEXITCODE)" }
cmake --build $build --config Release
if ($LASTEXITCODE -ne 0) { throw "cmake build failed ($LASTEXITCODE)" }
Write-Output "built: $(Join-Path $build 'Release\09-rules.dll')"
