param([switch]$CoreOnly)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force build/obj,build/tests,build/previews | Out-Null
if ((Get-FileHash data/eff_large_wordlist.txt).Hash -ne 'ADDD35536511597A02FA0A9FF1E5284677B8883B83E986E43F15A3DB996B903E') {
    throw 'Unexpected EFF wordlist'
}
$words = Get-Content data/eff_large_wordlist.txt | ForEach-Object {
    if ($_ -cnotmatch '^[1-6]{5}\t([a-z][a-z-]{2,8})$') { throw 'Invalid word' }
    '"' + $Matches[1] + '",'
}
if (($words | Sort-Object -Unique).Count -ne 7776) { throw 'Word count mismatch' }
$words | Set-Content -Encoding ascii build/obj/words.inc
$flags = @('-std=c++17','-Os','-static','-s','-fno-exceptions','-fno-rtti','-Wall','-Wextra','-Werror',
           '-DUNICODE','-D_UNICODE','-D_WIN32_WINNT=0x0A00','-Ibuild/obj','-Isrc','-finput-charset=UTF-8','-Wl,--no-insert-timestamp')
g++ @flags -c src/generator.cpp -o build/obj/generator.o
g++ @flags tests/generator_test.cpp build/obj/generator.o -lbcrypt -o build/tests/generator_test.exe
& ./build/tests/generator_test.exe
if ($CoreOnly) { return }
windres --codepage=65001 -I resources -I data resources/app.rc -O coff -o build/obj/app.o
g++ @flags -mwindows -municode src/app.cpp build/obj/generator.o build/obj/app.o -lbcrypt -lcomctl32 -lgdiplus -lgdi32 -lshell32 -o build/LightKey.exe
if ((Get-Item build/LightKey.exe).Length -ge 1MB) { throw 'Size budget exceeded' }
$hash = (Get-FileHash build/LightKey.exe).Hash.ToLowerInvariant()
"$hash  LightKey.exe" | Set-Content -Encoding ascii build/SHA256SUMS.txt
Write-Output "LightKey.exe SHA-256  $hash"
g++ @flags tests/smoke.cpp build/obj/generator.o build/obj/app.o -lbcrypt -lcomctl32 -lgdiplus -lgdi32 -lshell32 -lpsapi -o build/tests/smoke.exe
