; The installer of the Windows server.
;
; Its own installer, not a component of the client's: the client installs per user and without
; administrator rights, while a service is the machine's and needs them; and the two are updated
; on their own, often on different machines. Not signed, so SmartScreen warns on the first run.
;
; What install.sh does on Linux, done for Windows:
; - the settings go to %ProgramData%\Leaf\server.env, written once and kept on an update, which
;   `leaf-server service` reads as systemd reads the unit's environment file;
; - %ProgramData%\Leaf is closed to everybody but the system and the administrators, as
;   /var/lib/leaf is to the service's account: the index and the keys are under it;
; - the service is registered under the name Leaf, started at boot, restarted when it stops on an
;   error, and stopped before its program is replaced;
; - the folder of the program is added to the machine's PATH, for the administration commands
;   (`leaf-server device add`), typed in an administrator's terminal, and taken out of it again
;   when the program is uninstalled.
;
; Everything the service keeps lives under %ProgramData%\Leaf, which only the system and the
; administrators can write: the index, the cache, the inbox, the drop folder, and the sealed and
; personal libraries. Left to the server's own default (« beside the library »), the last two
; landed in C:\Users\Public\Documents, which every local user can write to. The library itself
; is proposed there too, for the same reason: the service runs as the system, and a junction
; planted by a local user in a folder they can write would be read with the system's rights.
; A library that must be reached by other accounts is chosen on the wizard's page, knowingly.
;
; Built by `iscc /DAppVersion=… /DSourceDir=… leaf-server.iss`, from a folder holding
; leaf-server.exe, LICENSE, THIRD-PARTY-NOTICES.md and licenses/server-crates, the licences of the
; crates linked into the program (tools/crate_licenses.py).

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "dist"
#endif

