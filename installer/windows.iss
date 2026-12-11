; Instalador de WaveViz para Windows (lo compila GitHub Actions con Inno Setup)
#define AppVersion GetEnv("WAVEVIZ_VERSION")
#if AppVersion == ""
  #define AppVersion "1.0.0"
#endif

[Setup]
AppId={{6B2E9C41-6F3A-4C7E-9D51-3A8E2F7B1C90}
AppName=WaveViz
AppVersion={#AppVersion}
AppPublisher=Lucas
DefaultDirName={autopf}\WaveViz
DefaultGroupName=WaveViz
DisableProgramGroupPage=yes
OutputDir=..\dist
OutputBaseFilename=WaveViz-Windows-Setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
WizardStyle=modern

[Languages]
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Components]
Name: "vst3"; Description: "Plugin VST3 (FL Studio, Ableton, etc.)"; Types: full compact custom; Flags: fixed
Name: "app";  Description: "App independiente (sin DAW)"; Types: full

[Files]
Source: "..\build\WaveViz_artefacts\Release\VST3\WaveViz.vst3\*"; DestDir: "{commoncf64}\VST3\WaveViz.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\build\WaveViz_artefacts\Release\Standalone\WaveViz.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\WaveViz"; Filename: "{app}\WaveViz.exe"; Components: app
Name: "{group}\Desinstalar WaveViz"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\WaveViz.exe"; Description: "Abrir WaveViz"; Flags: nowait postinstall skipifsilent unchecked; Components: app
