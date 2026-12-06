# Exercise the shipped application against a local structured contenteditable in Chrome.
$ErrorActionPreference = 'Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
public static class EditorDesktop {
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls, IntPtr title);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window);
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
    if ($window -eq [IntPtr]::Zero -and $readStartup) {
        Write-Host "Startup match: $((& $readStartup) -eq $expected) exists: $([bool](& $readStartup))"
    }
    if ($window -ne [IntPtr]::Zero) {
        Write-Host "Browser: $($browser.MainWindowTitle)"
        Write-Host "Foreground matches: $([EditorDesktop]::GetForegroundWindow() -eq $window) Layout: $([EditorDesktop]::GetKeyboardLayout($thread))"
        Add-Type -AssemblyName UIAutomationClient
        Add-Type -AssemblyName UIAutomationTypes
        $element = [Windows.Automation.AutomationElement]::FocusedElement
        foreach ($level in 0..5) {
            if (!$element) { break }
            $info = $element.Current
            Write-Host "UIA: $($info.ControlType.ProgrammaticName) enabled $($info.IsEnabled) password $($info.IsPassword) patterns $($element.GetSupportedPatterns().ProgrammaticName)"
            $pattern = $null
            if ($element.TryGetCurrentPattern([Windows.Automation.TextPattern]::Pattern, [ref]$pattern)) {
                $ranges = $pattern.GetSelection()
                Write-Host "Selections: $($ranges.Count)"
                if ($ranges.Count -eq 1) {
                    $r = $ranges[0]
                    $readOnly = $r.GetAttributeValue([Windows.Automation.TextPattern]::IsReadOnlyAttribute)
                    $units = [Windows.Automation.Text.TextUnit]::Character
                    $left = $r.Clone()
                    $moved = $left.MoveEndpointByUnit('Start', $units, -384)
                    $right = $r.Clone()
                    $after = $right.MoveEndpointByUnit('End', $units, 1)
                    $before = $left.GetText(513)
                    Write-Host "ReadOnly=$readOnly left=$moved length=$($before.Length) right=$after next=$([int][char]$right.GetText(1)[0]) suffixMatches=$($before.EndsWith("hg$([char]0x2019)vdrm"))"
                }
            }
            $element = [Windows.Automation.TreeWalker]::ControlViewWalker.GetParent($element)
        }
    }
    throw "Timed out waiting for $description"
}
$chrome = Join-Path $env:ProgramFiles 'Google/Chrome/Application/chrome.exe'
$profile = Join-Path ([IO.Path]::GetTempPath()) ('LayoutFix-chrome-' + [guid]::NewGuid())
$page = [uri]::new((Resolve-Path "$PSScriptRoot/browser_editor.html").Path).AbsoluteUri
if ([EditorDesktop]::FindWindow('LayoutFixTrayV3', [IntPtr]::Zero) -ne [IntPtr]::Zero) { throw 'Close the running copy of LayoutFix before this test.' }
$english = [EditorDesktop]::LoadKeyboardLayout('00000409', 128)
$arabic = [EditorDesktop]::LoadKeyboardLayout('00000401', 128)
if ($english -eq [IntPtr]::Zero -or $arabic -eq [IntPtr]::Zero) { throw 'Keyboard layouts unavailable' }
$window = [IntPtr]::Zero
$executable = (Resolve-Path "$PSScriptRoot/../LayoutFix.exe").Path
$utility = Start-Process $executable -PassThru
try {
    # Check the actual tray command only on a disposable GitHub-hosted desktop.
    if ($env:RUNNER_ENVIRONMENT -eq 'github-hosted') {
        $tray = Wait-For 'LayoutFix tray' {
            $handle = [EditorDesktop]::FindWindow('LayoutFixTrayV3', [IntPtr]::Zero)
            if ($handle -ne [IntPtr]::Zero) { $handle }
        }
        $runKey = 'HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run'
        $expected = '"' + $executable + '"'
        $readStartup = { [Microsoft.Win32.Registry]::GetValue($runKey, 'LayoutFix', $null) }
        if (& $readStartup) { throw 'Unexpected pre-existing LayoutFix startup setting' }
        if (![EditorDesktop]::PostMessage($tray, 0x111, [IntPtr]104, [IntPtr]::Zero)) { throw 'Tray command failed' }
        Wait-For 'the quoted startup command' { (& $readStartup) -eq $expected } | Out-Null
        if (![EditorDesktop]::PostMessage($tray, 0x111, [IntPtr]104, [IntPtr]::Zero)) { throw 'Tray command failed' }
        Wait-For 'removal of the startup command' { $null -eq (& $readStartup) } | Out-Null
        Write-Host 'PASS startup registration and removal'
    }
    Start-Process $chrome -ArgumentList "--user-data-dir=`"$profile`" --no-first-run --no-default-browser-check --app=`"$page`""
    $browser = Wait-For 'the local editor' {
        Get-Process chrome -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowTitle -like 'LayoutFix browser editor test*' } | Select-Object -First 1
    }
    $window = $browser.MainWindowHandle
    $shell = New-Object -ComObject WScript.Shell
    Wait-For 'the editor to receive focus' {
        if ([EditorDesktop]::GetForegroundWindow() -ne $window) {
            $null = $shell.AppActivate($browser.Id)
            $null = [EditorDesktop]::SetForegroundWindow($window)
        }
        [EditorDesktop]::GetForegroundWindow() -eq $window
    } | Out-Null
    $thread = [EditorDesktop]::GetWindowThreadProcessId($window, [IntPtr]::Zero)
    $null = [EditorDesktop]::PostMessage($window, 0x50, [IntPtr]::Zero, $english)
    $badge = Wait-For 'the correction badge next to the editor' {
        $h = [EditorDesktop]::FindWindow('LayoutFixBadgeV3', [IntPtr]::Zero)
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
    Write-Host 'PASS Chrome contenteditable: badge click, in-place correction, formatting, Arabic layout'
} finally {
    if ($window -ne [IntPtr]::Zero) { $null = [EditorDesktop]::PostMessage($window, 0x10, [IntPtr]::Zero, [IntPtr]::Zero) }
    if (!$utility.HasExited) { $utility.Kill(); $utility.WaitForExit() }
}