[Setup]
AppId={{B3F2A7C1-8E44-4D2B-9A6F-5C1E0D7B92E4}
AppName=Leaf Server
AppVersion={#AppVersion}
AppPublisher=Leaf
DefaultDirName={autopf}\Leaf Server
DisableProgramGroupPage=yes
PrivilegesRequired=admin
OutputBaseFilename=Leaf-Server-{#AppVersion}-windows-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
ChangesEnvironment=yes
SetupIconFile=..\..\desktop\windows\leaf.ico
UninstallDisplayIcon={app}\leaf-server.exe

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Tasks]
; Offered on a first installation only: on an update the settings file is the person's and the
; firewall rule is already there, so the box did nothing and looked as if it did.
Name: "network"; Description: "Rendre Leaf accessible aux autres appareils du réseau (pare-feu ouvert sur le port choisi)"; Check: FirstInstall

[Files]
Source: "{#SourceDir}\leaf-server.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\THIRD-PARTY-NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\licenses\*"; DestDir: "{app}\licenses"; Flags: ignoreversion recursesubdirs

[Dirs]
Name: "{commonappdata}\Leaf"; Flags: uninsneveruninstall

[Registry]
Root: HKLM; Subkey: "SYSTEM\CurrentControlSet\Control\Session Manager\Environment"; \
  ValueType: expandsz; ValueName: "Path"; ValueData: "{olddata};{app}"; Check: NotInPath

[Run]
; The folder taken back from whoever made it — any local user may make a folder in
; %ProgramData% — then emptied of every entry and given two: the system and the administrators.
; By SID, not by name: « Administrateurs » and « Administrators » are the same group. A settings
; file somebody else planted in it keeps its owner, and the service refuses to read it.
Filename: "{sys}\icacls.exe"; Parameters: """{commonappdata}\Leaf"" /setowner *S-1-5-18"; Flags: runhidden
Filename: "{sys}\icacls.exe"; Parameters: """{commonappdata}\Leaf"" /reset"; Flags: runhidden
Filename: "{sys}\icacls.exe"; \
  Parameters: """{commonappdata}\Leaf"" /inheritance:r /grant:r *S-1-5-18:(OI)(CI)F *S-1-5-32-544:(OI)(CI)F"; \
  Flags: runhidden
Filename: "{sys}\icacls.exe"; Parameters: """{commonappdata}\Leaf\*"" /reset /T /C"; Flags: runhidden
Filename: "{sys}\sc.exe"; Parameters: "create Leaf binPath= ""\""{app}\leaf-server.exe\"" service"" start= delayed-auto DisplayName= ""Leaf"""; \
  Flags: runhidden; Check: not ServiceExists
Filename: "{sys}\sc.exe"; Parameters: "description Leaf ""Serveur de lecture Leaf : bibliothèque de BD, mangas et comics"""; Flags: runhidden
Filename: "{sys}\sc.exe"; Parameters: "failure Leaf reset= 86400 actions= restart/5000/restart/30000/restart/60000"; Flags: runhidden
Filename: "{sys}\netsh.exe"; \
  Parameters: "advfirewall firewall add rule name=""Leaf"" dir=in action=allow protocol=TCP localport={code:Port} program=""{app}\leaf-server.exe"""; \
  Flags: runhidden; Tasks: network; Check: FirstInstall
Filename: "{sys}\sc.exe"; Parameters: "start Leaf"; Flags: runhidden

[UninstallRun]
Filename: "{sys}\sc.exe"; Parameters: "stop Leaf"; Flags: runhidden; RunOnceId: "StopLeaf"
Filename: "{sys}\sc.exe"; Parameters: "delete Leaf"; Flags: runhidden; RunOnceId: "DeleteLeaf"
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""Leaf"""; Flags: runhidden; RunOnceId: "FirewallLeaf"

[Code]
var
  LibraryPage: TInputDirWizardPage;
  NetworkPage: TInputQueryWizardPage;
  First: Boolean;

function EnvFile: String;
begin
  Result := ExpandConstant('{commonappdata}\Leaf\server.env');
end;

{ The settings are asked only on a first installation: on an update, the file is the person's.
  Read once, before anything is written, so that the steps after the file is made still know. }
function InitializeSetup: Boolean;
begin
  First := not FileExists(EnvFile);
  Result := True;
end;

function FirstInstall: Boolean;
begin
  Result := First;
end;

function ServiceExists: Boolean;
var
  Code: Integer;
begin
  Result := Exec(ExpandConstant('{sys}\sc.exe'), 'query Leaf', '', SW_HIDE, ewWaitUntilTerminated, Code)
    and (Code = 0);
end;

function NotInPath: Boolean;
var
  Path: String;
begin
  if not RegQueryStringValue(HKLM, 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment', 'Path', Path) then
    Result := True
  else
    Result := Pos(';' + Uppercase(ExpandConstant('{app}')) + ';', ';' + Uppercase(Path) + ';') = 0;
end;

function Port(Param: String): String;
begin
  Result := Trim(NetworkPage.Values[0]);
end;

procedure InitializeWizard;
begin
  LibraryPage := CreateInputDirPage(wpSelectTasks, 'Bibliothèque',
    'Où sont vos BD, mangas et comics ?',
    'Le dossier que Leaf lit et range. Il peut déjà contenir des fichiers : Leaf les indexe sans les déplacer. ' +
    'Choisissez un dossier que seuls les administrateurs peuvent modifier : le service tourne avec les droits du système.',
    False, '');
  LibraryPage.Add('');
  LibraryPage.Values[0] := ExpandConstant('{commonappdata}\Leaf\library');

  NetworkPage := CreateInputQueryPage(LibraryPage.ID, 'Réseau',
    'Comment les appareils joindront-ils Leaf ?',
    'L''adresse publique est celle que les appareils taperont, par exemple https://leaf.example.net. ' +
    'Laissez-la vide si vous ne la connaissez pas encore : elle se règle plus tard dans ' +
    ExpandConstant('{commonappdata}') + '\Leaf\server.env.');
  NetworkPage.Add('Port :', False);
  NetworkPage.Add('Adresse publique (facultative) :', False);
  NetworkPage.Values[0] := '8081';
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := ((PageID = LibraryPage.ID) or (PageID = NetworkPage.ID)) and not FirstInstall;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Value: Integer;
begin
  Result := True;
  if CurPageID = NetworkPage.ID then
  begin
    Value := StrToIntDef(Trim(NetworkPage.Values[0]), 0);
    if (Value < 1) or (Value > 65535) then
    begin
      MsgBox('Le port est un nombre de 1 à 65535.', mbError, MB_OK);
      Result := False;
    end
    { What install.sh asks of the same field: off the loopback the clients speak only https, and
      an address that is not one made links no device accepts, found out at the first link. }
    else if (Trim(NetworkPage.Values[1]) <> '') and (Pos('https://', Lowercase(Trim(NetworkPage.Values[1]))) <> 1) then
    begin
      MsgBox('L''adresse publique doit commencer par https://, ou rester vide.', mbError, MB_OK);
      Result := False;
    end;
  end;
end;

{ A value as install.sh's `quote_environment_value` writes it, and as `env_file.rs` reads it
  back: between double quotes, with a quote or a backslash escaped. }
function Quoted(Value: String): String;
begin
  StringChangeEx(Value, '\', '\\', True);
  StringChangeEx(Value, '"', '\"', True);
  Result := '"' + Value + '"';
end;

procedure WriteSettings;
var
  Data, Library, Host: String;
begin
  Data := ExpandConstant('{commonappdata}\Leaf');
  Library := LibraryPage.Values[0];
  if WizardIsTaskSelected('network') then
    Host := '0.0.0.0'
  else
    Host := '127.0.0.1';
  ForceDirectories(Library);
  SaveStringToFile(EnvFile,
    '# Leaf server settings. Read by the service at each start: restart it after a change' + #13#10 +
    '# (Services, or `sc stop Leaf` then `sc start Leaf` in an administrator''s terminal).' + #13#10 +
    'LEAF_LIBRARY=' + Quoted(Library) + #13#10 +
    'LEAF_INBOX=' + Quoted(Data + '\inbox') + #13#10 +
    'LEAF_DROP=' + Quoted(Data + '\drop') + #13#10 +
    'LEAF_CACHE=' + Quoted(Data + '\cache') + #13#10 +
    'LEAF_DB=' + Quoted(Data + '\leaf.sqlite') + #13#10 +
    'LEAF_PERSONAL=' + Quoted(Data + '\personal') + #13#10 +
    'LEAF_SEALED=' + Quoted(Data + '\sealed') + #13#10 +
    'LEAF_KEYS=' + #13#10 +
    'LEAF_HOST=' + Host + #13#10 +
    'LEAF_PORT=' + Trim(NetworkPage.Values[0]) + #13#10 +
    'LEAF_PUBLIC_URL=' + Quoted(Trim(NetworkPage.Values[1])) + #13#10 +
    'LEAF_MAX_UPLOAD_MB=2048' + #13#10 +
    'LEAF_TRUST_PROXY=' + #13#10 +
    'LEAF_TLS_CERT=' + #13#10 +
    'LEAF_TLS_KEY=' + #13#10 +
    'LEAF_TLS_HOSTS=' + #13#10 +
    '# Windows has no folder in memory like /dev/shm: the pages of a personal library are' + #13#10 +
    '# rendered into a folder of the disk that only the service and the administrators can open.' + #13#10 +
    'LEAF_SEALED_CACHE_ON_DISK=1' + #13#10, False);
end;

{ Whether the settings name `Name`, with whatever value: a line the person emptied is theirs. }
function Names(Lines: TArrayOfString; Name: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 0 to GetArrayLength(Lines) - 1 do
    if Pos(Name + '=', Trim(Lines[I])) = 1 then
      Result := True;
end;

{ The value of `Name=`, as env_file.rs reads it: quotes taken off, `\\` and `\"` undone. }
function SettingOf(Lines: TArrayOfString; Name: String): String;
var
  I: Integer;
  Line: String;
begin
  Result := '';
  for I := 0 to GetArrayLength(Lines) - 1 do
  begin
    Line := Trim(Lines[I]);
    if Pos(Name + '=', Line) = 1 then
    begin
      Result := Trim(Copy(Line, Length(Name) + 2, MaxInt));
      if (Length(Result) >= 2) and (Result[1] = '"') then
        Result := Copy(Result, 2, Length(Result) - 2);
      StringChangeEx(Result, '\\', '\', True);
      StringChangeEx(Result, '\"', '"', True);
      Exit;
    end;
  end;
end;

{ An update keeps the person's file, but one written before the installer named `LEAF_PERSONAL`
  and `LEAF_SEALED` lacks them, and the server then puts both beside the library. Each missing line
  is added naming exactly the folder the server was already using, so that nothing moves and the
  file says where the data is. A line that is there, whatever it holds, is never touched. }
procedure AddMissingFolders;
var
  Lines: TArrayOfString;
  Beside, Added: String;
begin
  if not LoadStringsFromFile(EnvFile, Lines) then
    Exit;
  Beside := ExtractFileDir(RemoveBackslash(SettingOf(Lines, 'LEAF_LIBRARY')));
  if Beside = '' then
    Exit;
  Added := '';
  if not Names(Lines, 'LEAF_PERSONAL') then
    Added := Added + 'LEAF_PERSONAL=' + Quoted(Beside + '\personal') + #13#10;
  if not Names(Lines, 'LEAF_SEALED') then
    Added := Added + 'LEAF_SEALED=' + Quoted(Beside + '\sealed') + #13#10;
  if Added <> '' then
    SaveStringToFile(EnvFile, Added, True);
end;

{ The program cannot be replaced while the service runs it: stopped first, and waited for. }
procedure StopService;
var
  Code, Tries: Integer;
begin
  if not ServiceExists then
    Exit;
  Exec(ExpandConstant('{sys}\sc.exe'), 'stop Leaf', '', SW_HIDE, ewWaitUntilTerminated, Code);
  for Tries := 1 to 30 do
  begin
    Exec(ExpandConstant('{sys}\cmd.exe'), '/c sc query Leaf | find "STOPPED"', '', SW_HIDE, ewWaitUntilTerminated, Code);
    if Code = 0 then
      Exit;
    Sleep(1000);
  end;
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
  begin
    StopService;
    if FirstInstall then
    begin
      ForceDirectories(ExpandConstant('{commonappdata}\Leaf'));
      WriteSettings;
    end
    else
      AddMissingFolders;
  end;
end;

{ The entry of the PATH put there by the installation, and only that one: the value belongs to the
  machine, and what the other programs added to it stays. Left behind, it named a folder that no
  longer exists on every administrator's terminal. }
procedure RemoveFromPath;
var
  Key, Path, Entry: String;
  At: Integer;
begin
  Key := 'SYSTEM\CurrentControlSet\Control\Session Manager\Environment';
  if not RegQueryStringValue(HKLM, Key, 'Path', Path) then
    Exit;
  Entry := ';' + ExpandConstant('{app}');
  At := Pos(Uppercase(Entry + ';'), Uppercase(Path + ';'));
  if At = 0 then
    Exit;
  Delete(Path, At, Length(Entry));
  RegWriteExpandStringValue(HKLM, Key, 'Path', Path);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
    StopService
  else if CurUninstallStep = usPostUninstall then
    RemoveFromPath;
end;
