; Installateur Windows de Rack, pour l'utilisateur courant, sans droits administrateur.
; Usage : makensis /DVERSION=x.y.z /DEXE=chemin\Rack.exe /DSORTIE=chemin\Rack-setup.exe paquets\rack.nsi
Unicode true
!ifndef VERSION | EXE | SORTIE
  !error "VERSION, EXE et SORTIE sont requis (/D)"
!endif
!define CLE "Software\Microsoft\Windows\CurrentVersion\Uninstall\Rack"

Name "Rack"
OutFile "${SORTIE}"
InstallDir "$LOCALAPPDATA\Programs\Rack"
RequestExecutionLevel user
SetCompressor /SOLID lzma
ManifestDPIAware true
VIProductVersion "${VERSION}.0"
VIAddVersionKey "ProductName" "Rack"
VIAddVersionKey "FileDescription" "Installation de Rack"
VIAddVersionKey "FileVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "Omeynu, licence AGPL v3"

!include MUI2.nsh
!define MUI_ICON "../ressources/rack.ico"
!define MUI_UNICON "../ressources/rack.ico"
!define MUI_ABORTWARNING
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\Rack.exe"
!define MUI_FINISHPAGE_RUN_TEXT "Lancer Rack"
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "French"

; Un exe en cours d'exécution ne peut pas être supprimé : on demande de fermer Rack.
!macro FermerRack
  ClearErrors
  Delete "$INSTDIR\Rack.exe"
  IfErrors 0 +4
    MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "Ferme Rack, puis réessaie." /SD IDCANCEL IDRETRY -3
    SetErrorLevel 2
    Abort
!macroend

Section
  !insertmacro FermerRack
  SetOutPath "$INSTDIR"
  File "/oname=Rack.exe" "${EXE}"
  WriteUninstaller "$INSTDIR\desinstaller.exe"
  CreateShortcut "$SMPROGRAMS\Rack.lnk" "$INSTDIR\Rack.exe"
  WriteRegStr HKCU "${CLE}" "DisplayName" "Rack"
  WriteRegStr HKCU "${CLE}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${CLE}" "DisplayIcon" "$INSTDIR\Rack.exe"
  WriteRegStr HKCU "${CLE}" "UninstallString" '"$INSTDIR\desinstaller.exe"'
  WriteRegDWORD HKCU "${CLE}" "NoModify" 1
  WriteRegDWORD HKCU "${CLE}" "NoRepair" 1
SectionEnd

; Les réglages et favoris (%APPDATA%\Rack) sont gardés.
Section "Uninstall"
  !insertmacro FermerRack
  Delete "$INSTDIR\desinstaller.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\Rack.lnk"
  DeleteRegKey HKCU "${CLE}"
SectionEnd
