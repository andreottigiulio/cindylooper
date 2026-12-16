<#
  Prova il pannello dockato sotto le due colonne: la finestra cresce di quello che
  il pannello prende, le piste restano alla loro misura, e lo splitter trascina il
  bordo di sotto lasciando fermo quello di sopra.

  La sonda muove il mouse vero per lo splitter, perche' il trascinamento nasce dai
  messaggi del mouse: prima pero' verifica con WindowFromPoint che il punto scelto sia
  proprio la banda da prendere, cosi' un fallimento dice del programma e non della
  punta finita sopra un'altra finestra.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests/dock-ui.ps1
#>
$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type @"
using System;using System.Text;using System.Runtime.InteropServices;
public class D1 {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref POINT p);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint f);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, uint d, uint e, uint x, IntPtr i);
  [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(POINT p);
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, EnumWindowsProc cb, IntPtr l);
  public static IntPtr Find(uint pid, string cls){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()==cls){f=h;return false;} return true;},IntPtr.Zero); return f;}
  // Il pannello e' un figlio della finestra, non una finestra sua: EnumWindows non lo
  // vede nemmeno aperto, quindi lo si cerca fra i figli e lo si giudica dalla sua
  // visibilita'.
  public static IntPtr Child(IntPtr parent, string cls){ IntPtr f=IntPtr.Zero;
    EnumChildWindows(parent,(c,l)=>{ var n=new StringBuilder(256); GetClassNameW(c,n,256);
      if(n.ToString()==cls){f=c;return false;} return true;},IntPtr.Zero); return f;}
  public static int[] Box(IntPtr h){ RECT r; GetWindowRect(h,out r); return new int[]{r.L,r.T,r.R,r.B}; }
  public static int ClientH(IntPtr h){ RECT c; GetClientRect(h,out c); return c.B - c.T; }
  // Dove il sistema dice che il punto cade: serve a non incolpare il programma per
  // una punta finita sopra un'altra applicazione.
  public static IntPtr Over(int x, int y){ POINT p=new POINT(); p.X=x; p.Y=y; return WindowFromPoint(p); }
  public static string Cls(IntPtr h){ if(h==IntPtr.Zero) return "nessuna"; var sb=new StringBuilder(256); GetClassNameW(h,sb,256); return sb.ToString(); }
  // Il client in coordinate schermo: sinistra, alto, larghezza, altezza.
  public static int[] Client(IntPtr h){ POINT p=new POINT(); p.X=0; p.Y=0; ClientToScreen(h,ref p);
    RECT c; GetClientRect(h,out c); return new int[]{p.X,p.Y,c.R,c.B}; }
}
"@
Add-Type -ReferencedAssemblies System.Drawing, System.Drawing.Primitives @"
using System;using System.Drawing;using System.Runtime.InteropServices;
public class D2 {
  [StructLayout(LayoutKind.Sequential)] public struct RC { public int L,T,R,B; }
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RC r);
  public static Bitmap Shot(IntPtr h){ RC r; GetWindowRect(h, out r);
    int w = r.R - r.L, ht = r.B - r.T; if (w <= 0 || ht <= 0) return null;
    var bmp = new Bitmap(w, ht); using (var g = Graphics.FromImage(bmp)) {
      IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); }
    return bmp; }
}
"@

$fail = 0
function Check([string]$name, [bool]$ok, [string]$got) {
  if ($ok) { Write-Output ("  OK   {0}: {1}" -f $name, $got) }
  else { Write-Output ("  FAIL {0}: {1}" -f $name, $got); $script:fail++ }
}

$exe = Join-Path $RepoRoot 'bin\cindylooper.exe'
$p = Start-Process -FilePath $exe -PassThru
$procId = [uint32]$p.Id
$h = [IntPtr]::Zero
for ($try = 0; $try -lt 30 -and $h -eq [IntPtr]::Zero; $try++) {
  Start-Sleep -Milliseconds 250
  $h = [D1]::Find($procId, 'CindyLooperMain')
}
if ($h -eq [IntPtr]::Zero) { Write-Output 'FAIL: finestra non trovata'; Stop-Process -Id $p.Id -Force; exit 1 }
# L'angolo in alto tiene la banda dentro lo schermo mentre la si trascina: il bordo di
# sotto si ferma dove finisce il desktop, quindi la prova chiede poco e verifica il poco.
[void][D1]::SetWindowPos($h, [IntPtr]::Zero, 40, 20, 0, 0, 0x0001 -bor 0x0040)
Start-Sleep -Milliseconds 400

# Il passo delle piste: la misura che il pannello non deve toccare.
function Pitch([IntPtr]$main) {
  $t0 = [D1]::Box([D1]::GetDlgItem($main, 4200))[1]
  $t7 = [D1]::Box([D1]::GetDlgItem($main, 4207))[1]
  return [Math]::Round(($t7 - $t0) / 7)
}
function KeyState([IntPtr]$main) { [D1]::SendMessageW([D1]::GetDlgItem($main, 2153), 0xF0, [IntPtr]::Zero, [IntPtr]::Zero) }
function Click([IntPtr]$ctl) { [void][D1]::SendMessageW($ctl, 0xF5, [IntPtr]::Zero, [IntPtr]::Zero) }

