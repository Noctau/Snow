# Run from Developer PowerShell for VS 2022 (x64) with NSIS 3 installed.
$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    New-Item -Force -ItemType Directory build, dist | Out-Null
    function Check([string]$action) {
        if ($LASTEXITCODE -ne 0) { throw "$action failed ($LASTEXITCODE)" }
    }
    & rc.exe /nologo /fo build/Snow.res src/windows/Snow.rc
    Check 'Resource compilation'
    & cl.exe /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /guard:cf /D_WIN32_WINNT=0x0A00 /Fobuild\ src/world.cpp src/snowballs.cpp src/paint.cpp src/windows/main.cpp build/Snow.res /link /OUT:build\Snow.exe /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT gdiplus.lib dwmapi.lib shcore.lib wtsapi32.lib comdlg32.lib gdi32.lib shlwapi.lib shell32.lib advapi32.lib user32.lib ole32.lib uuid.lib
    Check 'Application compilation'
    function Sign([string]$file) {
        if ($env:SNOW_WINDOWS_CERT_SHA1) {
            if (!$env:SNOW_TIMESTAMP_URL) { throw 'Set SNOW_TIMESTAMP_URL for timestamped signing' }
            & signtool.exe sign /sha1 $env:SNOW_WINDOWS_CERT_SHA1 /fd SHA256 /tr $env:SNOW_TIMESTAMP_URL /td SHA256 $file
            Check 'Authenticode signature'
            & signtool.exe verify /pa $file
            Check 'Signature verification'
        }
    }
    if (!(Test-Path -LiteralPath 'build/Snow.exe')) { throw 'Linker did not produce build/Snow.exe' }
    Sign 'build/Snow.exe'
    $nsis = Get-Command makensis.exe -ErrorAction SilentlyContinue
    $compiler = if ($nsis) { $nsis.Source } else { "${env:ProgramFiles(x86)}\NSIS\makensis.exe" }
    & $compiler /V2 "/DROOT=$PWD" scripts/windows.nsi
    Check 'Windows packaging'
    Sign 'dist/Snow-Windows-Setup.exe'
} finally { Pop-Location }
