; Installeur Windows de ddimensionss (Inno Setup 6)
; Compile avec : ISCC.exe /DBuildDir=<dossier des artefacts Release> ddimensionss.iss

#ifndef BuildDir
  #define BuildDir "..\..\build\ddimensionss_artefacts\Release"
#endif
#ifndef AppVersion
  #define AppVersion "0.1.0"
#endif

[Setup]
AppId={{57023B71-AD26-4A1D-86A0-3E4B1987A875}
AppName=ddimensionss
AppVersion={#AppVersion}
AppPublisher=ddimensionss
DefaultDirName={autopf}\ddimensionss
DefaultGroupName=ddimensionss
DisableProgramGroupPage=yes
DisableDirPage=yes
OutputBaseFilename=ddimensionss-{#AppVersion}-windows-setup
OutputDir=output
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
UninstallDisplayName=ddimensionss

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Components]
Name: "vst3"; Description: "Plugin VST3"; Types: full compact custom; Flags: fixed
Name: "standalone"; Description: "Application autonome"; Types: full

[Files]
Source: "{#BuildDir}\VST3\ddimensionss.vst3\*"; DestDir: "{commoncf64}\VST3\ddimensionss.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#BuildDir}\Standalone\ddimensionss.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\ddimensionss"; Filename: "{app}\ddimensionss.exe"; Components: standalone
