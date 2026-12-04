$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type @"
using System;using System.Text;using System.Runtime.InteropServices;
public class W {
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
  public static IntPtr Find(uint pid, string cls){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()==cls){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static string Txt(IntPtr h){ if(h==IntPtr.Zero) return "<null>"; var sb=new StringBuilder(1024); GetWindowTextW(h,sb,sb.Capacity); return sb.ToString();}
}
"@
$p = Start-Process -FilePath "$RepoRoot\bin\cindylooper.exe" -PassThru
Start-Sleep -Milliseconds 1500
$h = [W]::Find([uint32]$p.Id, "CindyLooperMain")
[void][W]::SendMessageW($h, 0x111, [IntPtr]1001, [IntPtr]0)
Start-Sleep -Milliseconds 1200
$o = [W]::Find([uint32]$p.Id, "CindyLooperOptions")
Write-Output "opts=$o"
foreach ($id in 2001,2011,2012,2006) { $c = [W]::GetDlgItem($o,$id); Write-Output ("id {0}: enabled={1} text='{2}'" -f $id, [W]::IsWindowEnabled($c), ([W]::Txt($c) -replace "`r`n"," | ")) }
Write-Output ("main status: " + (([W]::Txt([W]::GetDlgItem($h,1003))) -replace "`r`n"," | "))
Stop-Process -Id $p.Id -Force
