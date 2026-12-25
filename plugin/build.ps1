# Builds 09-rules (Visual Studio generator, x64, Release) into plugin\build\Release\. -Tests also runs its C++ tests.
#   powershell -ExecutionPolicy Bypass -File plugin\build.ps1 [-Tests]
# The toolkit comes from the toolkit finder (D2R_TOOLKIT, else the d2rAI-toolkit beside the project or a parent folder, worktrees included); toolkit.version
# names the commit to check out, and the configure step warns when it is another one.
param([switch]$Tests)
# Not 'Stop': Windows PowerShell turns a cmake warning on stderr into an error record. The exit codes decide.
$ErrorActionPreference = 'Continue'
$build = Join-Path $PSScriptRoot "build"
cmake -S $PSScriptRoot -B $build -A x64
if ($LASTEXITCODE -ne 0) { throw "cmake configure failed ($LASTEXITCODE)" }
cmake --build $build --config Release --parallel 4
if ($LASTEXITCODE -ne 0) { throw "cmake build failed ($LASTEXITCODE)" }
if ($Tests) {
	ctest --test-dir $build -C Release --output-on-failure --no-tests=error --parallel 4
	if ($LASTEXITCODE -ne 0) { throw "ctest failed ($LASTEXITCODE)" }
}
Write-Output "built: $(Join-Path $build 'Release\09-rules.dll')"
