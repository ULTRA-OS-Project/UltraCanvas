# How Windows chooses between a type's default and the programs offered for it.
$ErrorActionPreference = 'Stop'
$work = Join-Path $env:RUNNER_TEMP 'probe'; New-Item -ItemType Directory -Force $work | Out-Null
$csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
@'
using System; using System.IO;
static class Stub { static void Main(string[] a) {
  string me = System.Reflection.Assembly.GetExecutingAssembly().Location;
  File.AppendAllText(Path.Combine(Path.GetDirectoryName(me), "started.txt"), Path.GetFileName(me) + " "); } }
'@ | Set-Content "$work\stub.cs"
@'
using System; using System.Text; using System.Runtime.InteropServices;
[ComImport, Guid("F04061AC-1659-4a3f-A954-775AA57FC083"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAssocHandler { [PreserveSig] int GetName([MarshalAs(UnmanagedType.LPWStr)] out string n); }
[ComImport, Guid("973810ae-9599-4b88-9e4d-6ee98c9552da"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IEnumAssocHandlers { [PreserveSig] int Next(uint n, out IAssocHandler h, out uint got); }
static class Ask {
  [DllImport("shell32.dll", CharSet = CharSet.Unicode)] static extern int SHAssocEnumHandlers(string x, int filter, out IEnumAssocHandlers e);
  static string Offered(string x) { IEnumAssocHandlers e; IAssocHandler h; uint got; string all = "";
    if (SHAssocEnumHandlers(x, 1, out e) != 0) return "-";
    while (e.Next(1, out h, out got) == 0 && got == 1) { string n; h.GetName(out n); all += (all == "" ? "" : ",") + System.IO.Path.GetFileName(n); } return all; }
  [DllImport("shlwapi.dll", CharSet = CharSet.Unicode)] static extern int AssocQueryStringW(int f, int w, string a, string e, StringBuilder t, ref int n);
  [DllImport("shell32.dll")] static extern void SHChangeNotify(int e, int f, IntPtr a, IntPtr b);
  static string Q(int w, string x) { int n = 1024; var t = new StringBuilder(n); int h = AssocQueryStringW(0, w, x, null, t, ref n); return h == 0 ? t.ToString() : "0x" + h.ToString("x"); }
  [STAThread] static void Main(string[] a) { if (a[0] == "notify") { SHChangeNotify(0x08000000, 0x1000, IntPtr.Zero, IntPtr.Zero); return; }
    if (a[0] == "open") { System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(a[1]) { UseShellExecute = true }); return; }
    Console.Write("progid=" + Q(20, a[0]) + " exe=" + System.IO.Path.GetFileName(Q(2, a[0])) + " offered=" + Offered(a[0])); } }
'@ | Set-Content "$work\ask.cs"
& $csc /nologo /target:winexe "/out:$work\Ours.exe" "$work\stub.cs"
Copy-Item "$work\Ours.exe" "$work\Ours2.exe"; Copy-Item "$work\Ours.exe" "$work\Other.exe"
& $csc /nologo "/out:$work\ask.exe" "$work\ask.cs"
function Add-Class($hive, $name, $exe, [switch]$ignored) {
  New-Item -Path "${hive}:\Software\Classes\$name\shell\open\command" -Force | Set-ItemProperty -Name '(default)' -Value "`"$work\$exe`" `"%1`""
  if ($ignored) { reg add "$hive\Software\Classes\$name" /v AllowSilentDefaultTakeOver /t REG_NONE /f | Out-Null }
}
function Set-Default($hive, $type, $name) { reg add "$hive\Software\Classes\$type" /ve /d $name /f | Out-Null }
function Add-Offer($hive, $type, $name) { reg add "$hive\Software\Classes\$type\OpenWithProgids" /v $name /t REG_SZ /f | Out-Null }
function Show($what, $type) {
  & "$work\ask.exe" notify; Start-Sleep -Milliseconds 700
  $answer = & "$work\ask.exe" $type
  $file = "$work\file$type"; Set-Content $file 'x'; Remove-Item "$work\started.txt" -ErrorAction SilentlyContinue
  Get-Process OpenWith -ErrorAction SilentlyContinue | Stop-Process -Force
  # In a process of its own: where Windows asks, the call may not return.
  $opener = Start-Process -FilePath "$work\ask.exe" -ArgumentList 'open', $file -PassThru -WindowStyle Hidden
  $until = (Get-Date).AddSeconds(4); do { Start-Sleep -Milliseconds 200 } until ((Test-Path "$work\started.txt") -or (Get-Process OpenWith -ErrorAction SilentlyContinue) -or (Get-Date) -gt $until)
  $started = if (Test-Path "$work\started.txt") { Get-Content "$work\started.txt" -Raw } else { 'nothing' }
  $asks = [bool](Get-Process OpenWith -ErrorAction SilentlyContinue)
  "{0,-78} {1,-70} opened by {2} asks={3}" -f $what, $answer, $started.Trim(), $asks
  Get-Process OpenWith -ErrorAction SilentlyContinue | Stop-Process -Force
  if (-not $opener.HasExited) { Stop-Process -Id $opener.Id -Force -ErrorAction SilentlyContinue }
}
[Environment]::OSVersion.VersionString
Add-Class HKCU P.Ours Ours.exe; Add-Class HKCU P.Ours2 Ours2.exe; Add-Class HKCU P.OursIgnored Ours.exe -ignored; Add-Class HKCU P.Ours2Ignored Ours2.exe -ignored
Add-Class HKLM P.Other Other.exe; Add-Class HKCU P.OtherMine Other.exe
Set-Default HKLM .zph P.Other
New-Item -Path 'HKCU:\Software\Classes\Applications\Ours.exe\shell\open\command' -Force | Set-ItemProperty -Name '(default)' -Value "`"$work\Ours.exe`" `"%1`""
reg add 'HKCU\Software\Classes\Applications\Ours.exe\SupportedTypes' /v .zph /t REG_SZ /f | Out-Null; Show 'h default other (HKLM), ours by SupportedTypes' .zph
Set-Default HKLM .zpi P.Other
reg add 'HKCU\Software\Probe\Capabilities\FileAssociations' /v .zpi /d P.Ours /f | Out-Null; reg add 'HKCU\Software\Probe\Capabilities' /v ApplicationName /d Probe /f | Out-Null
reg add 'HKCU\Software\RegisteredApplications' /v Probe /d 'Software\Probe\Capabilities' /f | Out-Null; Show 'i default other (HKLM), ours by Capabilities' .zpi
Add-Offer HKLM .zpj P.Other; Show 'j0 other offered (HKLM)' .zpj
Set-Default HKCU .zpj P.Ours; Add-Offer HKCU .zpj P.Ours; Show 'j1 ... then default ours, ours offered' .zpj
Add-Offer HKLM .zpk P.Other; Set-Default HKCU .zpk P.Ours; Show 'k default ours not offered, other offered (HKLM)' .zpk
Add-Offer HKLM .zpl P.Other; Set-Default HKCU .zpl P.Ours; Add-Offer HKCU .zpl P.Ours
$toasts = 'HKCU\Software\Microsoft\Windows\CurrentVersion\ApplicationAssociationToasts'
reg add $toasts /v P.Ours_.zpl /t REG_DWORD /d 0 /f | Out-Null; reg add $toasts /v P.Other_.zpl /t REG_DWORD /d 0 /f | Out-Null; Show 'l as j, both already announced (toasts)' .zpl
Set-Default HKCU .zpm P.OtherMine; Add-Offer HKCU .zpm P.Ours; Show 'm default other (HKCU), ours offered' .zpm
Set-Default HKCU .zpn P.Ours; Add-Offer HKCU .zpn P.Ours; Add-Offer HKCU .zpn P.Ours2; Show 'n default ours, two of ours offered' .zpn
Set-Default HKCU .zpo P.Ours; Add-Offer HKCU .zpo P.Ours; Add-Offer HKCU .zpo P.Ours2Ignored; Show 'o default ours, second of ours offered, to be ignored' .zpo
Add-Offer HKCU .zpp P.Ours; Show 'p ours offered alone' .zpp
Add-Offer HKCU .zpq P.OursIgnored; Show 'q ours offered alone, to be ignored' .zpq
Set-Default HKCU .zpr P.OursIgnored; Add-Offer HKCU .zpr P.OursIgnored; Show 'r default ours, to be ignored' .zpr
Add-Offer HKLM .zps P.Other; Add-Offer HKCU .zps P.OursIgnored; Show 's other offered (HKLM), ours offered, to be ignored' .zps
Set-Default HKLM .zpt P.Other; reg add 'HKCU\Software\Classes\.zpt\OpenWithList\Ours.exe' /f | Out-Null; Show 't default other (HKLM), ours by OpenWithList' .zpt
Set-Default HKLM .zpu P.Other; Set-Default HKCU .zpu P.Ours; Show 'u default other (HKLM), default ours (HKCU)' .zpu
Add-Class HKLM P.Other2 Other.exe
function Support($exe, $type) { New-Item -Path "HKCU:\Software\Classes\Applications\$exe\shell\open\command" -Force | Set-ItemProperty -Name '(default)' -Value "`"$work\$exe`" `"%1`""; reg add "HKCU\Software\Classes\Applications\$exe\SupportedTypes" /v $type /t REG_SZ /f | Out-Null }
Add-Offer HKLM .zqa P.Other; Support Ours.exe .zqa; Show 'qa other offered (HKLM), ours by SupportedTypes' .zqa
Add-Offer HKLM .zqb P.Other; Set-Default HKCU .zqb P.Ours; Support Ours.exe .zqb; Show 'qb other offered (HKLM), default ours, SupportedTypes' .zqb
Set-Default HKCU .zqc P.Ours; Add-Offer HKCU .zqc P.Ours; Support Ours.exe .zqc; Support Ours2.exe .zqc; Show 'qc default and offered ours, ours2 by SupportedTypes' .zqc
Add-Offer HKLM .zqd P.Other; Add-Offer HKLM .zqd P.Other2; Show 'qd two classes of one other program offered' .zqd
Support Ours.exe .zqe; Show 'qe only ours by SupportedTypes' .zqe
'--- types of this computer'
foreach ($type in '.md', '.markdown', '.json', '.c', '.cpp', '.py', '.yaml', '.toml', '.log', '.txt', '.csv', '.docx', '.png', '.svg', '.webp', '.pdf', '.mp4', '.mkv', '.ttf', '.epub', '.html') {
  $lm = Get-Item "HKLM:\Software\Classes\$type" -ErrorAction SilentlyContinue; $cu = Get-Item "HKCU:\Software\Classes\$type" -ErrorAction SilentlyContinue
  $offers = @(foreach ($k in $lm, $cu) { if ($k) { $o = $k.OpenSubKey('OpenWithProgids'); if ($o) { $o.GetValueNames() } } }) -join ','
  $ext = @(Get-ChildItem "HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\$type" -ErrorAction SilentlyContinue | ForEach-Object PSChildName) -join ','
  "{0,-10} {1,-100} LM='{2}' CU='{3}' kind='{4}' offers='{5}' FileExts='{6}'" -f $type, (& "$work\ask.exe" $type), $(if ($lm) { $lm.GetValue('') }), $(if ($cu) { $cu.GetValue('') }), $(if ($lm) { $lm.GetValue('PerceivedType') }), $offers, $ext
}
