$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
$compiler = '.build\llvm-mingw-20261202-ucrt-x86_64\bin\clang++.exe'
if (!(Test-Path $compiler)) { $compiler = 'clang++.exe' }
New-Item -ItemType Directory -Force .build\Talktle | Out-Null
$flags = @('-std=c++17','-O2','-static','-Wall','-Wextra','-Werror')
& $compiler @flags native/test.cpp -o .build/test.exe
if ($LASTEXITCODE) { throw 'Test build failed' }
& .\.build\test.exe
if ($LASTEXITCODE) { throw 'Tests failed' }
& $compiler @flags -municode -mwindows -s native/windows.cpp -o .build/Talktle/Talktle.exe -lgdiplus -lgdi32 -lshell32 -luser32
if ($LASTEXITCODE) { throw 'App build failed' }
Copy-Item assets/talktle.png .build/Talktle/
Get-ChildItem .build/Talktle
