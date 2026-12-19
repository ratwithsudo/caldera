#define MyAppName "Caldera"
#define MyAppVersion "0.0.1"
#define MyAppExeName "caldera.exe"

[Setup]
AppId={{8F3C2A91-6B47-4D1E-9C08-2E7A5B4D1F60}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=Caldera
DefaultDirName={localappdata}\Programs\Caldera
DefaultGroupName=Caldera
DisableProgramGroupPage=yes
OutputDir=..
OutputBaseFilename=caldera-{#MyAppVersion}-setup
Compression=lzma
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\{#MyAppExeName}
SetupLogging=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional shortcuts:"; Flags: unchecked

[Files]
Source: "..\dist\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Caldera"; Filename: "{app}\{#MyAppExeName}"
Name: "{autodesktop}\Caldera"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#MyAppExeName}"; Description: "Launch Caldera"; Flags: nowait postinstall skipifsilent
