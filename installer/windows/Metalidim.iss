; Metalidim Windows installer (Inno Setup 6).
; Built by .github/workflows/windows-installer.yml:
;   ISCC /DAppVersion=x.y.z /DStage=<folder with Metalidim.exe, Metalidim.vst3, docs> Metalidim.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef Stage
  #define Stage "stage"
#endif

[Setup]
AppId={{6C1A9F2E-5B7D-4E3A-9C61-581D3A7E0B44}
AppName=Metalidim
AppVersion={#AppVersion}
AppVerName=Metalidim {#AppVersion}
AppPublisher=Metalidim
AppPublisherURL=https://github.com/vfxchris581/Metalidim
AppSupportURL=https://github.com/vfxchris581/Metalidim/issues
DefaultDirName={autopf}\Metalidim
DefaultGroupName=Metalidim
UninstallDisplayIcon={app}\Metalidim.exe
OutputBaseFilename=Metalidim-{#AppVersion}-Windows-Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=admin
ChangesAssociations=yes
SetupIconFile={#Stage}\Metalidim.ico
InfoBeforeFile={#Stage}\NOTICES.txt

[Types]
Name: "full"; Description: "Metalidim application and VST3 plug-in"
Name: "app"; Description: "Metalidim application only"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "app"; Description: "Metalidim (drum generator and studio)"; Types: full app custom; Flags: fixed
Name: "vst3"; Description: "Metalidim VST3 plug-in (drum generator for other DAWs)"; Types: full

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"
Name: "assoc"; Description: "Open .mdaw projects with Metalidim"; GroupDescription: "Files:"

[Files]
Source: "{#Stage}\Metalidim.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Stage}\docs\*"; DestDir: "{app}\docs"; Components: app; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Stage}\NOTICES.txt"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "{#Stage}\Metalidim.vst3\*"; DestDir: "{commoncf64}\VST3\Metalidim.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Metalidim"; Filename: "{app}\Metalidim.exe"
Name: "{group}\Metalidim documentation"; Filename: "https://github.com/vfxchris581/Metalidim"
Name: "{group}\Uninstall Metalidim"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Metalidim"; Filename: "{app}\Metalidim.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\.mdaw"; ValueType: string; ValueName: ""; ValueData: "Metalidim.Project"; Flags: uninsdeletevalue; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\Metalidim.Project"; ValueType: string; ValueName: ""; ValueData: "Metalidim Project"; Flags: uninsdeletekey; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\Metalidim.Project\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\Metalidim.exe,0"; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\Metalidim.Project\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\Metalidim.exe"" ""%1"""; Tasks: assoc

[Run]
Filename: "{app}\Metalidim.exe"; Description: "Start Metalidim"; Flags: nowait postinstall skipifsilent

; Settings (%APPDATA%\Metalidim) and projects (Documents\Metalidim Projects) belong to the
; user and are kept on uninstall.
