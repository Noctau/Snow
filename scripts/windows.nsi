Unicode true
!include "MUI2.nsh"
!include "LogicLib.nsh"
!include "x64.nsh"
!ifndef ROOT
!define ROOT ".."
!endif
Name "Snow"
OutFile "${ROOT}\dist\Snow-Windows-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\Noctau\Snow"
RequestExecutionLevel user
SetCompressor /SOLID lzma
Icon "${ROOT}\assets\Snow.ico"
UninstallIcon "${ROOT}\assets\Snow.ico"
VIProductVersion "1.1.1.0"
VIAddVersionKey "ProductName" "Snow"
VIAddVersionKey "ProductVersion" "1.1.1"
VIAddVersionKey "CompanyName" "Noctau"
VIAddVersionKey "FileDescription" "Snow Setup"
VIAddVersionKey "FileVersion" "1.1.1"
VIAddVersionKey "LegalCopyright" "Copyright 2026 Nikita Bakurkin"
!define MUI_FINISHPAGE_RUN "$INSTDIR\Snow.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Запустить Snow"
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "Russian"
!macro CheckRunning prefix
Function ${prefix}checkRunning
loop:
  FindWindow $0 "Snow.Controller" "Snow"
  StrCmp $0 0 done
  IfSilent cancel
  MessageBox MB_RETRYCANCEL|MB_ICONINFORMATION "Завершите Snow через меню снежинки и нажмите «Повторить»." IDRETRY loop
cancel:
  SetErrorLevel 1
  Abort
done:
FunctionEnd
!macroend
!insertmacro CheckRunning ""
!insertmacro CheckRunning "un."
Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_OK|MB_ICONSTOP "Для Snow нужна 64-разрядная Windows."
    Abort
  ${EndIf}
  Call checkRunning
FunctionEnd
Function un.onInit
  Call un.checkRunning
FunctionEnd
Section
  SetShellVarContext current
  SetOutPath "$INSTDIR"
  File "${ROOT}\build\Snow.exe"
  File "${ROOT}\LICENSE"
  WriteUninstaller "$INSTDIR\Uninstall.exe"
  CreateShortcut "$SMPROGRAMS\Snow.lnk" "$INSTDIR\Snow.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NoctauSnow" "DisplayName" "Snow"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NoctauSnow" "Publisher" "Noctau"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NoctauSnow" "DisplayVersion" "1.1.1"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NoctauSnow" "DisplayIcon" "$INSTDIR\Snow.exe"
  WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NoctauSnow" "UninstallString" '"$INSTDIR\Uninstall.exe"'
SectionEnd
Section "Uninstall"
  SetShellVarContext current
  DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "NoctauSnow"
  DeleteRegKey HKCU "Software\Microsoft\Windows\CurrentVersion\Uninstall\NoctauSnow"
  DeleteRegKey HKCU "Software\Noctau\Snow"
  Delete "$LOCALAPPDATA\Noctau\Snow\picture.png"
  Delete "$LOCALAPPDATA\Noctau\Snow\badge.png"
  RMDir "$LOCALAPPDATA\Noctau\Snow"
  Delete "$SMPROGRAMS\Snow.lnk"
  Delete "$INSTDIR\Snow.exe"
  Delete "$INSTDIR\LICENSE"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
SectionEnd
