; Instalador de LAST BAR FX para Windows: copia el VST3 a C:\Program Files\Common Files\VST3
#define AppVersion GetEnv("LBFX_VERSION")

[Setup]
AppId={{6E3B7C2A-4D1F-4B8E-9A57-2C1D0F8B4E61}
AppName=Last Bar FX
AppVersion={#AppVersion}
AppPublisher=Last Bar FX
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
DisableReadyPage=yes
OutputDir=..\..\dist
OutputBaseFilename=LastBarFX-Windows-Installer
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallFilesDir={commonappdata}\LastBarFX
UninstallDisplayName=Last Bar FX
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Files]
Source: "..\..\build\LastBarFX_artefacts\Release\VST3\Last Bar FX.vst3\*"; DestDir: "{commoncf64}\VST3\Last Bar FX.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion

[Messages]
es.FinishedLabel=Listo. Abre FL Studio > Options > Manage plugins > Find more plugins y busca Last Bar FX.
