param($group)
$root = (Get-Location).Path; $data = "$root\data"; $st = "$data\StremioOrigin\state.json"; $sl = $root -replace '\\', '/'; $app = "$root\app"
New-Item -ItemType Directory -Force "$root\out", "$data\StremioOrigin" | Out-Null
try { Set-DisplayResolution -Width 1920 -Height 1080 -Force } catch { "display: $_" }; Start-Sleep 2
Add-Content "$env:windir\System32\drivers\etc\hosts" "`n127.0.0.1 api.strem.io`n127.0.0.1 link.stremio.com" # a made-up account: Stremio's server is never asked
Copy-Item f/hdr.txt "$root\out\films-hdr.txt" -ErrorAction SilentlyContinue; python kit/seed.py "$root\seed.json" "$root\ids.json" 8765; $ids = Get-Content ids.json | ConvertFrom-Json
if ($group -eq 'hdr') { $env:SOURCE = 'hdr' }; Start-Process python -ArgumentList "$root\kit\serve.py", "$root\f", '8765' -WindowStyle Hidden
Add-Type -AssemblyName System.Drawing, System.Windows.Forms
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class K { [DllImport("user32")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l); [DllImport("user32")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int t, bool p); [DllImport("user32")] public static extern bool SetProcessDPIAware(); [DllImport("user32")] public static extern bool SetCursorPos(int x, int y);
  public static void Key(IntPtr h, int vk, int scan, bool ext) { long l = 1 | ((long)scan << 16) | (ext ? 1L << 24 : 0); PostMessage(h, 0x100, (IntPtr)vk, (IntPtr)l); System.Threading.Thread.Sleep(70); PostMessage(h, 0x101, (IntPtr)vk, unchecked((IntPtr)(long)(l | 0xC0000000L))); } }
'@
[K]::SetProcessDPIAware() | Out-Null
function Screen($f) { $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds; $i = New-Object System.Drawing.Bitmap $b.Width, $b.Height; $g = [System.Drawing.Graphics]::FromImage($i); $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size); $i.Save($f); $g.Dispose(); $i.Dispose() }
function Shot($name, $frames, $vars, $set) {
  $py = 'import json,sys; d=json.load(open(sys.argv[1],encoding="utf-8")); d.update(json.loads(sys.stdin.read() or "{}")); d=json.dumps({k:v for k,v in d.items() if v is not None},ensure_ascii=False); open(sys.argv[2],"w",encoding="utf-8").write(d)'
  $(if ($set) { $set | ConvertTo-Json -Compress -Depth 9 -EscapeHandling EscapeNonAscii } else { '{}' }) | python -c $py "$root\seed.json" $st
  $e = @{ LOCALAPPDATA = $data; SB_SKIP_LOGIN = '1'; SB_WINDOW = '1600x900'; SB_LANG = 'en'; SB_SHOTS = (($frames | % { "${_}:$sl/out/$name-$_.png" }) -join ',') }
  foreach ($k in $vars.Keys) { $e[$k] = $vars[$k] }; $e.GetEnumerator() | % { Set-Item "env:$($_.Key)" $_.Value }
  $p = Start-Process "$app\stremioorigin.exe" -PassThru -WorkingDirectory $app -RedirectStandardError "$root\out\$name.log" -RedirectStandardOutput "$root\out\$name.txt"
  $last = "$root\out\$name-$($frames[-1]).png"; $t = 0; $typed = !$vars.TYPE; while (!(Test-Path $last) -and !$p.HasExited -and $t -lt 110) { Start-Sleep 1; $t++; if (!$typed -and (Test-Path "$root\out\$name-$($frames[0]).png")) { $typed = $true; $p.Refresh(); [K]::SetForegroundWindow($p.MainWindowHandle) | Out-Null; foreach ($ch in $vars.TYPE.ToCharArray()) { [K]::PostMessage($p.MainWindowHandle, 0x102, [IntPtr][int]$ch, [IntPtr]1) | Out-Null; Start-Sleep -Milliseconds 90 } } }; Start-Sleep 2
  "${name}: $(if ($p.HasExited) { "ended, $($p.ExitCode)" } else { 'ok' }) $t s, $((Get-ChildItem "$root\out\$name-*.png").Count) of $($frames.Count)" | Tee-Object -Append "$root\out\list-$group.txt"
  if (!$p.HasExited) { Stop-Process -Id $p.Id -Force; Start-Sleep 1 }
  $e.Keys | ? { $_ -ne 'LOCALAPPDATA' } | % { Remove-Item "env:$_" -ErrorAction SilentlyContinue }
}
. "$root\kit\list.ps1"
Get-ChildItem out\*.png | % { & "C:\msys64\ucrt64\bin\ffmpeg.exe" -v error -y -i $_.FullName -q:v 3 ($_.FullName -replace 'png$', 'jpg') 2>$null; if (!(Test-Path ($_.FullName -replace 'png$', 'jpg'))) { Add-Type -AssemblyName System.Drawing; $b = [Drawing.Image]::FromFile($_.FullName); $c = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | ? MimeType -eq 'image/jpeg'; $q = New-Object Drawing.Imaging.EncoderParameters 1; $q.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality, [long]90); $b.Save(($_.FullName -replace 'png$', 'jpg'), $c, $q); $b.Dispose() }; Remove-Item $_.FullName }
