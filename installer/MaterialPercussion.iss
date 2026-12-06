; Windows installer for Material Percussion (Inno Setup 6).
;
; Built by .github/workflows/installer.yml. To build it by hand, stage the build output as
;   <StageDir>\VST3\Material Percussion.vst3\...
;   <StageDir>\Standalone\Material Percussion.exe
; and run:  ISCC /DAppVersion=0.1.0 /DStageDir=<StageDir> installer\MaterialPercussion.iss

#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif
#ifndef StageDir
  #define StageDir "stage"
#endif

#define AppName "Material Percussion"
#define AppExe  "Material Percussion.exe"
#define Bundle  "Material Percussion.vst3"

[Setup]
; AppId identifies the app for upgrades and uninstall. Never change it.
AppId={{8F3C2A71-5B9E-4D6A-A1C4-2E7B9D0F6A13}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppName}
AppPublisherURL=https://github.com/mtgoetz/MaterialPercussion
AppSupportURL=https://github.com/mtgoetz/MaterialPercussion/issues
AppUpdatesURL=https://github.com/mtgoetz/MaterialPercussion/releases
VersionInfoVersion={#AppVersion}
; The standalone app goes in Program Files; the plug-in folder is asked for on its own page.
DefaultDirName={autopf}\{#AppName}
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
MinVersion=10.0
WizardStyle=modern
Compression=lzma2/max
SolidCompression=yes
OutputDir=Output
OutputBaseFilename=MaterialPercussion-{#AppVersion}-Windows-Setup
UninstallDisplayName={#AppName}
UninstallDisplayIcon={app}\{#AppExe}
; Offer to close the app (or a DAW holding the plug-in) if its files are in use.
CloseApplications=yes

[Messages]
FinishedLabel=Setup has finished installing [name].%n%nTo use the plug-in in Ableton Live: open Options > Preferences > Plug-Ins, turn on "Use VST3 Plug-in System Folders" and click Rescan. Material Percussion then appears under Plug-Ins > Instruments. Other music software finds it after a plug-in rescan.

[Types]
Name: "full";   Description: "Plug-in and standalone app"
Name: "custom"; Description: "Choose what to install"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plug-in (for Ableton Live, FL Studio, Reaper, Cubase and other music software)"; Types: full custom
Name: "standalone"; Description: "Standalone app (play it without other music software)"; Types: full custom

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Components: standalone; Flags: unchecked

[InstallDelete]
; Replace the whole plug-in bundle so no files from an older version are left inside it.
Type: filesandordirs; Name: "{code:GetVst3Dir}\{#Bundle}"; Components: vst3

[Files]
Source: "{#StageDir}\VST3\{#Bundle}\*"; DestDir: "{code:GetVst3Dir}\{#Bundle}"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\Standalone\{#AppExe}"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; Components: standalone
Name: "{autodesktop}\{#AppName}";  Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Components: standalone; Flags: nowait postinstall skipifsilent

[Code]
var
  Vst3Page: TInputDirWizardPage;

function DefaultVst3Dir: String;
begin
  Result := ExpandConstant('{commoncf64}\VST3');
end;

procedure InitializeWizard;
begin
  Vst3Page := CreateInputDirPage(wpSelectComponents,
    'Plug-in Folder', 'Where should the VST3 plug-in be installed?',
    'Music software looks for VST3 plug-ins in the suggested folder:' + #13#10 +
      DefaultVst3Dir + #13#10#13#10 +
      'Keep it unless you keep your plug-ins somewhere else. To continue, click Next.',
    False, '');
  Vst3Page.Add('');
  // Reinstalls suggest the folder chosen last time; /VST3DIR=<folder> sets it for silent installs.
  Vst3Page.Values[0] := ExpandConstant('{param:VST3DIR}');
  if Vst3Page.Values[0] = '' then
    Vst3Page.Values[0] := GetPreviousData('Vst3Dir', DefaultVst3Dir);
end;

function ShouldSkipPage(PageID: Integer): Boolean;
begin
  Result := (PageID = Vst3Page.ID) and not WizardIsComponentSelected('vst3');
end;

function NextButtonClick(CurPageID: Integer): Boolean;
begin
  Result := True;
  if (CurPageID = Vst3Page.ID) and (Trim(Vst3Page.Values[0]) = '') then
  begin
    MsgBox('Choose a folder for the plug-in.', mbError, MB_OK);
    Result := False;
  end;
end;

function GetVst3Dir(Param: String): String;
begin
  Result := RemoveBackslashUnlessRoot(Trim(Vst3Page.Values[0]));
end;

procedure RegisterPreviousData(PreviousDataKey: Integer);
begin
  SetPreviousData(PreviousDataKey, 'Vst3Dir', GetVst3Dir(''));
end;

function UpdateReadyMemo(Space, NewLine, MemoUserInfoInfo, MemoDirInfo, MemoTypeInfo,
  MemoComponentsInfo, MemoGroupInfo, MemoTasksInfo: String): String;
begin
  Result := MemoComponentsInfo;
  if WizardIsComponentSelected('vst3') then
    Result := Result + NewLine + NewLine + 'Plug-in folder:' + NewLine + Space + GetVst3Dir('');
  if WizardIsComponentSelected('standalone') then
    Result := Result + NewLine + NewLine + 'App folder:' + NewLine + Space + ExpandConstant('{app}');
  if MemoTasksInfo <> '' then
    Result := Result + NewLine + NewLine + MemoTasksInfo;
end;
