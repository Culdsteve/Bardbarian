; Inno Setup script for Bardbarian Orchestra (Windows x64)
; Built by CI:  iscc /DAppVersion=1.0.0 /DSourceDir=<staging> /DOutputDir=<out> installer.iss

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\..\stage\windows"
#endif
#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif
#ifndef OutputBase
  #define OutputBase "Bardbarian-Orchestra-" + AppVersion + "-Windows-x64-Setup"
#endif

[Setup]
AppId={{6C1F5A8E-2B7D-4F0E-9D3A-B4A2D0C1E9F7}
AppName=Bardbarian Orchestra
AppVersion={#AppVersion}
AppPublisher=Bardbarian Audio
DefaultDirName={autopf}\Bardbarian Orchestra
DefaultGroupName=Bardbarian Orchestra
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#OutputDir}
OutputBaseFilename={#OutputBase}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
PrivilegesRequired=admin
LicenseFile={#SourceDir}\LICENSE.txt
UninstallDisplayName=Bardbarian Orchestra

[Types]
Name: "full"; Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin"; Types: full custom
Name: "standalone"; Description: "Standalone application"; Types: full custom
Name: "extras"; Description: "Demo MIDI cue and README"; Types: full custom

[Files]
Source: "{#SourceDir}\Bardbarian Orchestra.vst3\*"; DestDir: "{commoncf64}\VST3\Bardbarian Orchestra.vst3"; Components: vst3; Flags: recursesubdirs ignoreversion
Source: "{#SourceDir}\Bardbarian Orchestra.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#SourceDir}\bardrender.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#SourceDir}\Bardbarian_IronOath_Dm_110bpm.mid"; DestDir: "{app}"; Components: extras; Flags: ignoreversion
Source: "{#SourceDir}\README.md"; DestDir: "{app}"; Components: extras; Flags: ignoreversion

[Icons]
Name: "{group}\Bardbarian Orchestra"; Filename: "{app}\Bardbarian Orchestra.exe"; Components: standalone
Name: "{group}\Uninstall Bardbarian Orchestra"; Filename: "{uninstallexe}"

[Run]
Filename: "{app}\Bardbarian Orchestra.exe"; Description: "Launch Bardbarian Orchestra"; Flags: nowait postinstall skipifsilent; Components: standalone
