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
Type: files; Name: "{app}\molecam-probe.exe"
Type: files; Name: "{app}\concrt140.dll"
Type: files; Name: "{app}\msvcp140_2.dll"
Type: files; Name: "{app}\msvcp140_atomic_wait.dll"
Type: files; Name: "{app}\msvcp140_codecvt_ids.dll"
Type: files; Name: "{app}\vcruntime140_1.dll"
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

[Tasks]
; Only the first time. After that the choice is in MoleCam's settings, and Setup leaves it alone.
Name: "startup"; Description: "Start MoleCam when I sign in to Windows"; GroupDescription: "So that its camera is ready for your calls, and it can look for updates:"; Check: FirstTime

[Run]
; As you, not as administrator
Filename: "{app}\MoleCam.exe"; Parameters: "--start-with-windows"; Flags: runasoriginaluser; Tasks: startup; Check: Asked
Filename: "{app}\MoleCam.exe"; Description: "Start MoleCam"; Flags: postinstall nowait skipifsilent runasoriginaluser
; After an update, which runs as administrator from the start, so the way back to you is through your own desktop
Filename: "{win}\explorer.exe"; Parameters: """{app}\MoleCam.exe"""; Flags: nowait; Check: Relaunch

[Code]
var
  Closed, Finished, Ours: Boolean;  { MoleCam was open and we closed it; Setup got to its end; MoleCam's own updater started it }

function Told(const Option: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), Option) = 0 then Result := True;
end;

{ From the updater of 0.8.2 and earlier, unless another person's password was typed: then MoleCam would start as them. Later ones say /WATCHED, and open
  MoleCam again themselves. }
function Relaunch: Boolean;
begin
  Result := Told('/RELAUNCH');
end;

function FirstTime: Boolean;
begin
  Result := not FileExists(ExpandConstant('{autopf}\MoleCam\MoleCam.exe'));
end;

{ A silent install, such as the Microsoft Store's, shows the question to nobody, so it changes nothing unless it is told to. }
function Asked: Boolean;
begin
  Result := not WizardSilent or Told('/STARTWITHWINDOWS');
end;

function RunQuietly(const Name, Parameters: String): Boolean;
var
  Code: Integer;
begin
  Result := Exec(Name, Parameters, '', SW_HIDE, ewWaitUntilTerminated, Code) and (Code = 0);
  Log(Format('%s %s: %d', [Name, Parameters, Code]));
end;

{ Uninstalling runs as an administrator, who may be another person to Windows. So Settings > Apps runs our own program first, as the person who is
  there. It starts the uninstaller, and takes away that person's camera, settings and log when Leave, below, says so. See update/update.h. }
procedure CurStepChanged(CurStep: TSetupStep);
var
  Key, Command: String;
begin
  if CurStep = ssDone then Finished := True;
  if CurStep <> ssPostInstall then exit;
  Key := 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{7C0E8B52-3B0E-4B0D-9C4B-5E0B7A1D6F24}_is1';
  Command := '"' + ExpandConstant('{app}\MoleCamUpdate.exe') + '" uninstall';
  if RegWriteStringValue(HKLM, Key, 'UninstallString', Command) then
    RegWriteStringValue(HKLM, Key, 'QuietUninstallString', Command + ' quiet');
end;

function InitializeUninstall: Boolean;
begin
  CreateMutex('MoleCam.Uninstalling');  { MoleCamUpdate waits for as long as this is there }
  Result := True;
end;

{ Windows keeps the camera DLL open. Its services start again by themselves when next needed. }
procedure StopCameraServices;
begin
  RunQuietly(ExpandConstant('{sys}\net.exe'), 'stop FrameServerMonitor /y');
  RunQuietly(ExpandConstant('{sys}\net.exe'), 'stop FrameServer /y');
  Sleep(1000);
end;

{ A program that is running cannot be opened for writing, whoever started it. }
function Running(const Name: String): Boolean;
var
  F: TFileStream;
begin
  Result := False;
  if not FileExists(Name) then exit;
  try
    F := TFileStream.Create(Name, fmOpenReadWrite);
    F.Free;
  except
    Result := True;
  end;
end;

{ Asks MoleCam to close, as its menu does. Ended by force only if it is still there after that: stuck, or in another person's session. }
procedure StopApp;
var
  App: String;
  Window: HWND;
  I: Integer;
begin
  App := ExpandConstant('{app}\MoleCam.exe');
  Window := FindWindowByClassName('MoleCamTray');
  if Window <> 0 then begin
    PostMessage(Window, 16, 0, 0);  { WM_CLOSE }
    for I := 1 to 80 do begin
      Sleep(100);
      if not Running(App) then break;
    end;
  end;
  if Running(App) then RunQuietly(ExpandConstant('{sys}\taskkill.exe'), '/f /im MoleCam.exe');
end;

{ Tells what runs as the person who is there to take away what is theirs: MoleCam itself, if it is running, and what Settings > Apps started. }
procedure Leave;
var
  Window: HWND;
  I: Integer;
begin
  Window := FindWindowByClassName('MoleCamTray');
  if Window <> 0 then begin
    PostMessage(Window, 32772, 0, 0);  { kLeave }
    for I := 1 to 100 do begin
      Sleep(100);
      if not Running(ExpandConstant('{app}\MoleCam.exe')) then break;
    end;
  end;
  Window := FindWindowByClassName('MoleCamLeaving');
  if Window <> 0 then begin
    PostMessage(Window, 32772, 0, 0);
    for I := 1 to 200 do begin
      Sleep(100);
      if not Running(ExpandConstant('{app}\MoleCamUpdate.exe')) then break;
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Closed := FindWindowByClassName('MoleCamTray') <> 0;
  Ours := CompareText(ExpandConstant('{srcexe}'), ExpandConstant('{app}\update\MoleCam-setup.exe')) = 0;
  StopApp;
  if FileExists(ExpandConstant('{app}\MoleCamSource.dll')) then StopCameraServices;
  Result := '';
end;

{ The updater of 0.8.2 and earlier does not wait for Setup, so only Setup can put right what it cannot see: that Setup failed, or that nobody opens
  MoleCam again. This is for the update from those versions. }
procedure DeinitializeSetup;
var
  Code: Integer;
begin
  if not Closed or not Ours or Told('/WATCHED') then exit;
  if Relaunch then begin
    if not Finished then Exec(ExpandConstant('{win}\explorer.exe'), '"' + ExpandConstant('{app}\MoleCam.exe') + '"', '', SW_SHOWNORMAL, ewNoWait, Code);
  end else if Finished then
    MsgBox('MoleCam is up to date, and closed.' + #13#10#13#10 + 'To use its camera again, open MoleCam from the Start menu.', mbInformation, MB_OK)
  else
    MsgBox('The update did not finish, and MoleCam is closed.' + #13#10#13#10 + 'Open MoleCam from the Start menu, then try again from its settings.', mbError, MB_OK);
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  case CurUninstallStep of
    usUninstall:
      begin
        Leave;
        StopApp;
        { And the same for the administrator, who may be the same person. Off the camera list first, so that an open call cannot load the DLL again. }
        RunQuietly(ExpandConstant('{app}\MoleCam.exe'), '--forget');
        StopCameraServices;
      end;
    usPostUninstall:
      begin
        RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', 'MoleCam');
        RegDeleteKeyIncludingSubkeys(HKCU, 'Software\MoleCam');
        DelTree(ExpandConstant('{localappdata}\MoleCam'), True, True, True);
      end;
  end;
end;
