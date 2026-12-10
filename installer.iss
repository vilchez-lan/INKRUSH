; Script de instalacion de INKRUSH VST3 para Windows (Inno Setup 6)

[Setup]
AppId={{8D4F2E1A-9B3C-4E7D-A215-6F8C1B3E9A40}
AppName=INKRUSH
AppVersion=1.0.0
AppPublisher=Vilchez
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallFilesDir={commoncf64}\Vilchez\INKRUSH
OutputDir=Output
OutputBaseFilename=INKRUSH-v1.0.0-Windows-Installer
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
LicenseFile=TERMS.md

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "build\INKRUSH_artefacts\Release\VST3\INKRUSH.vst3\*"; DestDir: "{app}\INKRUSH.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
