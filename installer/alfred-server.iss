#ifndef MyAppVersion
  #error MyAppVersion is required
#endif
#ifndef SourceDir
  #error SourceDir is required
#endif

[Setup]
AppId={{D5ED05C6-63E4-4DAA-A38B-7BD21AA1E07C}
AppName=Alfred Server
AppVersion={#MyAppVersion}
AppPublisher=Alfred
DefaultDirName={localappdata}\Programs\Alfred Server
DefaultGroupName=Alfred Server
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.19041
Compression=lzma2/normal
SolidCompression=yes
WizardStyle=modern
SetupIconFile=alfred-server.ico
UninstallDisplayIcon={app}\alfred-server.exe
LicenseFile=..\LICENSE.txt
InfoAfterFile=..\docs\INSTALLATION.md
CloseApplications=no
RestartApplications=no
UninstallDisplayName=Alfred Server

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Crear acceso directo a Alfred Server en el escritorio"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\Alfred Server"; Filename: "{cmd}"; Parameters: "/K """"{app}\alfred-server.exe"" serve"""; WorkingDir: "{app}"
Name: "{group}\Consola de administración"; Filename: "{cmd}"; Parameters: "/K """"{app}\alfred-server.exe"" --help"""; WorkingDir: "{app}"
Name: "{group}\Primeros pasos"; Filename: "{sys}\notepad.exe"; Parameters: """{app}\PRIMEROS-PASOS.txt"""
Name: "{group}\Desinstalar Alfred Server"; Filename: "{uninstallexe}"
Name: "{autodesktop}\Alfred Server"; Filename: "{cmd}"; Parameters: "/K """"{app}\alfred-server.exe"" serve"""; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{sys}\notepad.exe"; Parameters: """{app}\PRIMEROS-PASOS.txt"""; Description: "Abrir primeros pasos de Alfred Server"; Flags: nowait postinstall skipifsilent unchecked
