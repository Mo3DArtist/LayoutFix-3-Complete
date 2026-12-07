# Exercise the shipped application against a local structured contenteditable in Chrome.
$ErrorActionPreference = 'Stop'
Add-Type @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class EditorDesktop {
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls, IntPtr title);
    [DllImport("user32.dll", CharSet=CharSet.Unicode, EntryPoint="FindWindowW")] public static extern IntPtr FindDialog(string cls, string title);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetDlgItemText(IntPtr window, int id, StringBuilder text, int count);
    [DllImport("user32.dll")] public static extern uint IsDlgButtonChecked(IntPtr window, int id);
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
    throw "Timed out waiting for $description"
}
function Read-Control($dialog, $id) {
    $text = [Text.StringBuilder]::new(512)
    $null = [EditorDesktop]::GetDlgItemText($dialog, $id, $text, 512)
    $text.ToString()
}
function Open-About($tray, $title) {
    $null = [EditorDesktop]::PostMessage($tray, 0x111, [IntPtr]106, [IntPtr]::Zero)
    Wait-For $title {
        $h = [EditorDesktop]::FindDialog('#32770', $title)
        if ($h -ne [IntPtr]::Zero -and [EditorDesktop]::IsWindowVisible($h)) { $h }
    }
}
function Save-About($dialog, $name) {
    Add-Type -AssemblyName System.Drawing
    $bounds = New-Object EditorDesktop+Rect
    $null = [EditorDesktop]::SetForegroundWindow($dialog)
    Start-Sleep -Milliseconds 350
    if (![EditorDesktop]::GetWindowRect($dialog, [ref]$bounds)) { throw 'Missing About bounds' }
    $bitmap = [Drawing.Bitmap]::new($bounds.Right-$bounds.Left, $bounds.Bottom-$bounds.Top)
    $graphics = [Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.CopyFromScreen($bounds.Left, $bounds.Top, 0, 0, $bitmap.Size)
        $bitmap.Save((Join-Path (Get-Location) $name), [Drawing.Imaging.ImageFormat]::Png)
    } finally { $graphics.Dispose();$bitmap.Dispose() }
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
# Include spaces to test the stored Windows command line quoting.
if ($env:RUNNER_ENVIRONMENT -eq 'github-hosted') {
    $install = Join-Path ([IO.Path]::GetTempPath()) ('LayoutFix startup test ' + [guid]::NewGuid())
    New-Item -ItemType Directory $install | Out-Null
    Copy-Item $executable (Join-Path $install 'LayoutFix.exe')
    $executable = Join-Path $install 'LayoutFix.exe'
}
$utility = Start-Process $executable -PassThru
try {
    # Check the actual tray command only on a disposable GitHub-hosted desktop.
    if ($env:RUNNER_ENVIRONMENT -eq 'github-hosted') {
        $tray = Wait-For 'LayoutFix tray' {
            $handle = [EditorDesktop]::FindWindow('LayoutFixTrayV3', [IntPtr]::Zero)
            if ($handle -ne [IntPtr]::Zero) { $handle }
        }
        $runKey = 'HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run'
        $expected = '"' + $executable + '" --startup'
        $readStartup = { [Microsoft.Win32.Registry]::GetValue($runKey, 'LayoutFix', $null) }
        if (& $readStartup) { throw 'Unexpected pre-existing LayoutFix startup setting' }
        if (![EditorDesktop]::PostMessage($tray, 0x111, [IntPtr]104, [IntPtr]::Zero)) { throw 'Tray command failed' }
        Wait-For 'the quoted startup command' { (& $readStartup) -eq $expected } | Out-Null
        # Relaunch the exact persisted command with the working directory used
        # by Windows, then run the browser correction test using this instance.
        $null = [EditorDesktop]::PostMessage($tray, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
        if (!$utility.WaitForExit(5000)) { throw 'Startup test instance did not close' }
        $command = & $readStartup
        if ($command -ne $expected) { throw 'Startup setting did not persist after exit' }
        $launch = New-Object System.Diagnostics.ProcessStartInfo
        $launch.FileName = $command.Substring(1, $command.LastIndexOf('"') - 1)
        $launch.Arguments = $command.Substring($command.LastIndexOf('"') + 1).Trim()
        $launch.WorkingDirectory = "$env:WINDIR\System32"
        $launch.UseShellExecute = $false
        $utility = [Diagnostics.Process]::Start($launch)
        $tray = Wait-For 'the background startup instance' {
            $handle = [EditorDesktop]::FindWindow('LayoutFixTrayV3', [IntPtr]::Zero)
            if ($handle -ne [IntPtr]::Zero) { $handle }
        }
        if ([EditorDesktop]::IsWindowVisible($tray)) { throw 'Startup opened a foreground window' }
        $duplicate = [Diagnostics.Process]::Start($launch)
        if (!$duplicate.WaitForExit(5000) -or $duplicate.ExitCode -ne 0) {
            throw 'Duplicate startup instance did not exit successfully'
        }
        if ($utility.HasExited) { throw 'The original startup process exited' }
        Write-Host 'PASS persisted startup launch, path with spaces, background window and single instance'
        if (![EditorDesktop]::PostMessage($tray, 0x111, [IntPtr]104, [IntPtr]::Zero)) { throw 'Tray command failed' }
        Wait-For 'removal of the startup command' { $null -eq (& $readStartup) } | Out-Null
        $languageKey = 'HKEY_CURRENT_USER\Software\LayoutFix'
        $null = [EditorDesktop]::PostMessage($tray, 0x111, [IntPtr]108, [IntPtr]::Zero)
        Wait-For 'saved English preference' { [Microsoft.Win32.Registry]::GetValue($languageKey, 'Language', $null) -eq 'en' } | Out-Null
        $null = [EditorDesktop]::PostMessage($tray, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)
        if (!$utility.WaitForExit(5000)) { throw 'Settings test instance did not close' }
        # A normal manual launch must preserve disabled startup and the UI language.
        $utility = Start-Process $executable -PassThru
        $tray = Wait-For 'restarted settings instance' {
            $h = [EditorDesktop]::FindWindow('LayoutFixTrayV3', [IntPtr]::Zero)
            if ($h -ne [IntPtr]::Zero) { $h }
        }
        if (& $readStartup) { throw 'Manual launch re-enabled disabled startup' }
        $about = Open-About $tray 'About LayoutFix'
        if ((Read-Control $about 202) -ne 'Wrong keyboard? One click. Keep typing.') { throw 'English About was not loaded after restart' }
        if ((Read-Control $about 205) -ne 'Mohamed Fathi') { throw 'Developer name missing' }
        if ((Read-Control $about 208) -ne 'ArtStation' -or (Read-Control $about 209) -ne 'GitHub') { throw 'Developer links missing' }
        if ([EditorDesktop]::IsDlgButtonChecked($about, 211) -ne 0) { throw 'Startup should be unchecked' }
        $check = [EditorDesktop]::GetDlgItem($about, 211)
        $null = [EditorDesktop]::PostMessage($check, 0xF5, [IntPtr]::Zero, [IntPtr]::Zero)
        Wait-For 'About startup enable' { ((& $readStartup) -eq $expected) -and ([EditorDesktop]::IsDlgButtonChecked($about, 211) -eq 1) } | Out-Null
        $null = [EditorDesktop]::PostMessage($check, 0xF5, [IntPtr]::Zero, [IntPtr]::Zero)
        Wait-For 'About startup disable' { ($null -eq (& $readStartup)) -and ([EditorDesktop]::IsDlgButtonChecked($about, 211) -eq 0) } | Out-Null
        Save-About $about 'about-en.png'
        $null = [EditorDesktop]::PostMessage($about, 0x111, [IntPtr]1, [IntPtr]::Zero)
        Wait-For 'closed English About' { ![EditorDesktop]::IsWindowVisible($about) } | Out-Null
        $null = [EditorDesktop]::PostMessage($tray, 0x111, [IntPtr]107, [IntPtr]::Zero)
        Wait-For 'saved Arabic preference' { [Microsoft.Win32.Registry]::GetValue($languageKey, 'Language', $null) -eq 'ar' } | Out-Null
        $about = Open-About $tray 'عن LayoutFix'
        if ((Read-Control $about 211) -ne 'التشغيل مع ويندوز') { throw 'Arabic startup label missing' }
        if ((Read-Control $about 202) -ne 'غلطة كيبورد؟ ضغطة وتكمل كلامك.') { throw 'Arabic About missing' }
        Save-About $about 'about-ar.png'
        $null = [EditorDesktop]::PostMessage($about, 0x111, [IntPtr]1, [IntPtr]::Zero)
        Wait-For 'closed Arabic About' { ![EditorDesktop]::IsWindowVisible($about) } | Out-Null
        Write-Host 'PASS startup registration/removal, disabled startup after relaunch, saved language, bilingual About and its startup checkbox' 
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
            # After a modal About dialog, Windows can reject programmatic focus.
            # Activate the browser as a user would, without moving its text caret.
            $activationBounds = New-Object EditorDesktop+Rect
            if ([EditorDesktop]::GetWindowRect($window, [ref]$activationBounds)) {
                $null = [EditorDesktop]::SetCursorPos([int](($activationBounds.Left+$activationBounds.Right)/2), $activationBounds.Top+16)
                [EditorDesktop]::mouse_event(2, 0, 0, 0, [UIntPtr]::Zero)
                [EditorDesktop]::mouse_event(4, 0, 0, 0, [UIntPtr]::Zero)
            }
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
    if ([EditorDesktop]::GetForegroundWindow() -ne $window) { throw 'Browser lost focus before click' }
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
    if (!$utility.HasExited) {
        $tray = [EditorDesktop]::FindWindow('LayoutFixTrayV3', [IntPtr]::Zero)
        if ($tray -ne [IntPtr]::Zero) { $null = [EditorDesktop]::PostMessage($tray, 0x10, [IntPtr]::Zero, [IntPtr]::Zero) }
        if (!$utility.WaitForExit(5000)) { $utility.Kill() }
    }
}
