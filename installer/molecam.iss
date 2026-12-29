; Makes MoleCam-setup.exe with Inno Setup 6.
;   ISCC /DArm=<full path of the folder packaged for ARM> /DIntel=<and of the one for Intel and AMD> /DVersion=0.6.0 /O<where to put it> installer\molecam.iss
[Setup]
AppId={{7C0E8B52-3B0E-4B0D-9C4B-5E0B7A1D6F24}
AppName=MoleCam
AppVersion={#Version}
AppVerName=MoleCam {#Version}
AppPublisher=molehome
AppCopyright=Copyright 2026 molehome
AppPublisherURL=https://github.com/molehome/MoleCam
VersionInfoVersion={#Version}
OutputBaseFilename=MoleCam-setup
SetupIconFile=..\app\app.ico
UninstallDisplayName=MoleCam
UninstallDisplayIcon={app}\MoleCam.exe
DefaultDirName={autopf}\MoleCam
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
; The camera runs inside a Windows service, so it must be built for the computer's own processor. Both kinds are in here.
ArchitecturesAllowed=arm64 or x64os
ArchitecturesInstallIn64BitMode=arm64 or x64os
MinVersion=10.0.22000
; Done below instead. Otherwise Setup would offer to close the call app.
CloseApplications=no
UsedUserAreasWarning=no
WizardStyle=modern
SolidCompression=yes
; Only tools/release/make_signed.ps1 asks for this. It signs the setup program, and the uninstaller inside it.
#ifdef Sign
SignTool=molecam
SignedUninstaller=yes
#endif

[Messages]
ReadyLabel2a=Close your calls first: this restarts Windows' camera services, so any camera in use will stop.
ReadyLabel2b=Close your calls first: this restarts Windows' camera services, so any camera in use will stop.
FinishedLabel=In your call, choose the camera called MoleCam.%n%nTo set it up, click the ring with an orange centre, near the clock, and choose Settings. Blur is on. Gestures are off until you turn them on there.%n%nMoleCam looks for a newer version on GitHub once a day, and sends nothing about you. You can turn that off in the same place.%n%nTo remove MoleCam, use Settings > Apps > Installed apps.
FinishedLabelNoIcons=In your call, choose the camera called MoleCam.
ConfirmUninstall=Remove MoleCam, its camera, its settings and its log?%n%nClose your calls first: this restarts Windows' camera services.

[InstallDelete]
; From the zip that came before this installer, or an older version
Type: files; Name: "{app}\uninstall.ps1"
Type: filesandordirs; Name: "{app}\models"
Type: filesandordirs; Name: "{app}\licences"
Type: filesandordirs; Name: "{app}\pictures"

[Files]
; What is the same for both
Source: "{#Arm}\*"; Excludes: "*.exe,*.dll"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
; And the programs, for this computer's processor
Source: "{#Arm}\*.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: IsArm64
Source: "{#Arm}\*.dll"; Excludes: "MoleCamSource.dll"; DestDir: "{app}"; Flags: ignoreversion; Check: IsArm64
Source: "{#Arm}\MoleCamSource.dll"; DestDir: "{app}"; Flags: ignoreversion regserver restartreplace uninsrestartdelete; Check: IsArm64
Source: "{#Intel}\*.exe"; DestDir: "{app}"; Flags: ignoreversion; Check: not IsArm64
Source: "{#Intel}\*.dll"; Excludes: "MoleCamSource.dll"; DestDir: "{app}"; Flags: ignoreversion; Check: not IsArm64
Source: "{#Intel}\MoleCamSource.dll"; DestDir: "{app}"; Flags: ignoreversion regserver restartreplace uninsrestartdelete; Check: not IsArm64

[UninstallDelete]
; The setup program of the last update
Type: filesandordirs; Name: "{app}\update"

[Icons]
Name: "{autoprograms}\MoleCam"; Filename: "{app}\MoleCam.exe"

[Run]
; As you, not as administrator
Filename: "{app}\MoleCam.exe"; Description: "Start MoleCam"; Flags: postinstall nowait skipifsilent runasoriginaluser
; After an update, which runs as administrator from the start, so the way back to you is through your own desktop
Filename: "{win}\explorer.exe"; Parameters: """{app}\MoleCam.exe"""; Flags: nowait; Check: Relaunch

[Code]
const
  Rule = 'MoleCam: no network';
  Rules = 'SYSTEM\CurrentControlSet\Services\SharedAccess\Parameters\FirewallPolicy\FirewallRules';

function Relaunch: Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), '/RELAUNCH') = 0 then Result := True;
end;

function RunQuietly(const Name, Parameters: String): Boolean;
var
  Code: Integer;
begin
  Result := Exec(Name, Parameters, '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0);
  Log(Format('%s %s: %d', [Name, Parameters, Code]));
end;

{ Windows keeps the camera DLL open. Its services start again by themselves when next needed. }
procedure StopCameraServices;
begin
  RunQuietly(ExpandConstant('{sys}\net.exe'), 'stop FrameServerMonitor /y');
  RunQuietly(ExpandConstant('{sys}\net.exe'), 'stop FrameServer /y');
  Sleep(1000);
end;

procedure StopApp;
begin
  RunQuietly(ExpandConstant('{sys}\taskkill.exe'), '/f /im MoleCam.exe');
end;

{ Versions up to 0.7.0 added a firewall rule. This one does not touch the firewall, except to take that rule away where it is found. }
procedure RemoveOldRule;
var
  Names: TArrayOfString;
  Value: String;
  I: Integer;
  Found: Boolean;
begin
  Found := False;
  if RegGetValueNames(HKLM, Rules, Names) then
    for I := 0 to GetArrayLength(Names) - 1 do
      if RegQueryStringValue(HKLM, Rules, Names[I], Value) and (Pos('|Name=' + Rule + '|', Value) > 0) then Found := True;
  if Found then RunQuietly(ExpandConstant('{sys}\netsh.exe'), 'advfirewall firewall delete rule name="' + Rule + '"');
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  StopApp;
  if FileExists(ExpandConstant('{app}\MoleCamSource.dll')) then StopCameraServices;
  Result := '';
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssPostInstall then RemoveOldRule;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  case CurUninstallStep of
    usUninstall:
      begin
        StopApp;
        { Off the camera list first, so that an open call cannot load the DLL again. }
        RunQuietly(ExpandConstant('{app}\MoleCam.exe'), '--unregister --quiet');
        StopCameraServices;
        RemoveOldRule;
      end;
    usPostUninstall:
      begin
        RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'MoleCam');
        RegDeleteKeyIncludingSubkeys(HKCU, 'Software\MoleCam');
        DelTree(ExpandConstant('{localappdata}\MoleCam'), True, True, True);
      end;
  end;
end;
