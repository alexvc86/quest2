param([string]$Device = '1WMHH833061076')
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$adb = Join-Path $root 'tools/android/platform-tools/adb.exe'
& $adb -s $Device install -r (Join-Path $root 'dist/QuestDirect-0.4.2.apk')
if ($LASTEXITCODE -ne 0) { throw 'APK installation failed' }
& $adb -s $Device shell am start -n com.questdirect.app/.MainActivity
if ($LASTEXITCODE -ne 0) { throw 'APK launch failed' }
