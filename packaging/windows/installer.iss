; Instalador de INSANE para Windows: copia el VST3 a C:\Program Files\Common Files\VST3
#define AppVersion GetEnv("LBFX_VERSION")

[Setup]
AppId={{6E3B7C2A-4D1F-4B8E-9A57-2C1D0F8B4E61}
AppName=INSANE
AppVersion={#AppVersion}
AppPublisher=INSANE
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
OutputDir=..\..\dist
OutputBaseFilename=INSANE-Windows-Installer
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\LastBarFX
UninstallDisplayName=INSANE
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "..\..\build\LastBarFX_artefacts\Release\VST3\INSANE.vst3\*"; DestDir: "{commoncf64}\VST3\INSANE.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[Messages]
es.FinishedLabel=Listo. Abre FL Studio > Options > Manage plugins > Find more plugins y busca INSANE.

[InstallDelete]
; la version vieja es el mismo plugin con otro nombre: se quita para que no salga dos veces
Type: filesandordirs; Name: "{commoncf64}\VST3\Last Bar FX.vst3"
Type: filesandordirs; Name: "{commoncf64}\VST3\LUDDY.vst3"
