; Inno Setup script: produces dist\Inkling-Setup.exe from dist\Inkling
#define AppVersion "1.2.5"

[Setup]
AppId={{6C1C5B0E-8D9B-4B8E-9A61-3E3B2A1F7A10}
AppName=Inkling
AppVersion={#AppVersion}
AppPublisher=Inkling
DefaultDirName={autopf}\Inkling
DefaultGroupName=Inkling
OutputDir=..\..\dist
OutputBaseFilename=Inkling-Setup-{#AppVersion}
SetupIconFile=inkling.ico
UninstallDisplayIcon={app}\inkling.exe
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequiredOverridesAllowed=dialog
ChangesAssociations=yes
WizardStyle=modern

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Flags: unchecked
Name: "assoc"; Description: "Abrir archivos .txt y .md con Inkling"; Flags: unchecked

[Files]
Source: "..\..\dist\Inkling\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion

[Icons]
Name: "{group}\Inkling"; Filename: "{app}\inkling.exe"
Name: "{autodesktop}\Inkling"; Filename: "{app}\inkling.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\Inkling.Document"; ValueType: string; ValueData: "Inkling"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\Inkling.Document\DefaultIcon"; ValueType: string; ValueData: "{app}\inkling.exe,0"
Root: HKA; Subkey: "Software\Classes\Inkling.Document\shell\open\command"; ValueType: string; ValueData: """{app}\inkling.exe"" ""%1"""
Root: HKA; Subkey: "Software\Classes\.md\OpenWithProgids"; ValueType: string; ValueName: "Inkling.Document"; ValueData: ""; Flags: uninsdeletevalue; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\.txt\OpenWithProgids"; ValueType: string; ValueName: "Inkling.Document"; ValueData: ""; Flags: uninsdeletevalue; Tasks: assoc
Root: HKA; Subkey: "Software\Classes\Applications\inkling.exe\SupportedTypes"; ValueType: string; ValueName: ".txt"; ValueData: ""
Root: HKA; Subkey: "Software\Classes\Applications\inkling.exe\SupportedTypes"; ValueType: string; ValueName: ".md"; ValueData: ""

[Run]
Filename: "{app}\inkling.exe"; Description: "{cm:LaunchProgram,Inkling}"; Flags: nowait postinstall skipifsilent
