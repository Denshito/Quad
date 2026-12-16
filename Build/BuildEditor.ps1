param(
    [string]$EngineRoot = 'D:\UE\UE_5.4'
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$projectFile = Join-Path $projectRoot 'Quad.uproject'
$buildScript = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
if (-not (Test-Path -LiteralPath $buildScript)) {
    throw "Unreal Engine build script not found: $buildScript"
}

# UBT caches child-process environment variables. Regenerate the action graph so
# a deleted temporary directory from an earlier build cannot reach MSVC.
$buildTemp = Join-Path $projectRoot 'Saved\BuildTemp'
New-Item -ItemType Directory -Path $buildTemp -Force | Out-Null
$oldTmp = $env:TMP
$oldTemp = $env:TEMP
$oldUbtTmp = $env:UnrealBuildTool_TMP
$buildResult = 1
try {
    $env:TMP = $buildTemp
    $env:TEMP = $buildTemp
    $env:UnrealBuildTool_TMP = $buildTemp
    & $buildScript QuadEditor Win64 Development $projectFile -WaitMutex -NoHotReloadFromIDE -NoUBTMakefiles
    $buildResult = $LASTEXITCODE
}
finally {
    $env:TMP = $oldTmp
    $env:TEMP = $oldTemp
    $env:UnrealBuildTool_TMP = $oldUbtTmp
}
exit $buildResult
