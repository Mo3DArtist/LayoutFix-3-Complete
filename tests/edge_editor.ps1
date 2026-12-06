# Exercise the shipped application against a local structured contenteditable in Edge.
$ErrorActionPreference = 'Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class EditorDesktop {
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls, string title);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr window, IntPtr pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr LoadKeyboardLayout(string name, uint flags);
    [DllImport("user32.dll")] public static extern IntPtr GetKeyboardLayout(uint thread);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint message, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr window, out Rect rect);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] public static extern void mouse_event(uint flags, int x, int y, uint data, UIntPtr extra);
}
'@
function Wait-For($description, [scriptblock]$probe) {
    $timeout = [DateTime]::UtcNow.AddSeconds(20)
    do {
        $result = & $probe
        if ($result) { return $result }
        Start-Sleep -Milliseconds 120
    } while ([DateTime]::UtcNow -lt $timeout)
    throw "Timed out waiting for $description"
}
$edge = Join-Path ${env:ProgramFiles(x86)} 'Microsoft/Edge/Application/msedge.exe'
$profile = Join-Path ([IO.Path]::GetTempPath()) ('LayoutFix-edge-' + [guid]::NewGuid())
$page = [uri]::new((Resolve-Path "$PSScriptRoot/browser_editor.html").Path).AbsoluteUri
if ([EditorDesktop]::FindWindow('LayoutFixTrayV3', $null) -ne [IntPtr]::Zero) { throw 'Close the running copy of LayoutFix before this test.' }
$english = [EditorDesktop]::LoadKeyboardLayout('00000409', 128)
$arabic = [EditorDesktop]::LoadKeyboardLayout('00000401', 128)
if ($english -eq [IntPtr]::Zero -or $arabic -eq [IntPtr]::Zero) { throw 'Keyboard layouts unavailable' }
$window = [IntPtr]::Zero
$utility = Start-Process (Resolve-Path "$PSScriptRoot/../LayoutFix.exe").Path -PassThru
try {
    Start-Process $edge -ArgumentList "--user-data-dir=`"$profile`" --no-first-run --no-default-browser-check --app=`"$page`""
    $browser = Wait-For 'the local editor' {
        Get-Process msedge -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowTitle -like 'LayoutFix browser editor test*' } | Select-Object -First 1
    }
    $window = $browser.MainWindowHandle
    $shell = New-Object -ComObject WScript.Shell
    $null = $shell.AppActivate($browser.Id)
    Wait-For 'the editor to receive focus' { [EditorDesktop]::GetForegroundWindow() -eq $window } | Out-Null
    $thread = [EditorDesktop]::GetWindowThreadProcessId($window, [IntPtr]::Zero)
    $null = [EditorDesktop]::PostMessage($window, 0x50, [IntPtr]::Zero, $english)
    $badge = Wait-For 'the correction badge next to the editor' {
        $h = [EditorDesktop]::FindWindow('LayoutFixBadgeV3', $null)
        if ([EditorDesktop]::IsWindowVisible($h)) { $h }
    }
    $rect = New-Object EditorDesktop+Rect
    if (![EditorDesktop]::GetWindowRect($badge, [ref]$rect)) { throw 'Missing badge bounds' }
    $null = [EditorDesktop]::SetCursorPos([int](($rect.Left+$rect.Right)/2), [int](($rect.Top+$rect.Bottom)/2))
    [EditorDesktop]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero)
    [EditorDesktop]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero)
    Wait-For 'the corrected word and unchanged surrounding text and formatting' {
        $browser.Refresh()
        $browser.MainWindowTitle -like 'LayoutFix browser correction passed*'
    } | Out-Null
    Wait-For 'the Arabic keyboard layout' { [EditorDesktop]::GetKeyboardLayout($thread) -eq $arabic } | Out-Null
    Write-Host 'PASS Edge contenteditable: badge click, in-place correction, formatting, Arabic layout'
} finally {
    if ($window -ne [IntPtr]::Zero) { $null = [EditorDesktop]::PostMessage($window, 0x10, [IntPtr]::Zero, [IntPtr]::Zero) }
    if (!$utility.HasExited) { $utility.Kill(); $utility.WaitForExit() }
}
