param([string]$Device='1WMHH833061076')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
Set-Location $root
$clang='C:/Users/aviera/AppData/Local/Android/Sdk/ndk/27.2.12479018/toolchains/llvm/prebuilt/windows-x86_64/bin/aarch64-linux-android29-clang.cmd'
$adb=Join-Path $root 'tools/android/platform-tools/adb.exe'
$src='upstream/PBS-Payload/payload/src'
$flags=@('-std=gnu11','-O2','-Wall','-Wextra','-Werror','-pthread',"-I$src",'-Iupstream/PBS-Payload/payload/build/generated','-Iupstream/PBS-Payload/tests/stubs')
function Run-Test([string]$Name,[string[]]$Sources){
    & $clang @flags @Sources -o "dist/$Name"
    if($LASTEXITCODE -ne 0){throw "Compile failed: $Name"}
    & $adb -s $Device push "dist/$Name" "/data/local/tmp/$Name"
    if($LASTEXITCODE -ne 0){throw "Push failed: $Name"}
    & $adb -s $Device shell chmod 755 "/data/local/tmp/$Name"
    & $adb -s $Device shell "/data/local/tmp/$Name"
    if($LASTEXITCODE -ne 0){throw "Test failed: $Name"}
}
Run-Test 'rest-policy-test' @('tests/rest_test.c')
Run-Test 'worker-rest-test' @('tests/worker_rest_test.c',"$src/platform/ps4/worker/client.c")
Run-Test 'http-rest-test' @('upstream/PBS-Payload/tests/http/shutdown.c',"$src/common/http/server.c","$src/common/input/controller.c")
Run-Test 'capture-cleanup-test' @('upstream/PBS-Payload/tests/ps5/capture_cleanup.c')