# ----------------------------------------------------------------- chiuso di fabbrica
$dock = [D1]::Child($h, 'CindyLooperDock')
Check "il pannello parte chiuso" ($dock -ne [IntPtr]::Zero -and -not [D1]::IsWindowVisible($dock)) `
      ("hwnd=" + $dock + " visibile=" + [D1]::IsWindowVisible($dock))
$closed = [D1]::ClientH($h)
$pitch0 = Pitch $h
Check "la chiave del pannello c'e' e sta su" (([D1]::GetDlgItem($h, 2153) -ne [IntPtr]::Zero) -and ((KeyState $h) -eq 0)) `
      ("hwnd=" + [D1]::GetDlgItem($h, 2153) + " controllo=" + (KeyState $h))
Write-Output ("chiuso: client $closed px, passo $pitch0 px")

# ------------------------------------------------------------------------- aperto
Click ([D1]::GetDlgItem($h, 2153))
Start-Sleep -Milliseconds 500
Check "la chiave apre il pannello" ([D1]::IsWindowVisible($dock)) ("hwnd=" + $dock)
if (-not [D1]::IsWindowVisible($dock)) { Stop-Process -Id $p.Id -Force; exit 1 }
$open = [D1]::ClientH($h)
$band = $open - $closed
$dp = [D1]::Box($dock)
$cl = [D1]::Client($h)
$bottom = $cl[1] + $cl[3]
Check "il pannello sta sotto la colonna, non sopra" ($dp[1] -ge $bottom - ($dp[3] - $dp[1]) - 2) `
      ("pannello top " + $dp[1] + ", client fino a $bottom")
Check "il pannello prende tutta la larghezza" (($dp[0] - $cl[0]) -ge 4 -and ($cl[0] + $cl[2] - $dp[2]) -ge 4) `
      ("pannello " + $dp[0] + "-" + $dp[2] + " contro il client " + $cl[0] + "-" + ($cl[0] + $cl[2]))
Check "la finestra e' cresciuta della banda" ($band -ge 100) ("client $closed -> $open")
Check "le piste non pagano il pannello" ((Pitch $h) -eq $pitch0) ("passo $pitch0 -> " + (Pitch $h))
Check "la chiave resta accesa" ((KeyState $h) -ne 0) ("controllo=" + (KeyState $h))

# Le tre cose del sequencer stanno dentro il pannello, non piu' sulla finestra.
foreach ($id in @(2154, 2150, 2151, 2152)) {
  $ctl = [D1]::GetDlgItem($dock, $id)
  if ($ctl -eq [IntPtr]::Zero) { Check "id $id nel pannello" $false "non c'e'"; continue }
  $b = [D1]::Box($ctl)
  Check "id $id dentro il pannello" (($b[1] -ge $dp[1]) -and ($b[3] -le $dp[3])) ("$b")
}
Check "sulla finestra i due tasti non ci sono piu'" `
      (([D1]::GetDlgItem($h, 2150) -eq [IntPtr]::Zero) -and ([D1]::GetDlgItem($h, 2152) -eq [IntPtr]::Zero)) `
      ("2150=" + [D1]::GetDlgItem($h, 2150))
$ord = @([D1]::Box([D1]::GetDlgItem($dock, 2150))[0], [D1]::Box([D1]::GetDlgItem($dock, 2151))[0],
         [D1]::Box([D1]::GetDlgItem($dock, 2152))[0])
Check "le chiavi vengono prima della riga" (($ord[0] -lt $ord[1]) -and ($ord[1] -lt $ord[2])) ($ord -join ' < ')
$frame = [D1]::Box([D1]::GetDlgItem($dock, 2154))
Check "la cornice comincia sotto la banda da prendere" ($frame[1] -gt $dp[1]) ("cornice " + $frame[1] + ", pannello " + $dp[1])

# ------------------------------------------------------- la banda da prendere, dipinta
# Lo splitter deve vedersi: una striscia di colore diverso dal pannello sopra la
# cornice, altrimenti chi prova non sa dove mettere la punta.
$bmp = [D2]::Shot($dock)
if (-not $bmp) { Check "la banda del pannello si dipinge" $false "senza superficie" }
else {
  $cx = $bmp.Width / 2
  $grip = $bmp.GetPixel($cx, 3)
  $body = $bmp.GetPixel($cx, 40)
  $diff = ([math]::Abs($grip.R - $body.R) + [math]::Abs($grip.G - $body.G) + [math]::Abs($grip.B - $body.B))
  Check "la banda da prendere si distingue dal pannello" ($diff -gt 12) ("colpi $grip contro $body, diversi di $diff")
  $bmp.Dispose()
}

