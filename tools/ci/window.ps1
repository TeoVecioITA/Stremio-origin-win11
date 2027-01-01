# the window as Windows shows it: in a frame, maximized, full screen and back; what is clicked near the top; photographs of the
# whole screen to out\window-*.png, what Windows says of the window to out\window.txt
$ErrorActionPreference = 'Continue'
$root = (Get-Location).Path; $data = "$root\window-data"; New-Item -ItemType Directory -Force $data, "$root\out" | Out-Null
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type @'
using System; using System.Text; using System.Runtime.InteropServices;
public static class W {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int l, t, r, b; }
  [StructLayout(LayoutKind.Sequential)] public struct P { public int x, y; }
  [DllImport("user32")] public static extern bool SetProcessDPIAware();
  [DllImport("user32")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32")] public static extern bool GetClientRect(IntPtr h, out R r);
  [DllImport("user32")] public static extern bool ClientToScreen(IntPtr h, ref P p);
  [DllImport("user32")] public static extern int GetWindowLong(IntPtr h, int i);
  [DllImport("user32")] public static extern bool IsZoomed(IntPtr h);
  [DllImport("user32")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32")] public static extern IntPtr SendMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool p);
  public static string Say(IntPtr h) { R w, c; GetWindowRect(h, out w); GetClientRect(h, out c); P p = new P(); ClientToScreen(h, ref p); int s = GetWindowLong(h, -16);
    return string.Format("window {0},{1} {2}x{3}  page {4}x{5} at {6},{7}  title bar {8}  resizable {9}  maximized {10}  minimized {11}", w.l, w.t, w.r - w.l, w.b - w.t, c.r, c.b, p.x, p.y, (s & 0xC00000) == 0xC00000, (s & 0x40000) != 0, IsZoomed(h), IsIconic(h)); }
  /* what Windows finds at a point of the screen: 1 the page, 2 the title bar, 8 minimize, 9 maximize, 20 close, 12-14 the top edge */
  public static int Hit(IntPtr h, int x, int y) { return (int)SendMessage(h, 0x84, IntPtr.Zero, (IntPtr)((y << 16) | (x & 0xffff))); }
  [DllImport("user32")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32")] public static extern void mouse_event(uint f, int x, int y, uint d, IntPtr e);
  public static void To(int x, int y) { SetCursorPos(x, y); mouse_event(1, 0, 0, 0, IntPtr.Zero); System.Threading.Thread.Sleep(25); }
  [DllImport("user32")] public static extern bool SystemParametersInfo(uint a, uint b, IntPtr c, uint d);
  public static void F11(IntPtr h) { PostMessage(h, 0x100, (IntPtr)0x7A, (IntPtr)0x00570001); System.Threading.Thread.Sleep(60); PostMessage(h, 0x101, (IntPtr)0x7A, unchecked((IntPtr)(long)0xC0570001)); }
  public static void Click(IntPtr h, int x, int y) { IntPtr l = (IntPtr)((y << 16) | x); PostMessage(h, 0x200, IntPtr.Zero, l); System.Threading.Thread.Sleep(150); PostMessage(h, 0x201, (IntPtr)1, l); System.Threading.Thread.Sleep(80); PostMessage(h, 0x202, IntPtr.Zero, l); }
}
'@
[W]::SetProcessDPIAware() | Out-Null
function Note($s) { $s | Tee-Object -Append "$root\out\window.txt" }
function Photo($name) { Start-Sleep -Milliseconds 1500; Note "${name}: $([W]::Say($h))"
  try { $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object System.Drawing.Bitmap $b.Width, $b.Height; $g = [System.Drawing.Graphics]::FromImage($i); $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size); $i.Save("$root\out\window-$name.png"); $g.Dispose(); $i.Dispose() } catch { Note "${name}: no photograph ($_)" } }
function Open($vars) { foreach ($k in $vars.Keys) { Set-Item "env:$k" $vars[$k] }; $env:LOCALAPPDATA = $data; $env:SB_SKIP_LOGIN = '1'; $env:SB_LANG = 'it'; $env:SB_SUPPORTCARD = '0'
  $script:p = Start-Process "$root\build\win\stremioorigin.exe" -PassThru -WorkingDirectory "$root\build\win" -RedirectStandardError "$root\out\window-$($vars.N).log" -RedirectStandardOutput "$root\out\window-o.txt"
  for ($t = 0; $t -lt 60 -and !$p.HasExited; $t++) { Start-Sleep 1; $p.Refresh(); if ($p.MainWindowHandle -ne 0) { break } }; $script:h = $p.MainWindowHandle; [W]::SetForegroundWindow($h) | Out-Null }
$lad = $env:LOCALAPPDATA
# as the person opens it: full screen, then F11
Open @{ N = 'a'; SB_OPEN = 'detail:movie:tt1375666' }; Start-Sleep 14; Photo 'full'
[W]::F11($h); Photo 'framed'
$r = New-Object W+R; [W]::GetWindowRect($h, [ref]$r) | Out-Null
Note "what is at the top right, by 10 from the edge: $((1..18 | % { [W]::Hit($h, $r.r - $_ * 10, $r.t + 16) }) -join ' ')"
$c = New-Object W+R; [W]::GetClientRect($h, [ref]$c) | Out-Null
foreach ($x in 1829, 1859, 1889) { [W]::Click($h, [int]($x * $c.r / 1920), [int](27 * $c.b / 1080)); Start-Sleep -Milliseconds 700; $p.Refresh(); Note "a click where a button was ($x): $(if ($p.HasExited) { 'THE APP CLOSED' } else { [W]::Say($h) })" }
Photo 'clicked'
[W]::PostMessage($h, 0x112, [IntPtr]0xF030, [IntPtr]::Zero) | Out-Null; Photo 'maximized'
[W]::F11($h); Photo 'full-again'; [W]::F11($h); Photo 'maximized-again'
[W]::PostMessage($h, 0x112, [IntPtr]0xF120, [IntPtr]::Zero) | Out-Null; Photo 'restored'
[W]::MoveWindow($h, 40, 30, 700, 700, $true) | Out-Null; Photo 'square'
# the corner dragged as a hand does, photographed before the button is let go: the page at the new size, nothing smeared
[W]::SystemParametersInfo(0x25, 1, [IntPtr]::Zero, 0) | Out-Null # (the window follows the hand, as on a PC: a server shows its outline)
[W]::MoveWindow($h, 40, 30, 640, 480, $true) | Out-Null; Start-Sleep 1; [W]::SetForegroundWindow($h) | Out-Null; [W]::GetWindowRect($h, [ref]$r) | Out-Null; $n = 1; while ($n -lt 12 -and [W]::Hit($h, $r.r - $n, $r.b - $n) -ne 17) { $n++ }; $x = $r.r - $n; $y = $r.b - $n
[W]::To($x, $y); Note "the corner held: $([W]::Hit($h, $x, $y)) (17 the corner)"; [W]::mouse_event(2, 0, 0, 0, [IntPtr]::Zero); for ($i = 1; $i -le 30; $i++) { [W]::To($x + $i * 9, $y + $i * 4) }; Photo 'dragging'
for ($i = 30; $i -ge 10; $i--) { [W]::To($x + $i * 9, $y + $i * 4) }; Photo 'dragging-back'; [W]::mouse_event(4, 0, 0, 0, [IntPtr]::Zero); Photo 'let-go'
[W]::PostMessage($h, 0x112, [IntPtr]0xF020, [IntPtr]::Zero) | Out-Null; Start-Sleep 2; Note "minimized: $([W]::Say($h))"
[W]::PostMessage($h, 0x112, [IntPtr]0xF120, [IntPtr]::Zero) | Out-Null; Start-Sleep 2; Note "back: $([W]::Say($h))"
[W]::PostMessage($h, 0x112, [IntPtr]0xF060, [IntPtr]::Zero) | Out-Null; $ended = $p.WaitForExit(15000); Note "the title bar's close: $(if ($ended) { "the app ended, code $($p.ExitCode)" } else { 'STILL OPEN' })"
if (!$ended) { Stop-Process -Id $p.Id -Force }
$env:LOCALAPPDATA = $lad
