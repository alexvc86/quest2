$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$env:JAVA_HOME = 'C:\Program Files\Java\jdk-17'
$gradle = Get-ChildItem (Join-Path $env:USERPROFILE '.gradle/wrapper/dists/gradle-8.9-bin') -Recurse -Filter gradle.bat | Select-Object -First 1 -ExpandProperty FullName
if (-not $gradle) { throw 'Gradle 8.9 not found' }
& $gradle -p (Join-Path $root 'android') --console=plain assembleDebug
if ($LASTEXITCODE -ne 0) { throw 'Android build failed' }
Copy-Item (Join-Path $root 'android/app/build/outputs/apk/debug/app-debug.apk') (Join-Path $root 'dist/QuestDirect-0.4.2.apk')
Get-FileHash (Join-Path $root 'dist/QuestDirect-0.4.2.apk')
