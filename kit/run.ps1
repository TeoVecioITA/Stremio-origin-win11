param($group)
$root = (Get-Location).Path; $data = "$root\data"; $st = "$data\StremioOrigin\state.json"; $sl = $root -replace '\\', '/'; $app = "$root\app"
New-Item -ItemType Directory -Force "$root\out", "$data\StremioOrigin" | Out-Null
try { Set-DisplayResolution -Width 1920 -Height 1080 -Force } catch { "display: $_" }; Start-Sleep 2
Add-Content "$env:windir\System32\drivers\etc\hosts" "`n127.0.0.1 api.strem.io`n127.0.0.1 link.stremio.com" # a made-up account: Stremio's server is never asked
python kit/seed.py "$root\seed.json" "$root\ids.json" 8765; $ids = Get-Content ids.json | ConvertFrom-Json
Start-Process python -ArgumentList "$root\kit\serve.py", "$root\f", '8765' -WindowStyle Hidden
function Shot($name, $frames, $vars, $set) {
  $py = 'import json,sys; d=json.load(open(sys.argv[1],encoding="utf-8")); d.update(json.loads(sys.stdin.read() or "{}")); d=json.dumps({k:v for k,v in d.items() if v is not None},ensure_ascii=False); open(sys.argv[2],"w",encoding="utf-8").write(d)'
  $(if ($set) { $set | ConvertTo-Json -Compress -Depth 9 } else { '{}' }) | python -c $py "$root\seed.json" $st
  $e = @{ LOCALAPPDATA = $data; SB_SKIP_LOGIN = '1'; SB_WINDOW = '1600x900'; SB_LANG = 'en'; SB_SHOTS = (($frames | % { "${_}:$sl/out/$name-$_.png" }) -join ',') }
  foreach ($k in $vars.Keys) { $e[$k] = $vars[$k] }; $e.GetEnumerator() | % { Set-Item "env:$($_.Key)" $_.Value }
  $p = Start-Process "$app\stremioorigin.exe" -PassThru -WorkingDirectory $app -RedirectStandardError "$root\out\$name.log" -RedirectStandardOutput "$root\out\$name.txt"
  $last = "$root\out\$name-$($frames[-1]).png"; $t = 0; while (!(Test-Path $last) -and !$p.HasExited -and $t -lt 110) { Start-Sleep 1; $t++ }; Start-Sleep 2
  "${name}: $(if ($p.HasExited) { "ended, $($p.ExitCode)" } else { 'ok' }) $t s, $((Get-ChildItem "$root\out\$name-*.png").Count) of $($frames.Count)" | Tee-Object -Append "$root\out\list-$group.txt"
  if (!$p.HasExited) { Stop-Process -Id $p.Id -Force; Start-Sleep 1 }
  $e.Keys | ? { $_ -ne 'LOCALAPPDATA' } | % { Remove-Item "env:$_" -ErrorAction SilentlyContinue }
}
. "$root\kit\list.ps1"
Get-ChildItem out\*.png | % { & "C:\msys64\ucrt64\bin\ffmpeg.exe" -v error -y -i $_.FullName -q:v 3 ($_.FullName -replace 'png$', 'jpg') 2>$null; if (!(Test-Path ($_.FullName -replace 'png$', 'jpg'))) { Add-Type -AssemblyName System.Drawing; $b = [Drawing.Image]::FromFile($_.FullName); $c = [Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() | ? MimeType -eq 'image/jpeg'; $q = New-Object Drawing.Imaging.EncoderParameters 1; $q.Param[0] = New-Object Drawing.Imaging.EncoderParameter ([Drawing.Imaging.Encoder]::Quality, [long]90); $b.Save(($_.FullName -replace 'png$', 'jpg'), $c, $q); $b.Dispose() }; Remove-Item $_.FullName }
