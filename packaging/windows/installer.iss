; The Windows installer, built by Inno Setup in the CI from the folder
; tools/package.sh made:
;   ISCC /DVersion=v0.1.0 /DSource=dist\ReSettlered2 /DOutput=dist installer.iss
; It installs for the current user without asking for administrator
; rights, in German or English after the Windows display language. Its
; pictures come from tools/logo.py and give it the launcher window's look:
; dark stone, a framed window, the gold logo. Uninstalling asks before it
; deletes the data folder (%APPDATA%\ReSettlered2), since that holds the
; saved games and the copy of the game. The launcher's updates run it
; silently over the installed program, which then starts again.
#if VER < EncodeVer(6, 7, 0)
  #error Inno Setup 6.7 or newer is needed: the background picture (WizardBackImageFile) came with it
#endif
#ifndef Version
  #define Version "dev"
#endif
#ifndef Source
  #define Source "..\..\dist\ReSettlered2"
#endif
#ifndef Output
  #define Output "..\..\dist"
#endif

[Setup]
AppId={{6A9D706A-DBBB-45C2-901D-C884DAD800DC}
AppName=ReSettlered II
AppVersion={#Version}
AppVerName=ReSettlered II {#Version}
AppPublisher=ReSettlered II
AppPublisherURL=https://github.com/fthomys/ReSettlered2
AppSupportURL=https://github.com/fthomys/ReSettlered2/issues
DefaultDirName={autopf}\ReSettlered2
DefaultGroupName=ReSettlered II
DisableProgramGroupPage=yes
; the welcome page says what the game needs; the summary before copying
; would only repeat the folder
DisableWelcomePage=no
DisableReadyPage=yes
; per user, with no question about it; /ALLUSERS still installs for everyone
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=commandline
ShowLanguageDialog=auto
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir={#Output}
OutputBaseFilename=ReSettlered2-{#Version}-windows-x86_64-setup
SetupIconFile=..\..\assets\icon.ico
UninstallDisplayIcon={app}\ReSettlered2.exe
Compression=lzma2
SolidCompression=yes
; dark like the launcher, whatever Windows is set to
WizardStyle=modern dark
WizardBackImageFile=..\..\assets\installer-back-*.png
WizardImageFile=..\..\assets\installer-side-*.png
WizardSmallImageFile=..\..\assets\installer-small-*.png
; behind the pictures, should Setup not draw the background through them
WizardImageBackColor=$14100e
WizardSmallImageBackColor=$211b1a

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"

[Messages]
en.WelcomeLabel2=This will install [name/ver] on your computer.%n%nWith ReSettlered II you play The Settlers II Gold Edition on current Windows, without DOSBox. The game is not included. You need your own copy: the German or English Gold Edition 1.51, or the GOG version. The first start asks for the folder the game is installed in.
de.WelcomeLabel2=Dieser Assistent installiert [name/ver] auf Ihrem Computer.%n%nMit ReSettlered II spielen Sie Die Siedler II Gold Edition unter aktuellem Windows, ohne DOSBox. Das Spiel ist nicht enthalten. Sie brauchen Ihre eigene Kopie: die deutsche oder englische Gold Edition 1.51 oder die GOG-Fassung. Beim ersten Start fragt ReSettlered II nach dem Ordner, in dem das Spiel installiert ist.
en.FinishedLabel=ReSettlered II is installed. Start it from the Start menu or the desktop.
de.FinishedLabel=ReSettlered II ist installiert. Sie starten es über das Startmenü oder den Desktop.

[CustomMessages]
en.DeleteData=Also delete ReSettlered II's data folder?%n%n%1%n%nIt holds your saved games, the settings and ReSettlered II's copy of the game. Keep it to play on after installing ReSettlered II again.
de.DeleteData=Auch den Datenordner von ReSettlered II löschen?%n%n%1%n%nEr enthält Ihre Spielstände, die Einstellungen und die Spielkopie von ReSettlered II. Behalten Sie ihn, um nach einer neuen Installation weiterzuspielen.

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#Source}\*"; DestDir: "{app}"; Flags: recursesubdirs createallsubdirs ignoreversion

[InstallDelete]
; files of an older version that this one no longer has; before the II
; the program and its shortcuts were called ReSettlered (the AppId stayed,
; so this installs over such a version)
Type: filesandordirs; Name: "{app}\tcc"
Type: files; Name: "{app}\ReSettlered.exe"
Type: files; Name: "{autoprograms}\ReSettlered.lnk"
Type: files; Name: "{autodesktop}\ReSettlered.lnk"

[Icons]
Name: "{autoprograms}\ReSettlered II"; Filename: "{app}\ReSettlered2.exe"
Name: "{autodesktop}\ReSettlered II"; Filename: "{app}\ReSettlered2.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\ReSettlered2.exe"; Description: "{cm:LaunchProgram,ReSettlered II}"; Flags: nowait postinstall skipifsilent
; the launcher's update runs this installer with /SILENT /RELAUNCH=1 and
; quits; the new version starts once it is in place (runtime/update.c).
; An update of an /ALLUSERS install asks for administrator rights again
; (the previous install's privileges), and without runasoriginaluser the
; program would then run with them; postinstall above implies the flag.
Filename: "{app}\ReSettlered2.exe"; Flags: nowait skipifnotsilent runasoriginaluser; Check: Relaunch

[Code]
function Relaunch: Boolean;
begin
  Result := ExpandConstant('{param:RELAUNCH|0}') = '1';
end;

// The data folder is SDL's preferences folder (runtime/userdata.c). A
// silent uninstall keeps it: nobody was asked.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  Data: String;
begin
  if CurUninstallStep <> usPostUninstall then
    Exit;
  Data := ExpandConstant('{userappdata}\ReSettlered2');
  if DirExists(Data) and not UninstallSilent and
     (MsgBox(FmtMessage(CustomMessage('DeleteData'), [Data]), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES) then
    DelTree(Data, True, True, True);
end;
