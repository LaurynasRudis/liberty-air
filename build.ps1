param([string]$Zig='zig',[switch]$TestsOnly)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
& "$PSScriptRoot/clockbuild.ps1"
./LibertyAirClock.exe --test
if($LASTEXITCODE){throw 'Clock tests failed'}
& "$env:windir/Microsoft.NET/Framework64/v4.0.30319/csc.exe" /nologo /target:exe /r:System.Drawing.dll /out:LibertyAirScreen.exe ReleaseInfo.cs Stereo.cs Factory.cs Screen.cs
if($LASTEXITCODE){throw 'Screen build failed'}
./LibertyAirScreen.exe --test
if($LASTEXITCODE){throw 'Factory screen tests failed'}
Copy-Item clockseed.bin LibertyAirSeed.bin -Force
$mh='minhook-1.3.4/src'
$flags=@('cc','-target','x86-windows-gnu','-Os','-s','-Wall',"$mh/hook.c","$mh/trampoline.c","$mh/buffer.c","$mh/hde/hde32.c",'-lole32','-lmmdevapi','-luuid','-ladvapi32','-lshell32','-luser32','-lcrypt32')
& $Zig cc -target x86_64-windows-gnu -Os -s route.c route.rc -o LibertyAirRoute.exe -luser32 -lcrypt32 -lole32 -luuid -lmmdevapi
if($LASTEXITCODE){throw 'Router build failed'}
& $Zig @flags -shared native.c native.rc -o LibertyAir2.dll
if($LASTEXITCODE){throw 'ASI build failed'}
Copy-Item LibertyAir2.dll LibertyAir2.asi -Force
& $Zig @flags test.c -o airtest.exe -lwinmm
if($LASTEXITCODE){throw 'Test build failed'}
./airtest.exe
if($LASTEXITCODE){throw 'Synthetic decoder test failed'}

./airtest.exe --menus
if($LASTEXITCODE){throw 'Menu checks failed'}

./airtest.exe --stock-menus
if($LASTEXITCODE){throw "Original page layout test failed"}
if((Test-Path layout7.bin) -and (Test-Path layout60.bin)){
    ./airtest.exe --local-menus
    if($LASTEXITCODE){throw "Local menu test failed"}
}
& "$PSScriptRoot/installer-build.ps1" -TestsOnly:$TestsOnly
