; Instalador de LUDDY para Windows: copia el VST3 a C:\Program Files\Common Files\VST3
#define AppVersion GetEnv("LBFX_VERSION")

[Setup]
AppId={{6E3B7C2A-4D1F-4B8E-9A57-2C1D0F8B4E61}
AppName=LUDDY
AppVersion={#AppVersion}
AppPublisher=LUDDY
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
OutputDir=..\..\dist
OutputBaseFilename=LUDDY-Windows-Installer
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\LastBarFX
UninstallDisplayName=LUDDY
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "..\..\build\LastBarFX_artefacts\Release\VST3\LUDDY.vst3\*"; DestDir: "{commoncf64}\VST3\LUDDY.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[Messages]
es.FinishedLabel=Listo. Abre FL Studio > Options > Manage plugins > Find more plugins y busca LUDDY.

[InstallDelete]
; la version vieja es el mismo plugin con otro nombre: se quita para que no salga dos veces
Type: filesandordirs; Name: "{commoncf64}\VST3\Last Bar FX.vst3"
