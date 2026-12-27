#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif
#ifndef MySourceDir
  #define MySourceDir "..\dist"
#endif
#ifndef MyOutputDir
  #define MyOutputDir "..\release"
#endif

[Setup]
AppId={{8E3C6F2A-4B91-4D7E-A2C5-9F1B3D6E7A84}
AppName=DATAFLOW
AppVersion={#MyAppVersion}
AppVerName=DATAFLOW {#MyAppVersion}
AppPublisher=skaywhay
AppPublisherURL=https://github.com/skaywhay/DataFlowFactory
AppSupportURL=https://github.com/skaywhay/DataFlowFactory/issues
AppUpdatesURL=https://github.com/skaywhay/DataFlowFactory/releases
DefaultDirName={localappdata}\DataFlowFactory
DefaultGroupName=DATAFLOW
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
LicenseFile={#MySourceDir}\LICENSE
OutputDir={#MyOutputDir}
OutputBaseFilename=DataFlowFactory-Setup-v{#MyAppVersion}
Compression=lzma2/ultra64
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\DataflowFactory.exe
SetupIconFile=..\assets\icon.ico

[Languages]
Name: "russian"; MessagesFile: "compiler:Languages\Russian.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#MySourceDir}\DataflowFactory.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#MySourceDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#MySourceDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\DATAFLOW"; Filename: "{app}\DataflowFactory.exe"
Name: "{autodesktop}\DATAFLOW"; Filename: "{app}\DataflowFactory.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\DataflowFactory.exe"; Description: "{cm:LaunchProgram,DATAFLOW}"; Flags: nowait postinstall skipifsilent
