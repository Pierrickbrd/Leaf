; The installer of the Windows client.
;
; Per user and without administrator rights: Leaf writes nothing outside the folder it is
; installed in and the user's own settings, and a link `leaf://…` is registered for this user
; alone, which is enough for the browser of the same user to open it. Not signed, so Windows
; SmartScreen warns on the first run; « Informations complémentaires », then « Exécuter quand
; même », once.
;
; Built by `iscc /DAppVersion=… /DSourceDir=… leaf.iss`, from the folder `windeployqt` filled.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "dist"
#endif

[Setup]
AppId={{6E0B9C57-3F1E-4C0E-9B8F-2D5A7F0C41A3}
AppName=Leaf
AppVersion={#AppVersion}
AppPublisher=Leaf
DefaultDirName={autopf}\Leaf
DefaultGroupName=Leaf
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
OutputBaseFilename=Leaf-{#AppVersion}-windows-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; The program is built for x64 only: on another machine the installer said nothing and the
; program failed to start.
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\leaf-desktop.exe
SetupIconFile=leaf.ico

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[Icons]
Name: "{group}\Leaf"; Filename: "{app}\leaf-desktop.exe"
Name: "{autodesktop}\Leaf"; Filename: "{app}\leaf-desktop.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Créer un raccourci sur le Bureau"; Flags: unchecked

; `leaf://` : a link carries the address and the one-time code of a device to link. The command
; is the program with the link as its argument, which is what `main` reads.
[Registry]
Root: HKCU; Subkey: "Software\Classes\leaf"; ValueType: string; ValueData: "URL:Leaf"; Flags: uninsdeletekey
Root: HKCU; Subkey: "Software\Classes\leaf"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKCU; Subkey: "Software\Classes\leaf\DefaultIcon"; ValueType: string; ValueData: "{app}\leaf-desktop.exe,0"
Root: HKCU; Subkey: "Software\Classes\leaf\shell\open\command"; ValueType: string; ValueData: """{app}\leaf-desktop.exe"" ""%1"""

[Run]
Filename: "{app}\leaf-desktop.exe"; Description: "Lancer Leaf"; Flags: nowait postinstall skipifsilent
; Run silently by the application updating itself (`Updates::install`), which quit to let its
; files be replaced: the new one is opened in its place.
Filename: "{app}\leaf-desktop.exe"; Flags: nowait; Check: Relaunch

[Code]
function Relaunch: Boolean;
begin
  Result := WizardSilent and (ExpandConstant('{param:RELAUNCH|0}') = '1');
end;
