#ifndef AppVersion
  #define AppVersion "1.1.0"
#endif
#ifndef StageDir
  #define StageDir "..\..\dist\voidray-1.1.0-windows-x64"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif

[Setup]
AppId={{7E8E1E4A-2A7F-4D5A-9A3A-6E1F9C8D4B21}
AppName=VoidRay
AppVersion={#AppVersion}
AppVerName=VoidRay {#AppVersion}
AppPublisher=VoidRay
AppPublisherURL=https://github.com/ahbandegan/VoidRay
AppSupportURL=https://github.com/ahbandegan/VoidRay/issues
DefaultDirName={autopf}\VoidRay
DefaultGroupName=VoidRay
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename=VoidRay-{#AppVersion}-windows-x64-setup
SetupIconFile=..\..\resources\icons\voidray.ico
UninstallDisplayIcon={app}\voidray.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#StageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\VoidRay"; Filename: "{app}\voidray.exe"; IconFilename: "{app}\voidray.exe"
Name: "{group}\Uninstall VoidRay"; Filename: "{uninstallexe}"
Name: "{autodesktop}\VoidRay"; Filename: "{app}\voidray.exe"; IconFilename: "{app}\voidray.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\voidray"; ValueType: string; ValueName: ""; ValueData: "URL:VoidRay Protocol"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\voidray"; ValueType: string; ValueName: "URL Protocol"; ValueData: ""
Root: HKA; Subkey: "Software\Classes\voidray\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\voidray.exe,0"
Root: HKA; Subkey: "Software\Classes\voidray\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\voidray.exe"" ""%1"""

[Run]
Filename: "{app}\voidray.exe"; Description: "{cm:LaunchProgram,VoidRay}"; Flags: nowait postinstall skipifsilent