# ------------------------------------------------------------------------- il trascinamento
$gripX = $dp[0] + [int](($dp[2] - $dp[0]) / 2)
$gripY = $dp[1] + 3
$over = [D1]::Over($gripX, $gripY)
Check "la punta capita sulla banda del pannello" ($over -eq $dock) ("sopra c'e' " + [D1]::Cls($over))
if ($over -eq $dock) {
  $win0 = [D1]::Box($h)
  $pitch1 = Pitch $h
  [void][D1]::SetCursorPos($gripX, $gripY)
  Start-Sleep -Milliseconds 120
  [void][D1]::mouse_event(0x0002, 0, 0, 0, [IntPtr]::Zero)   # sinistro giu'
  for ($i = 1; $i -le 4; $i++) {
    [void][D1]::SetCursorPos($gripX, $gripY + $i * 15)
    Start-Sleep -Milliseconds 60
  }
  Start-Sleep -Milliseconds 150
  [void][D1]::mouse_event(0x0004, 0, 0, 0, [IntPtr]::Zero)   # sinistro su
  Start-Sleep -Milliseconds 400
  $dp2 = [D1]::Box($dock)
  $win2 = [D1]::Box($h)
  Write-Output ("trascinato di 60: pannello " + ($dp[3] - $dp[1]) + " -> " + ($dp2[3] - $dp2[1]) + " px")
  Check "il pannello segue la punta" (($dp2[3] - $dp2[1]) -gt ($dp[3] - $dp[1]) + 45) `
        ("banda " + ($dp[3] - $dp[1]) + " -> " + ($dp2[3] - $dp2[1]))
  Check "il bordo di sopra della finestra resta suo" ($win2[1] -eq $win0[1]) ("top " + $win0[1] + " -> " + $win2[1])
  Check "il fondo della finestra ha seguito lo splitter" (($win2[3] - $win0[3]) -ge 45) `
        ("finestra " + ($win0[3] - $win0[1]) + " -> " + ($win2[3] - $win2[1]))
  Check "le piste restano alla loro misura" ((Pitch $h) -eq $pitch1) ("passo $pitch1 -> " + (Pitch $h))
  Check "il pannello tocca ancora il fondo" ([math]::Abs($dp2[3] - $win2[3]) -lt 40) ("pannello " + $dp2[3] + " finestra " + $win2[3])
  $dragged = $dp2
} else {
  $dragged = $dp
}

# --------------------------------------------------- doppio colpo: il pannello si richiude
$x3 = $dragged[0] + [int](($dragged[2] - $dragged[0]) / 2)
$y3 = $dragged[1] + 3
$bandWas = $dragged[3] - $dragged[1]
[void][D1]::SetCursorPos($x3, $y3)
Start-Sleep -Milliseconds 120
if (([D1]::Over($x3, $y3)) -eq $dock) {
  [void][D1]::SendMessageW($dock, 0x0203, [IntPtr]::Zero, [IntPtr]::Zero)   # WM_LBUTTONDBLCLK
  Start-Sleep -Milliseconds 500
  $back = [D1]::ClientH($h)
  Check "un doppio colpo sulla banda richiude il pannello" (-not [D1]::IsWindowVisible($dock)) ("visibile=" + [D1]::IsWindowVisible($dock))
  Check "richiuso, la finestra torna alla misura delle colonne" ($back -le $closed + 4) ("client $back contro $closed")
  Check "richiuso, la chiave si spegne" ((KeyState $h) -eq 0) ("controllo=" + (KeyState $h))
  Check "richiuso, le piste restano alla loro misura" ((Pitch $h) -eq $pitch0) ("passo $pitch0 -> " + (Pitch $h))
} else {
  Check "doppio colpo sulla banda" $false "la punta non era sulla banda"
}

# ---------------------------------------------------------- riaperto, il pannello ricorda
Click ([D1]::GetDlgItem($h, 2153))
Start-Sleep -Milliseconds 500
Check "riaperto il pannello c'e' di nuovo" ([D1]::IsWindowVisible($dock)) ("hwnd=" + $dock)
if ([D1]::IsWindowVisible($dock)) {
  $b4 = [D1]::Box($dock)
  Check "e si ricorda l'altezza che gli avevi dato" (($b4[3] - $b4[1]) -ge $bandWas - 4) `
        ("banda " + ($b4[3] - $b4[1]) + " contro $bandWas")
  Click ([D1]::GetDlgItem($h, 2153))
  Start-Sleep -Milliseconds 400
}

# La punta torna lontana dalla finestra, cosi' chi riprende il mouse non trova un palloncino.
[void][D1]::SetCursorPos(4, 4)
Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
if ($fail -eq 0) { Write-Output "==> pannello dockato: tutto ok"; exit 0 }
Write-Output ("==> FAIL: " + $fail + " checks"); exit 1
