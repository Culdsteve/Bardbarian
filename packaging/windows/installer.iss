; Inno Setup script for Bardbarian (Windows x64)
; Built by CI:  iscc /DAppVersion=3.3.0 /DSourceDir=<staging> /DOutputDir=<out> installer.iss

#ifndef AppVersion
  #define AppVersion "3.3.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\stage\windows"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif
#ifndef OutputBase
  #define OutputBase "Bardbarian-" + AppVersion + "-Windows-x64-Setup"
#endif

[Setup]
AppId={{9A3E61C4-7F25-4B8D-A1E0-5C2D8B7F4E13}
AppName=Bardbarian
AppVersion={#AppVersion}
AppPublisher=Bardbarian Audio
DefaultDirName={autopf}\Bardbarian
DefaultGroupName=Bardbarian
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBase}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
LicenseFile={#SourceDir}\LICENSE.txt
UninstallDisplayName=Bardbarian

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin (C:\Program Files\Common Files\VST3)"; Types: full custom
Name: "standalone"; Description: "Standalone application"; Types: full custom
Name: "extras"; Description: "Demo arps & motifs (MP3 + MIDI), README and the build prompt"; Types: full custom

[Files]
Source: "{#SourceDir}\Bardbarian.vst3\*"; DestDir: "{commoncf64}\VST3\Bardbarian.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#SourceDir}\Bardbarian.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#SourceDir}\examples\*"; DestDir: "{app}\examples"; Components: extras; Flags: recursesubdirs ignoreversion
Source: "{#SourceDir}\README.md"; DestDir: "{app}"; Components: extras; Flags: ignoreversion
Source: "{#SourceDir}\PROMPT.md"; DestDir: "{app}"; Components: extras; Flags: ignoreversion
Source: "{#SourceDir}\README-Windows.txt"; DestDir: "{app}"; Components: extras; Flags: ignoreversion

[Icons]
Name: "{group}\Bardbarian"; Filename: "{app}\Bardbarian.exe"; Components: standalone
Name: "{group}\Bardbarian examples"; Filename: "{app}\examples"; Components: extras
Name: "{group}\Uninstall Bardbarian"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\Bardbarian.exe"; Description: "Launch Bardbarian"; Flags: nowait postinstall skipifsilent; Components: standalone
