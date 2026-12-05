$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$sdk = Join-Path $root 'tools/ps5-sdk/ps5-payload-sdk'
$helpers = Join-Path $root 'upstream/ps5-gyroaim/payload'
$env:PATH = 'C:\PROGRA~1\LLVM\bin;' + (Join-Path $sdk 'win') + ';' + $env:PATH
& 'C:\PROGRA~1\LLVM\bin\clang.exe' -no-canonical-prefixes -target x86_64-sie-ps5 -D__PROSPERO__ --sysroot=$sdk -isystem "$sdk/target/include" -I $helpers -L "$sdk/target/lib" -fno-stack-protector -fno-plt -femulated-tls -nostartfiles -O2 (Join-Path $root 'host/control-probe/bridge.c') "$helpers/kstuff.c" "$helpers/proc.c" "$sdk/target/lib/crt1.o" -lc -lkernel_web -lSceLibcInternal -o (Join-Path $root 'dist/QuestDirectBridgeProbe-0.3.1-ps5.elf')
if ($LASTEXITCODE -ne 0) { throw 'Bridge probe build failed' }
& python (Join-Path $root 'upstream/PBS-Payload/tools/verify_ps5_elf.py') (Join-Path $root 'dist/QuestDirectBridgeProbe-0.3.1-ps5.elf')
if ($LASTEXITCODE -ne 0) { throw 'Bridge probe verification failed' }

