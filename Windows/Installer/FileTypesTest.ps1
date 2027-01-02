# Windows/Installer/FileTypesTest.ps1
# Installs the suite's setup and UltraTexter's own, both built around stand-in
# programs, and opens files the way Explorer does: who starts, and whether
# Windows asks instead. What the registry holds is the lesser half of it -
# Windows drops a default as soon as a second program is offered for the type
# (UltraCanvasFileTypes.nsh), which no reading of the keys shows.
#
#   FileTypesTest.ps1 -Programs    writes the stand-ins (dist, app) to -Work
#   FileTypesTest.ps1              runs the test with -Work\suite.exe, texter.exe
#
# For a machine that is thrown away afterwards (.github/workflows/windows-setup.yml):
# it registers programs for the whole computer.
# Author: UltraCanvas Framework / ULTRA OS
param([switch]$Programs, [string]$Work = (Join-Path $env:RUNNER_TEMP 'setup-test'))
$ErrorActionPreference = 'Stop'
$log = Join-Path $Work 'started.txt'

if ($Programs) {
  New-Item -ItemType Directory -Force "$Work\dist", "$Work\app", "$Work\other" | Out-Null
  # Writes down what it was started as, and with which files.
  @"
using System; using System.IO;
static class StandIn { static void Main(string[] files) {
  File.AppendAllText(@"$log", System.Reflection.Assembly.GetExecutingAssembly().Location + "|" + string.Join("|", files) + "\n"); } }
"@ | Set-Content "$Work\standin.cs"
  # A double-click, and the program Windows names for a type.
  @'
using System; using System.Diagnostics; using System.Text; using System.Runtime.InteropServices;
[ComImport, Guid("F04061AC-1659-4a3f-A954-775AA57FC083"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IAssocHandler { [PreserveSig] int GetName([MarshalAs(UnmanagedType.LPWStr)] out string name); }
[ComImport, Guid("973810ae-9599-4b88-9e4d-6ee98c9552da"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
interface IEnumAssocHandlers { [PreserveSig] int Next(uint count, out IAssocHandler handler, out uint got); }
static class Shell {
  [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
  static extern int SHAssocEnumHandlers(string type, int filter, out IEnumAssocHandlers handlers);
  [DllImport("shlwapi.dll", CharSet = CharSet.Unicode)]
  static extern int AssocQueryStringW(int flags, int what, string type, string extra, StringBuilder text, ref int size);
  [STAThread] static void Main(string[] a) {
    if (a[0] == "offered") {   // the "Open with" menu
      IEnumAssocHandlers all; IAssocHandler one; uint got; string name;
      if (SHAssocEnumHandlers(a[1], 1, out all) != 0) return;
      while (all.Next(1, out one, out got) == 0 && got == 1) { one.GetName(out name); Console.WriteLine(name); }
      return;
    }
    if (a[0] == "open") { Process.Start(new ProcessStartInfo(a[1]) { UseShellExecute = true }); return; }
    int size = 1024; var text = new StringBuilder(size);
    Console.OutputEncoding = Encoding.UTF8;
    Console.WriteLine(AssocQueryStringW(0, 2, a[1], null, text, ref size) == 0 ? text.ToString() : "");
  }
}
'@ | Set-Content "$Work\shell.cs"
  $csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
  & $csc /nologo /target:winexe "/out:$Work\other\Other.exe" "$Work\standin.cs"
  & $csc /nologo "/out:$Work\shell.exe" "$Work\shell.cs"
  # The same by UltraFiler's rule: the framework's own header.
  @'
#include "UltraCanvasWindowsDefaultProgram.h"
#include <shellapi.h>
#include <objbase.h>
int wmain(int, wchar_t** a) {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  const std::wstring file = a[1];
  const std::wstring named = UltraCanvas::WindowsDefaultProgram::ClassBehindChooser(PathFindExtensionW(a[1]));
  SHELLEXECUTEINFOW info = {};
  info.cbSize = sizeof(info);
  info.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI | (named.empty() ? 0u : SEE_MASK_CLASSNAME);
  info.lpClass = named.empty() ? nullptr : named.c_str();
  info.lpVerb = L"open";
  info.lpFile = file.c_str();
  info.nShow = SW_SHOWNORMAL;
  return ShellExecuteExW(&info) ? 0 : 1;
}
'@ | Set-Content "$Work\filer.cpp"
  $include = Join-Path $PSScriptRoot '..\..\UltraCanvas\OS\MSWindows'
  g++ -std=c++20 -municode -static -o "$Work\filer.exe" "$Work\filer.cpp" "-I$include" -lshlwapi -lole32
  if ($LASTEXITCODE) { throw 'filer.exe was not built' }
  foreach ($name in 'Texter', 'UltraViewer', 'UltraOffice', 'UltraPaint', 'ArtCreator', 'UltraVideo', 'UltraCharMap', 'UltraFiler') {
    Copy-Item "$Work\other\Other.exe" "$Work\dist\$name.exe"
  }
  Copy-Item "$Work\other\Other.exe" "$Work\app\Texter.exe"
  return
}

$failures = 0
function Check([string]$what, [bool]$good, $seen = '') {
  if ($good) { "ok    $what" } else { "FAIL  $what   <- $seen"; $script:failures++ }
}
$suite = Join-Path $Work 'installed suite'
$own = Join-Path $Work 'installed Texter'
function Install([string]$setup, [string]$folder) {
  $p = Start-Process -FilePath (Join-Path $Work $setup) -ArgumentList "/S /D=$folder" -Wait -PassThru   # /D= unquoted, to the end of the line
  Check "$setup installs" ($p.ExitCode -eq 0) $p.ExitCode
}
function Uninstall([string]$folder) {
  $p = Start-Process -FilePath (Join-Path $folder 'Uninstall.exe') -ArgumentList "/S _?=$folder" -Wait -PassThru
  Check "uninstalled from $folder" ($p.ExitCode -eq 0) $p.ExitCode
}
# Opens a file of the type, as Explorer does or as UltraFiler does: the
# program that started, 'asks', or 'nothing'.
function Open([string]$type, [switch]$InFiler) {
  $file = Join-Path $Work "Ünï notes ไทย$type"
  Set-Content -LiteralPath $file 'x'
  Remove-Item $log -ErrorAction SilentlyContinue
  Get-Process OpenWith -ErrorAction SilentlyContinue | Stop-Process -Force
  # In a process of its own: where Windows asks, the call may not return.
  $opener = if ($InFiler) { Start-Process -FilePath "$Work\filer.exe" -ArgumentList "`"$file`"" -PassThru -WindowStyle Hidden }
            else { Start-Process -FilePath "$Work\shell.exe" -ArgumentList 'open', "`"$file`"" -PassThru -WindowStyle Hidden }
  $until = (Get-Date).AddSeconds(8)
  do { Start-Sleep -Milliseconds 200 } until ((Test-Path $log) -or (Get-Process OpenWith -ErrorAction SilentlyContinue) -or (Get-Date) -gt $until)
  Start-Sleep -Milliseconds 200
  $seen = if (Test-Path $log) { (Get-Content $log -Raw -Encoding utf8).Trim() } elseif (Get-Process OpenWith -ErrorAction SilentlyContinue) { 'asks' } else { 'nothing' }
  Get-Process OpenWith -ErrorAction SilentlyContinue | Stop-Process -Force
  if (-not $opener.HasExited) { Stop-Process -Id $opener.Id -Force -ErrorAction SilentlyContinue }
  if ($seen.EndsWith("|$file")) { $seen.Substring(0, $seen.Length - $file.Length - 1) } else { $seen }
}
function Check-Opens([string]$type, [string]$program, [string]$why) {
  $seen = Open $type
  Check "$type opens in $(Split-Path -Leaf $program): $why" ($seen -eq $program) $seen
  $seen = Open $type -InFiler
  Check "$type in UltraFiler too" ($seen -eq $program) $seen
}
# Chosen by the user: still opened by that program without a question, and
# ours is in the "Open with" menu.
function Check-Chosen([string]$type, [string]$program, [string]$before) {
  $now = & "$Work\shell.exe" program $type
  Check "$type stays with the program chosen for it" ($now -eq $before) "$now, not $before"
  Check "$type opens without a question" ((Open $type) -ne 'asks') 'asks'
  $offered = @(& "$Work\shell.exe" offered $type)
  Check "$type has $(Split-Path -Leaf $program) in Open with" ($offered -contains $program) ($offered -join ', ')
  Get-Process ([IO.Path]::GetFileNameWithoutExtension($before)) -ErrorAction SilentlyContinue | Stop-Process -Force
}
# Offered by another program as well, never chosen: Windows asks, and only
# UltraFiler goes by the default.
function Check-Asked([string]$type, [string]$program) {
  $seen = Open $type
  Check "$($type): Explorer opens it in ours or asks" ($seen -in $program, 'asks') $seen
  $seen = Open $type -InFiler
  Check "$type opens in $(Split-Path -Leaf $program) in UltraFiler" ($seen -eq $program) $seen
}

$classes = 'HKCU:\Software\Classes'
$everyone = 'HKLM:\Software\Classes'
$other = "$Work\other\Other.exe"
New-Item -Path "$everyone\UltraCanvasTest.Other\shell\open\command" -Force | Set-ItemProperty -Name '(default)' -Value "`"$other`" `"%1`""
foreach ($type in '.docx', '.qoi', '.mkd') {
  New-Item -Path "$everyone\$type\OpenWithProgids" -Force | New-ItemProperty -Name 'UltraCanvasTest.Other' -Value '' -Force | Out-Null
}
Set-ItemProperty -Path "$everyone\.docx" -Name '(default)' -Value 'UltraCanvasTest.Other'
New-Item -Path "$classes\.epub" -Force | Set-ItemProperty -Name '(default)' -Value 'UltraCanvasTest.Gone'
"Before: .md $(Open '.md'), .markdown $(Open '.markdown'), .mkd $(Open '.mkd'), .csv $(Open '.csv'), .json $(Open '.json')"
Check-Opens '.docx' $other 'its default before'
# A choice is guarded by a hash, so the test takes one the computer came with.
$text = & "$Work\shell.exe" program '.txt'
$textChosen = Test-Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.txt\UserChoice'
"Text files before: $text, chosen: $textChosen"

function Check-Suite([string]$after) {
  "--- $after"
  Check-Opens '.markdown' "$suite\Texter.exe" 'nothing opened it'
  Check-Opens '.ultravideo' "$suite\UltraVideo.exe" 'nothing opened it'
  Check-Opens '.exr' "$suite\UltraViewer.exe" 'the first of two of ours'
  Check-Opens '.epub' "$suite\UltraViewer.exe" 'the program that was its default is gone'
  Check-Opens '.docx' $other 'the default stays, and Windows does not ask'
  Check-Opens '.qoi' $other 'the only one offered stays, and Windows does not ask'
  if ($textChosen) { Check-Chosen '.txt' "$suite\Texter.exe" $text }
  $offered = @(& "$Work\shell.exe" offered '.docx')
  Check '.docx has no second program, which would make Windows ask' ($offered.Count -eq 1) ($offered -join ', ')
  Check-Asked '.md' "$suite\Texter.exe"
  Check-Asked '.mkd' "$suite\Texter.exe"
  "      .csv $(Open '.csv'), .json $(Open '.json')"
}
Install 'suite.exe' $suite
Check-Suite 'the suite installed'
Install 'suite.exe' $suite
Check-Suite 'installed again'
Install 'texter.exe' $own
Check-Opens '.markdown' "$own\Texter.exe" 'installed last'
Uninstall $own
Check-Suite "UltraTexter's own setup removed again"
Uninstall $suite
'--- uninstalled'
Check-Opens '.docx' $other 'its default'
Check-Opens '.qoi' $other 'the only one offered'
"      .md $(Open '.md'), .markdown $(Open '.markdown'), .mkd $(Open '.mkd')"
$left = @(Get-ChildItem $classes | Where-Object { $_.PSChildName -like 'UltraCanvas.*' } | ForEach-Object PSChildName)
Check 'no class of ours is left' ($left.Count -eq 0) ($left -join ', ')
Check 'nor the list of them' (-not (Test-Path 'HKCU:\Software\UltraCanvas\Capabilities'))
"failures: $failures"
if ($failures) { exit 1 }
