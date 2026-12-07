$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$env:PATH = 'C:\PROGRA~1\LLVM\bin;' + $env:PATH
& (Join-Path $root 'upstream/PBS-Payload/payload/build.ps1') -SdkPath (Join-Path $root 'tools/ps5-sdk/ps5-payload-sdk') -Ps5DefaultResolution 1080p -Ps5Controller 0 -QuestDirectControl -Output (Join-Path $root 'dist/QuestDirect-0.3.2-ps5.elf')
if ($LASTEXITCODE -ne 0) { throw 'Payload build failed' }
Get-FileHash (Join-Path $root 'dist/QuestDirect-0.3.2-ps5.elf') -Algorithm SHA256
