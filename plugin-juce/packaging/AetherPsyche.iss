; Aether Psyche — Windows installer (Inno Setup 6+)
; Freeware. Build the plugin first (see PLUGIN-ABLETON-LIVE-12.md), then:
;   ISCC.exe /DBuildDir=C:\path\to\build plugin-juce\packaging\AetherPsyche.iss
; The component page lets the user choose exactly what to install:
; VST3 plugin, Standalone app, AAX plugin (only offered when an .aaxplugin
; was actually built — see AETHER_ENABLE_AAX in CMakeLists.txt), and shortcuts.

#define MyAppName "Aether Psychedelic Visualiser"
#define MyAppVersion "6.1.0"
#ifndef BuildDir
  #define BuildDir "..\build"
#endif
#define Artefacts BuildDir + "\AetherPsyche_artefacts\Release"

#if FileExists(Artefacts + "\AAX\Aether Psychedelic Visualiser.aaxplugin")
  #define AAXAvailable 1
#endif

[Setup]
AppId={{7D4E8A21-3B6F-4C9A-9E2D-5A1B8C6F0E47}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher=Aether
AppPublisherURL=
DefaultDirName={autopf}\Aether Psychedelic Visualiser
DefaultGroupName=Aether Psychedelic Visualiser
DisableProgramGroupPage=yes
LicenseFile=..\LICENSE.txt
; Freeware: no serial, no activation. Output below is the default filename.
OutputDir=Output
OutputBaseFilename=AetherPsyche-Setup
Compression=lzma2
SolidCompression=yes
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\Aether Psychedelic Visualiser.exe
WizardStyle=modern

[Types]
Name: "full"; Description: "Full installation"
Name: "compact"; Description: "Compact installation (plugin only)"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plugin — Ableton Live, FL Studio, Cubase, Reaper, Bitwig, Studio One"; Types: full compact custom
Name: "standalone"; Description: "Standalone app — run it fullscreen, pick your mic/loopback cable as input"; Types: full custom
#ifdef AAXAvailable
Name: "aax"; Description: "AAX plugin — Pro Tools (only installed if built; requires PACE-signed AAX for other machines)"; Types: full custom
#endif
Name: "shortcuts"; Description: "Desktop shortcut for the standalone app"; Types: full

[Files]
Source: "{#Artefacts}\VST3\Aether Psychedelic Visualiser.vst3"; DestDir: "{commonpf}\VST3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\Aether Psychedelic Visualiser.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
#ifdef AAXAvailable
Source: "{#Artefacts}\AAX\Aether Psychedelic Visualiser.aaxplugin"; DestDir: "{commonpf}\Avid\Audio\Plug-Ins"; Components: aax; Flags: ignoreversion recursesubdirs createallsubdirs
#endif

[Icons]
Name: "{group}\Aether Psychedelic Visualiser"; Filename: "{app}\Aether Psychedelic Visualiser.exe"; Components: standalone
Name: "{autodesktop}\Aether Psychedelic Visualiser"; Filename: "{app}\Aether Psychedelic Visualiser.exe"; Components: standalone shortcuts

[UninstallDelete]
; Plugin folders are removed by the normal uninstall file list.
