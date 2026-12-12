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
Name: "recorder"; Description: "WaveViz Recorder (grabar la pantalla en 1920x1080 o vertical)"; Types: full compact

[Files]
Source: "..\build\WaveViz_artefacts\Release\VST3\WaveViz.vst3\*"; DestDir: "{commoncf64}\VST3\WaveViz.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\build\WaveViz_artefacts\Release\Standalone\WaveViz.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion
Source: "..\build\WaveVizRecorder_artefacts\Release\WaveViz Recorder.exe"; DestDir: "{app}"; Components: recorder; Flags: ignoreversion
Source: "..\build\ffmpeg\ffmpeg.exe"; DestDir: "{app}"; Components: recorder; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\WaveViz"; Filename: "{app}\WaveViz.exe"; Components: app
Name: "{group}\WaveViz Recorder"; Filename: "{app}\WaveViz Recorder.exe"; Components: recorder
Name: "{autodesktop}\WaveViz Recorder"; Filename: "{app}\WaveViz Recorder.exe"; Components: recorder; Tasks: desktopicon
Name: "{group}\Desinstalar WaveViz"; Filename: "{uninstallexe}"

[Tasks]
Name: "desktopicon"; Description: "Acceso directo a WaveViz Recorder en el escritorio"; Components: recorder

[Run]
Filename: "{app}\WaveViz.exe"; Description: "Abrir WaveViz"; Flags: nowait postinstall skipifsilent unchecked; Components: app
