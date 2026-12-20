param([switch]$CoreOnly)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
Set-Location -LiteralPath $PSScriptRoot
New-Item -ItemType Directory -Force build | Out-Null
if ((Get-FileHash eff_large_wordlist.txt).Hash -ne 'ADDD35536511597A02FA0A9FF1E5284677B8883B83E986E43F15A3DB996B903E') {
    throw 'Unexpected EFF wordlist'
}
$words = Get-Content eff_large_wordlist.txt | ForEach-Object {
    if ($_ -cnotmatch '^[1-6]{5}\t([a-z][a-z-]{2,8})$') { throw 'Invalid word' }
    '"' + $Matches[1] + '",'
}
if (($words | Sort-Object -Unique).Count -ne 7776) { throw 'Word count mismatch' }
$words | Set-Content -Encoding ascii build/words.inc
$flags = @('-std=c++17','-Os','-static','-s','-fno-exceptions','-fno-rtti','-Wall','-Wextra','-Werror',
           '-DUNICODE','-D_UNICODE','-D_WIN32_WINNT=0x0A00','-Ibuild','-finput-charset=UTF-8','-Wl,--no-insert-timestamp')
g++ @flags -c generator.cpp -o build/generator.o
g++ @flags test.cpp build/generator.o -lbcrypt -o build/test.exe
& ./build/test.exe
if ($CoreOnly) { return }
windres --codepage=65001 app.rc -O coff -o build/app.o
g++ @flags -mwindows -municode app.cpp build/generator.o build/app.o -lbcrypt -lcomctl32 -lgdiplus -lgdi32 -lshell32 -o build/LightKey.exe
if ((Get-Item build/LightKey.exe).Length -ge 1MB) { throw 'Size budget exceeded' }
Get-FileHash build/LightKey.exe
g++ @flags smoke.cpp build/generator.o build/app.o -lbcrypt -lcomctl32 -lgdiplus -lgdi32 -lshell32 -lpsapi -o build/smoke.exe
