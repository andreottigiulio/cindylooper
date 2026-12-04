<#
  Drives the "Tempo sessione" panel that lives on the main window (it used to be
  inside Opzioni audio) and checks the value reaches the engine, the ini and the
  loop readout. Also saves a screenshot of the window so the layout can be
  eyeballed without clicking by hand.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests\tempo-ui.ps1
#>
$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type -ReferencedAssemblies System.Drawing @"
using System;using System.Text;using System.Drawing;using System.Drawing.Imaging;using System.Runtime.InteropServices;
public class W2 {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Ansi, EntryPoint="SendMessage")] public static extern IntPtr SendA(IntPtr h, uint m, IntPtr w, StringBuilder l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  public static IntPtr Find(uint pid, string cls){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()==cls){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static string Txt(IntPtr h){ if(h==IntPtr.Zero) return "<null>"; var sb=new StringBuilder(1024); GetWindowTextW(h,sb,sb.Capacity); return sb.ToString();}
  public static void Cmd(IntPtr h,int id){ SendMessageW(h,0x111,(IntPtr)id,IntPtr.Zero); }   // WM_COMMAND BN_CLICKED
  // CB_SETCURSEL alone is silent, so a picker test has to raise the notification
  // the real mouse pick would send (code 1 = CBN_SELCHANGE).
  public static void Sel(IntPtr parent,IntPtr cmb,int id,int i){
    SendMessageW(cmb,0x14E,(IntPtr)i,IntPtr.Zero);
    SendMessageW(parent,0x111,(IntPtr)(int)((1<<16)|(uint)(ushort)id),cmb); }
  public static int Items(IntPtr cmb){ return (int)SendMessageW(cmb,0x146,IntPtr.Zero,IntPtr.Zero); } // CB_GETCOUNT
  public static string Item(IntPtr cmb,int i){ var sb=new StringBuilder(64); SendA(cmb,0x148,(IntPtr)i,sb); return sb.ToString(); } // CB_GETLBTEXT
  public static int CurSel(IntPtr cmb){ return (int)SendMessageW(cmb,0x147,IntPtr.Zero,IntPtr.Zero); }
  public static Bitmap Grab(IntPtr h){ RECT r; GetWindowRect(h,out r); int w=r.R-r.L, hh=r.B-r.T;
    var bmp=new Bitmap(w,hh,PixelFormat.Format32bppArgb); using(Graphics g=Graphics.FromImage(bmp)){ IntPtr dc=g.GetHdc(); PrintWindow(h,dc,2); g.ReleaseHdc(dc);} return bmp; }
}
"@

$exe = Join-Path $RepoRoot 'bin\cindylooper.exe'
$ini = Join-Path $RepoRoot 'bin\cindylooper.ini'
$work = Join-Path $PSScriptRoot 'out'
if (-not (Test-Path $work)) { New-Item -ItemType Directory -Path $work | Out-Null }

function Dump-State([string]$label) {
  Write-Output "=== $label"
  if (Test-Path $ini) {
    Get-Content $ini | Select-String -Pattern '^\[|Bpm|Beat|Loop|Quantize|CountIn|Channel' | ForEach-Object { Write-Output ("  " + $_.Line) }
  } else { Write-Output "  (no ini)" }
}

$fail = 0
function Check([string]$name, [bool]$ok, [string]$got) {
  if ($ok) { Write-Output ("  OK   {0}: {1}" -f $name, $got) }
  else { Write-Output ("  FAIL {0}: {1}" -f $name, $got); $script:fail++ }
}

Dump-State "before"

# The test rewrites tempo, grid and channel counts, so keep his real config and
# put it back whatever happens.
$bak = Join-Path $work 'cindylooper.ini.bak'
if (Test-Path $ini) { Copy-Item $ini $bak -Force }
function Restore-Ini {
  if (Test-Path $bak) { Copy-Item $bak $ini -Force; Write-Output "ini ripristinato da $bak" }
}

$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Milliseconds 1600
$h = [W2]::Find([uint32]$p.Id, "CindyLooperMain")
if (-not $h) { Write-Output "FAIL: main window not found"; Stop-Process -Id $p.Id -Force; exit 1 }

# The timing panel must be on the main window now, not in the options dialog.
foreach ($id in 2013,2014,2015,2016,2017,2018,2019) {
  $c = [W2]::GetDlgItem($h, $id)
  $sel = [W2]::CurSel($c)
  $label = if ($c -eq [IntPtr]::Zero -or $sel -lt 0) { [W2]::Txt($c) } else { [W2]::Item($c, $sel) }
  Check ("main id $id present") ($c -ne [IntPtr]::Zero) ("sel=$sel '$label'")
}

# The app starts with one strip: two AVVIA-channel clicks make three, so the
# grid must show slot 3 and keep slot 4 hidden.
[W2]::Cmd($h, 1005)
Start-Sleep -Milliseconds 250
[W2]::Cmd($h, 1005)
Start-Sleep -Milliseconds 450
Check "ch1 measure combo" ([W2]::IsWindowVisible([W2]::GetDlgItem($h, 2020))) ("sel=" + [W2]::CurSel([W2]::GetDlgItem($h, 2020)))
Check "ch3 measure combo" ([W2]::IsWindowVisible([W2]::GetDlgItem($h, 2022))) ("sel=" + [W2]::CurSel([W2]::GetDlgItem($h, 2022)))
Check "ch4 combo hidden" (-not [W2]::IsWindowVisible([W2]::GetDlgItem($h, 2023))) ("visible=" + [W2]::IsWindowVisible([W2]::GetDlgItem($h, 2023)))

# Beat 3/4, loop di 2 misure, quantize MISURA, count-in REC on, ch1 = 4, ch2 = FREE.
# Selecting by the visible label keeps the test honest if the combo layout changes.
function Pick([string]$name, [int]$id, [string]$label) {
  $c = [W2]::GetDlgItem($h, $id)
  for ($i = 0; $i -lt [W2]::Items($c); $i++) {
    if ([W2]::Item($c, $i) -eq $label) {
      Check $name $true ("index $i = '$label'")
      [W2]::Sel($h, $c, $id, $i)
      Start-Sleep -Milliseconds 120
      return
    }
  }
  Check $name $false "label '$label' not in combo $id"
}

Pick "beat 3/4"        2015 "3/4"
Pick "loop 2 misure"   2016 "2"
Pick "quantize MISURA" 2017 "MISURA"
Pick "count-in REC"    2018 "1 MISURA"
Pick "ch1 = 4 misure"  2020 "4"
Pick "ch2 = FREE"      2021 "FREE"
Start-Sleep -Milliseconds 400

# TAP tempo: five clicks 500 ms apart = 120 BPM.
1..5 | ForEach-Object { [W2]::Cmd($h, 2014); Start-Sleep -Milliseconds 500 }
Start-Sleep -Milliseconds 400

$bmp = [W2]::Grab($h)
$png = Join-Path $work 'timing-panel.png'
$bmp.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
Write-Output ("window: {0}x{1}  saved tests/out/timing-panel.png" -f $bmp.Width, $bmp.Height)

Write-Output ("loop line: " + [W2]::Txt([W2]::GetDlgItem($h, 1004)))
Write-Output ("status  : " + (([W2]::Txt([W2]::GetDlgItem($h, 1003))) -replace "`r`n"," | "))
$loop = [W2]::Txt([W2]::GetDlgItem($h, 1004))
if ($loop -match '(\d+\.\d)\s*BPM') {
  $bpm = [double]$Matches[1]
  Check "TAP tempo ~120" ($bpm -gt 110 -and $bpm -lt 130) "BPM=$bpm da 5 colpi a 500 ms"
} else { Check "TAP tempo ~120" $false "readout='$loop'" }
Check "beat nel readout"  ($loop -match '3/4')       $loop
Check "misure nel readout" ($loop -match '2 misure') $loop
Dump-State "after panel edits + tap"

# The options dialog must be audio-only now.
[W2]::Cmd($h, 1001)
Start-Sleep -Milliseconds 1200
$o = [W2]::Find([uint32]$p.Id, "CindyLooperOptions")
if (-not $o) { Write-Output "FAIL: options window not found"; $fail++ }
else {
  $ob = [W2]::Grab($o)
  Write-Output ("options: {0}x{1}" -f $ob.Width, $ob.Height)
  foreach ($id in 2013,2014,2015,2016,2017,2018,2019,2020) {
    Check ("options id $id gone") ([W2]::GetDlgItem($o, $id) -eq [IntPtr]::Zero) ([W2]::Txt([W2]::GetDlgItem($o, $id)))
  }
  $ob.Save((Join-Path $work 'options-audio-only.png'), [System.Drawing.Imaging.ImageFormat]::Png) | Out-Null
  Write-Output 'saved tests/out/options-audio-only.png'
  $iniBefore = Get-Content $ini -Raw
  [W2]::Cmd($o, 2007)      # Chiudi
  Start-Sleep -Milliseconds 400
  Check "driver kept by Chiudi" ((Get-Content $ini -Raw) -eq $iniBefore) ((Get-Content $ini | Select-String 'Asio|Driver|Input|Output|Rate|Buffer' | ForEach-Object { $_.Line }) -join ' | ')
}

Stop-Process -Id $p.Id -Force
Start-Sleep -Milliseconds 500

# Restart: the timing must come back from the ini and repopulate the panel.
$p2 = Start-Process -FilePath $exe -PassThru
Start-Sleep -Milliseconds 1700
$h2 = [W2]::Find([uint32]$p2.Id, "CindyLooperMain")
Write-Output ("loop line after restart: " + [W2]::Txt([W2]::GetDlgItem($h2, 1004)))
function SelText([int]$id) {
  $c = [W2]::GetDlgItem($h2, $id)
  if ($c -eq [IntPtr]::Zero) { return "<absent>" }
  $i = [W2]::CurSel($c)
  if ($i -lt 0) { return "(none)" }
  [W2]::Item($c, $i)
}
Check "beat restored"      ((SelText 2015) -eq "3/4")      ("'" + (SelText 2015) + "'")
Check "loop len restored"  ((SelText 2016) -eq "2")        ("'" + (SelText 2016) + "'")
Check "quantize restored"  ((SelText 2017) -eq "MISURA")   ("'" + (SelText 2017) + "'")
Check "count-in restored"  ((SelText 2018) -eq "1 MISURA") ("'" + (SelText 2018) + "'")
Check "ch1 restored"       ((SelText 2020) -eq "4")        ("'" + (SelText 2020) + "'")

# Audio settings survive the restart too, and the options dialog still opens
# (the crash that killed 0.3.1 came from opening it).
[W2]::Cmd($h2, 1001)
Start-Sleep -Milliseconds 1500
$o2 = [W2]::Find([uint32]$p2.Id, "CindyLooperOptions")
Check "options reopened after restart" ($o2 -ne [IntPtr]::Zero) "$o2"
if ($o2) {
  $drv = [W2]::GetDlgItem($o2, 2001)
  $drvText = if ($drv -eq [IntPtr]::Zero -or [W2]::CurSel($drv) -lt 0) { "<vuoto>" } else { [W2]::Item($drv, [W2]::CurSel($drv)) }
  $iniDrv = (Get-Content $ini | Select-String '^Driver=' | Select-Object -First 1).Line -replace '^Driver=', ''
  Check "driver restored" ($drvText -eq $iniDrv) "combo='$drvText' ini='$iniDrv'"
  [W2]::Cmd($o2, 2007)
  Start-Sleep -Milliseconds 300
}
Stop-Process -Id $p2.Id -Force

Restore-Ini
Dump-State "ini after restore"

if ($fail -eq 0) { Write-Output '==> tempo panel: tutto ok'; exit 0 }
Write-Output "==> FAIL: $fail checks"; exit 1
