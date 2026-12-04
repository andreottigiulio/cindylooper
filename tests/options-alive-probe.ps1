param([string]$Exe = (Join-Path (Split-Path -Parent $PSScriptRoot) 'bin\cindylooper.exe'))

$RepoRoot = Split-Path -Parent $PSScriptRoot

Add-Type @"
using System;using System.Text;using System.Runtime.InteropServices;
public class P {
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  public static IntPtr Find(uint pid, string cls){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()==cls){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static string Txt(IntPtr h){ if(h==IntPtr.Zero) return "<null>"; var sb=new StringBuilder(1024); GetWindowTextW(h,sb,sb.Capacity); return sb.ToString();}
}
"@

$p = Start-Process -FilePath $Exe -PassThru
Start-Sleep -Milliseconds 2000
Write-Output ("alive after start: " + (-not $p.HasExited))
$h = [P]::Find([uint32]$p.Id, "CindyLooperMain")
if (-not $h) { Write-Output "main window not found"; exit 1 }
$drv = [P]::Txt([P]::Find([uint32]$p.Id, "CindyLooperMain"))
Write-Output ("title: $drv")
[void][P]::PostMessageW($h, 0x111, [IntPtr]1001, [IntPtr]0)   # WM_COMMAND: open options
Start-Sleep -Milliseconds 1500
$p.Refresh()
Write-Output ("alive after options: " + (-not $p.HasExited))
if ($p.HasExited) { Write-Output ("exit code: 0x{0:X8}" -f $p.ExitCode) }
$o = [P]::Find([uint32]$p.Id, "CindyLooperOptions")
Write-Output ("options: $o")
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force }
