$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type @"
using System;using System.Text;using System.Runtime.InteropServices;
public class W2 {
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern bool SetWindowTextW(IntPtr h, string s);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible2(IntPtr h);
  public static IntPtr Find(uint pid, string cls){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()==cls){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static string Txt(IntPtr h){ if(h==IntPtr.Zero) return "<null>"; var sb=new StringBuilder(1024); GetWindowTextW(h,sb,sb.Capacity); return sb.ToString();}
  public static void Cmd(IntPtr h,int id){ SendMessageW(h,0x111,(IntPtr)id,IntPtr.Zero); }   // WM_COMMAND BN_CLICKED
  public static void Sel(IntPtr cmb,int i){ SendMessageW(cmb,0x14E,(IntPtr)i,IntPtr.Zero); } // CB_SETCURSEL
  public static int CurSel(IntPtr cmb){ return (int)SendMessageW(cmb,0x147,IntPtr.Zero,IntPtr.Zero); }
}
"@

$exe = "$RepoRoot\bin\cindylooper.exe"
$ini = "$RepoRoot\bin\cindylooper.ini"

function Dump-State([string]$label) {
  Write-Output "=== $label"
  if (Test-Path $ini) {
    Get-Content $ini | Select-String -Pattern '^\[|Bpm|Beat|Loop|Quantize|CountIn|Channel' | ForEach-Object { Write-Output ("  " + $_.Line) }
  } else { Write-Output "  (no ini)" }
}

Dump-State "before"

$p = Start-Process -FilePath $exe -PassThru
Start-Sleep -Milliseconds 1500
$h = [W2]::Find([uint32]$p.Id, "CindyLooperMain")
if (-not $h) { Write-Output "main window not found"; exit 1 }

# two channels, so the per-channel measure combos show up
[W2]::Cmd($h, 1005)
Start-Sleep -Milliseconds 200
[W2]::Cmd($h, 1005)
Start-Sleep -Milliseconds 400

[W2]::Cmd($h, 1001)     # IDC_BTN_OPTIONS
Start-Sleep -Milliseconds 1000
$o = [W2]::Find([uint32]$p.Id, "CindyLooperOptions")
Write-Output "options window: $o"

foreach ($id in 2013,2014,2015,2016,2017,2018,2019,2020,2021) {
  $c = [W2]::GetDlgItem($o, $id)
  Write-Output ("  id {0}: visible={1} text='{2}' cursel={3}" -f $id, ($c -ne [IntPtr]::Zero), ([W2]::Txt($c)), [W2]::CurSel($c))
}

# Tempo 96, 3/4, 2 measures, quantize MEASURE, count-in REC on, ch1 = 4, ch2 = FREE
# the typed value goes to the combo's edit child, like a real keyboard does
$tcmb = [W2]::GetDlgItem($o, 2013)
$tedit = [W2]::GetDlgItem($tcmb, 1001)
Write-Output ("tempo edit: $tedit text='" + [W2]::Txt($tedit) + "'")
[W2]::SetWindowTextW($tedit, "96.0") | Out-Null
Write-Output ("tempo edit after typing: '" + [W2]::Txt($tedit) + "'")
[W2]::Sel([W2]::GetDlgItem($o, 2015), 1)    # 3/4
[W2]::Sel([W2]::GetDlgItem($o, 2016), 2)    # 2 misure
[W2]::Sel([W2]::GetDlgItem($o, 2017), 1)    # MISURA
[W2]::Sel([W2]::GetDlgItem($o, 2018), 1)    # count-in REC on
[W2]::Sel([W2]::GetDlgItem($o, 2020), 4)    # ch1: 4 misure
[W2]::Sel([W2]::GetDlgItem($o, 2021), 1)    # ch2: FREE
[W2]::Cmd($o, 2010)                          # OK
Start-Sleep -Milliseconds 800

Write-Output ("loop line: " + [W2]::Txt([W2]::GetDlgItem($h, 1004)))
Write-Output ("status  : " + (([W2]::Txt([W2]::GetDlgItem($h, 1003))) -replace "`r`n"," | "))

# TAP tempo: four clicks 500 ms apart = 120 BPM
$tapper = [W2]::GetDlgItem($o, 2014)
1..5 | ForEach-Object { [W2]::Cmd($o, 2014); Start-Sleep -Milliseconds 500 }
Write-Output ("tempo edit after TAP: '" + [W2]::Txt([W2]::GetDlgItem([W2]::GetDlgItem($o, 2013), 1001)) + "'")
Write-Output ("loop line after TAP  : " + [W2]::Txt([W2]::GetDlgItem($h, 1004)))

[W2]::Cmd($o, 2007)      # Chiudi
Start-Sleep -Milliseconds 300
Stop-Process -Id $p.Id -Force
Start-Sleep -Milliseconds 400
Dump-State "after apply + tap"

# restart: the timing must come back from the ini
$p2 = Start-Process -FilePath $exe -PassThru
Start-Sleep -Milliseconds 1600
$h2 = [W2]::Find([uint32]$p2.Id, "CindyLooperMain")
Write-Output ("loop line after restart: " + [W2]::Txt([W2]::GetDlgItem($h2, 1004)))
[W2]::Cmd($h2, 1001)
Start-Sleep -Milliseconds 800
$o2 = [W2]::Find([uint32]$p2.Id, "CindyLooperOptions")
foreach ($id in 2013,2015,2016,2017,2018) {
  Write-Output ("  id {0}: text='{1}' cursel={2}" -f $id, [W2]::Txt($(if ($id -eq 2013) { [W2]::GetDlgItem([W2]::GetDlgItem($o2,$id),1001) } else { [W2]::GetDlgItem($o2,$id) })), [W2]::CurSel([W2]::GetDlgItem($o2,$id)))
}
Stop-Process -Id $p2.Id -Force
