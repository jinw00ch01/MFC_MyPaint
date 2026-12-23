# core 단위 테스트를 빌드하고 실행한다.
# 사용법: powershell -ExecutionPolicy Bypass -File tests\run_tests.ps1 [-Configuration Release]
param([ValidateSet('Debug', 'Release')][string]$Configuration = 'Release')

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = & $vswhere -products * -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' |
    Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild was not found. Install Visual Studio 2022 with C++.' }

& $msbuild (Join-Path $PSScriptRoot 'CoreTests.vcxproj') /p:Configuration=$Configuration /p:Platform=x64 /v:minimal /nologo
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& (Join-Path $PSScriptRoot "x64\$Configuration\CoreTests.exe")
exit $LASTEXITCODE
