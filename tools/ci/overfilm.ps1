# the page over a film shown in a window of its own (vo=gpu-next): photographs of the whole screen (out\over-*.png) with the
# controls, the menus and the mouse; what follows when gpu-next fails (a film with sound: D3D11, Vulkan, then libmpv).
$ErrorActionPreference = 'Continue'
$root = (Get-Location).Path; $data = "$root\over-data"; New-Item -ItemType Directory -Force $data, "$root\out" | Out-Null
pwsh tools/ci/films.ps1
if (!(Test-Path "$root\look-film\film.mkv")) { 'no film' | Tee-Object "$root\out\over.txt"; exit 0 }
Copy-Item "$root\out\prova-hdr10.mkv" "$root\look-film\hdr10.mkv" -ErrorAction SilentlyContinue
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class O {
  [StructLayout(LayoutKind.Sequential)] public struct P { public int x, y; }
  [StructLayout(LayoutKind.Sequential)] public struct R { public int l, t, r, b; }
  [DllImport("user32")] public static extern bool SetProcessDPIAware();
  [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32")] public static extern bool ClientToScreen(IntPtr h, ref P p);
  [DllImport("user32")] public static extern bool GetClientRect(IntPtr h, out R r);
  [DllImport("user32")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool p);
  [DllImport("user32")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32")] public static extern void mouse_event(uint f, uint x, uint y, uint d, IntPtr e);
  public static void Key(IntPtr h, int vk, int scan, bool ext) { long l = 1 | ((long)scan << 16) | (ext ? 1L << 24 : 0); PostMessage(h, 0x100, (IntPtr)vk, (IntPtr)l); System.Threading.Thread.Sleep(70); PostMessage(h, 0x101, (IntPtr)vk, (IntPtr)(l | 0xC0000000L)); }
  /* the real mouse, at a point of the page (of 1920 x 1080) */
  public static void Mouse(IntPtr h, double px, double py, bool click) { R c; GetClientRect(h, out c); P p = new P(); ClientToScreen(h, ref p); double s = Math.Min(c.r / 1920.0, c.b / 1080.0); int x = p.x + (int)((c.r - 1920 * s) / 2 + px * s), y = p.y + (int)((c.b - 1080 * s) / 2 + py * s);
    SetCursorPos(x - 9, y - 9); System.Threading.Thread.Sleep(60); SetCursorPos(x, y); mouse_event(1, 1, 0, 0, IntPtr.Zero); System.Threading.Thread.Sleep(200); if (click) { mouse_event(2, 0, 0, 0, IntPtr.Zero); System.Threading.Thread.Sleep(80); mouse_event(4, 0, 0, 0, IntPtr.Zero); } }
}
'@
[O]::SetProcessDPIAware() | Out-Null
function Note($s) { $s | Tee-Object -Append "$root\out\over.txt" }
function Send { if (!$env:GH_PUSH) { return }; try { $t = "$root\over-send"; Remove-Item -Recurse -Force $t -ErrorAction SilentlyContinue; New-Item -ItemType Directory $t | Out-Null; Copy-Item "$root\out\over*" $t
  git -C $t init -q; git -C $t checkout -q -b ci-film; git -C $t add -A; git -C $t -c user.name=ci -c user.email=ci@users.noreply.github.com commit -qm "run $env:GITHUB_RUN_ID of $env:GITHUB_SHA (so far)"; git -C $t push -qf $env:GH_PUSH ci-film } catch { Note "not sent: $_" } }
function Photo($n, $ms = 900) { Start-Sleep -Milliseconds $ms; if ($p.HasExited) { Note "${n}: THE APP ENDED, code $($p.ExitCode)"; return }
  try { $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object System.Drawing.Bitmap $b.Width, $b.Height; $g = [System.Drawing.Graphics]::FromImage($i); $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size); $i.Save("$root\out\over-$n.png"); $g.Dispose(); $i.Dispose() } catch { Note "${n}: no photograph ($_)" } }
function Log { if (Test-Path $script:lg) { $f = [IO.File]::Open($script:lg, 'Open', 'Read', 'ReadWrite'); $r = New-Object IO.StreamReader $f; $t = $r.ReadToEnd(); $r.Dispose(); $t } else { '' } }
function Wait($re, $s = 60) { for ($t = 0; $t -lt $s * 4; $t++) { if ((Log) -match $re) { return $true }; if ($p.HasExited) { break }; Start-Sleep -Milliseconds 250 }; Note "not in the log after ${s} s: $re"; $false }
function Open($n, $vars) { $script:lg = "$root\out\over-$n.log"; $env:LOCALAPPDATA = $data
  $e = @{ SB_SKIP_LOGIN = '1'; SB_LANG = 'it'; SB_SUPPORTCARD = '0'; SB_PLAY_TITLE = 'Prova 1080p'; SB_RENDER_MODE = 'gpu-next' }; foreach ($k in $vars.Keys) { $e[$k] = $vars[$k] }
  foreach ($k in $e.Keys) { Set-Item "env:$k" $e[$k] }
  $script:p = Start-Process "$root\build\win\stremioorigin.exe" -PassThru -WorkingDirectory "$root\build\win" -RedirectStandardError $lg -RedirectStandardOutput "$root\out\over-o.txt"
  try { $p.PriorityClass = 'Idle'; $p.ProcessorAffinity = 3 } catch { } # (the picture is drawn by the processor there: some of it left to the machine)
  foreach ($k in $e.Keys) { Remove-Item "env:$k" -ErrorAction SilentlyContinue }; $env:LOCALAPPDATA = $lad
  for ($t = 0; $t -lt 60 -and !$p.HasExited; $t++) { Start-Sleep 1; $p.Refresh(); if ($p.MainWindowHandle -ne 0) { break } }; $script:h = $p.MainWindowHandle; [O]::SetForegroundWindow($h) | Out-Null }
function Shut($n) { if ($p.HasExited) { Note "${n}: THE APP ENDED BY ITSELF, code $($p.ExitCode)"; return }; [O]::PostMessage($h, 0x112, [IntPtr]0xF060, [IntPtr]::Zero) | Out-Null; $ok = $p.WaitForExit(15000); Note "${n}: $(if ($ok) { "closed, code $($p.ExitCode)" } else { 'STILL OPEN' })"; if (!$ok) { Stop-Process -Id $p.Id -Force; Start-Sleep 1 } }
$lad = $env:LOCALAPPDATA; $u = 'http://127.0.0.1:8765'
$srv = Start-Process python -ArgumentList "-I", "$root\tools\ci\serve.py", "$root\look-film", '8765' -PassThru -WindowStyle Hidden
try {
  Open 'first' @{ SB_PLAY = "$u/film.mkv"; SB_PAGE_FAIL = '1' } # (the guide of a first start, out of the way)
  Wait 'trying libmpv' | Out-Null; Photo 'first' 6000; Shut 'first'
  Open 'broken' @{ SB_PLAY = "$u/film.mkv"; SB_VO_BREAK = 'd3d11,vulkan' }
  Note "gpu-next broken: the last renderer: $(Wait 'trying libmpv')"; Start-Sleep 8; [O]::Key($h, 0x28, 0x50, $true); Photo 'broken'; Shut 'broken'
  Open 'nopage' @{ SB_PLAY = "$u/film.mkv"; SB_PAGE_FAIL = '1' }
  Note "no surface over the film: the other renderer: $(Wait 'trying libmpv')"; Start-Sleep 8; [O]::Key($h, 0x28, 0x50, $true); Photo 'nopage'; Shut 'nopage'
  Send # (what follows has hung the whole machine: no graphics card there)

  Open 'film' @{ SB_PLAY = "$u/film.mkv" }
  Note "film: the page's own surface: $(Wait '\[page\] drawn over')"; Start-Sleep 8
  Photo 'playing'; Send
  [O]::Key($h, 0x28, 0x50, $true); Photo 'controls'
  [O]::Mouse($h, 960, 500, $false); Photo 'mouse' 500
  [O]::Mouse($h, 960, 500, $true); Photo 'clicked' 1200
  [O]::Mouse($h, 960, 500, $true); Start-Sleep 1; [O]::Mouse($h, 1137, 978, $true); Photo 'menu' 1500
  [O]::Key($h, 0x1B, 1, $false); Start-Sleep 1
  [O]::Key($h, 0x7A, 0x57, $false); Start-Sleep 2; [O]::MoveWindow($h, 30, 20, 760, 700, $true) | Out-Null; Start-Sleep 1; [O]::Key($h, 0x28, 0x50, $true); Photo 'square' 1500
  for ($i = 0; $i -lt 2; $i++) { [O]::Key($h, 0x1B, 1, $false); Start-Sleep -Milliseconds 800 }; Photo 'left' 2500
  Shut 'film'

  Open 'hdr10' @{ SB_PLAY = "$u/hdr10.mkv" }; Wait '\[page\] drawn over' | Out-Null
  for ($i = 1; $i -le 6; $i++) { Photo "hdr10-$i" 800 }; Shut 'hdr10 (closed while it plays)'
} finally { Stop-Process -Id $srv.Id -Force -ErrorAction SilentlyContinue; $env:LOCALAPPDATA = $lad }
