$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$sdk = Join-Path $root 'tools/ps5-sdk/ps5-payload-sdk'
$env:PATH = 'C:\PROGRA~1\LLVM\bin;' + (Join-Path $sdk 'win') + ';' + $env:PATH
& 'C:\PROGRA~1\LLVM\bin\clang.exe' -no-canonical-prefixes -target x86_64-sie-ps5 --sysroot=$sdk -isystem "$sdk/target/include" -L "$sdk/target/lib" -fno-stack-protector -fno-plt -femulated-tls -nostartfiles -O2 (Join-Path $root 'host/control-probe/main.c') "$sdk/target/lib/crt1.o" -lc -lkernel_web -lSceLibcInternal -o (Join-Path $root 'dist/QuestDirectProbe-0.1-ps5.elf')
if ($LASTEXITCODE -ne 0) { throw 'Probe build failed' }
& python (Join-Path $root 'upstream/PBS-Payload/tools/verify_ps5_elf.py') (Join-Path $root 'dist/QuestDirectProbe-0.1-ps5.elf')
if ($LASTEXITCODE -ne 0) { throw 'Probe verification failed' }
