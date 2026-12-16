<#
  Verifica i palloncini di aiuto (tooltip) alla maniera di Windows 95: il puntatore si
  ferma sopra un controllo e dopo poco esce la finestra tooltips_class32 con la sua
  spiegazione.  La sonda muove il mouse vero, perche' il tooltip nasce dai messaggi
  del mouse e non da un comando spedito a mano.

  Due cautele, perche' la sonda sbaglia volentieri da sola:
    - la finestra sotto prova viene messa sopra a tutto e spostata in un angolo,
      altrimenti il puntatore capita sopra un'altra applicazione e il palloncino
      non poteva uscire per un motivo che non riguarda il programma;
    - prima di ogni prova si controlla con WindowFromPoint che il punto scelto sia
      proprio il controllo: se sopra c'e' un'altra finestra la prova e' FAIL, non
      un silenzio.

  Usage:  powershell -NoProfile -ExecutionPolicy Bypass -File tests\tooltip-ui.ps1
#>
$RepoRoot = Split-Path -Parent $PSScriptRoot
Add-Type @"
using System;using System.Text;using System.Runtime.InteropServices;
public class T2 {
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
  [StructLayout(LayoutKind.Sequential)] public struct POINT { public int X, Y; }
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumWindowsProc cb, IntPtr l);
  public delegate bool EnumWindowsProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern int GetWindowTextLengthW(IntPtr h);
  [DllImport("user32.dll")] public static extern int GetDlgCtrlID(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint f);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr WindowFromPoint(POINT p);
  [DllImport("user32.dll")] public static extern bool GetCursorPos(out POINT p);
  public static string Cur(){ POINT p; GetCursorPos(out p); return p.X + "," + p.Y; }
  public static IntPtr Find(uint pid, string cls){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()==cls){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static string Txt(IntPtr h){ if(h==IntPtr.Zero) return ""; var n=GetWindowTextLengthW(h); if(n<=0) return "";
    var sb=new StringBuilder(n+2); GetWindowTextW(h,sb,sb.Capacity); return sb.ToString();}
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, StringBuilder l);
  public static string SendText(IntPtr h){ if(h==IntPtr.Zero) return ""; var sb=new StringBuilder(1024);
    SendMessageW(h, 0x000D, (IntPtr)sb.Capacity, sb); return sb.ToString();}
  public static int IdOf(IntPtr h){ return h==IntPtr.Zero ? 0 : GetDlgCtrlID(h); }
  public static bool Enabled(IntPtr h){ return h!=IntPtr.Zero && IsWindowEnabled(h); }
  public static string Cls(IntPtr h){ if(h==IntPtr.Zero) return "nessuna"; var sb=new StringBuilder(256); GetClassNameW(h,sb,256); return sb.ToString(); }
  // Il pannello del sequencer e' un figlio della finestra: EnumWindows non lo vede
  // e GetDlgItem della main non trova le sue chiavi.
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, EnumWindowsProc cb, IntPtr l);
  public static IntPtr Child(IntPtr parent, string cls){ IntPtr f=IntPtr.Zero;
    EnumChildWindows(parent,(c,l)=>{ var n=new StringBuilder(256); GetClassNameW(c,n,256);
      if(n.ToString()==cls && IsWindowVisible(c)){f=c;return false;} return true;},IntPtr.Zero); return f;}
  // Il centro di un controllo: la sonda segue il rect reale, mai un pixel fisso.
  public static int[] Center(IntPtr c){ RECT r; GetWindowRect(c,out r); return new int[]{(r.L+r.R)/2,(r.T+r.B)/2}; }
  public static string Rect(IntPtr c){ RECT r; GetWindowRect(c,out r); return r.L + "," + r.T + "-" + r.R + "," + r.B; }
  // Che finestra vede il sistema in quel punto: serve a non incolpare il programma
  // per un puntatore finito sopra un'altra applicazione.
  public static IntPtr Over(IntPtr c){ int[] p=Center(c); POINT pt=new POINT(); pt.X=p[0]; pt.Y=p[1]; return WindowFromPoint(pt); }
  // SWP_NOMOVE|SWP_NOSIZE|SWP_NOOWNERZORDER, con HWND_TOPMOST: il palloncino deve
  // potersi appoggiare sul controllo che lo chiama, senza rimbalzare sotto le altre.
  public static void Lift(IntPtr h){ SetWindowPos(h, (IntPtr)(-1), 0, 0, 0, 0, 0x0002|0x0001|0x0200); SetForegroundWindow(h); }
}
"@
# La superficie del palloncino si legge da fuori solo con PrintWindow: lo schermo
# intorno mentisce perche' il palloncino non e' topmost di proposito.
Add-Type -ReferencedAssemblies System.Drawing, System.Drawing.Primitives @"
using System;using System.Drawing;using System.Runtime.InteropServices;
public class T4 {
  [StructLayout(LayoutKind.Sequential)] public struct RC { public int L,T,R,B; }
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RC r);
  public static Bitmap Shot(IntPtr h){ RC r; GetWindowRect(h, out r);
    int w = r.R - r.L, ht = r.B - r.T; if (w <= 0 || ht <= 0) return null;
    var bmp = new Bitmap(w, ht); using (var g = Graphics.FromImage(bmp)) {
      IntPtr dc = g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); }
    return bmp; }
}
"@

$exe = Join-Path $RepoRoot 'bin\cindylooper.exe'
$ini = Join-Path $RepoRoot 'bin\cindylooper.ini'
$work = Join-Path $PSScriptRoot 'out'
if (-not (Test-Path $work)) { New-Item -ItemType Directory -Path $work | Out-Null }

$fail = 0
function Check([string]$name, [bool]$ok, [string]$got) {
  if ($ok) { Write-Output ("  OK   {0}: {1}" -f $name, $got) }
  else { Write-Output ("  FAIL {0}: {1}" -f $name, $got); $script:fail++ }
}

# Il puntatore lontano da tutto, tra una prova e l'altra: il palloncino deve
# spegnersi prima di passare al controllo successivo.
function Park-Mouse { [void][T2]::SetCursorPos(4, 4); Start-Sleep -Milliseconds 700 }

# Muove il mouse sul controllo e aspetta il palloncino: restituisce il suo testo,
# oppure '@fuori' se il puntatore non e' dove la sonda lo aveva messo (il mouse
# vero di chi prova si mescola alla prova e la rende inutile).
# Il palloncino alla windows 95 nasce quando il puntatore si FERMA: muoverlo di
# continuo, pure di un pixel, lo fa ripartire da capo e non esce mai. La sonda
# quindi posa la punta sul controllo e la lascia stare, riappoggiandola solo se
# il mouse vero di chi usa il pc la sposta via.
function Read-Tip([uint32]$procId_, [IntPtr]$ctl, [int]$ms) {
  $c = [T2]::Center($ctl)
  [void][T2]::SetCursorPos($c[0], $c[1])
  $deadline = (Get-Date).AddMilliseconds($ms)
  $dev = 0
  while ((Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 180
    $tip = [T2]::Find($procId_, 'tooltips_class32')
    if ($tip -ne [IntPtr]::Zero) { $t = [T2]::SendText($tip); if (-not $t) { $t = [T2]::Txt($tip) }; if ($t) { return $t } }
    $cur = [T2]::Cur() -split ','
    if ([math]::Abs([int]$cur[0] - $c[0]) -gt 6 -or [math]::Abs([int]$cur[1] - $c[1]) -gt 6) {
      $dev++
      if ($dev -ge 3) { return '@fuori' }
      [void][T2]::SetCursorPos($c[0], $c[1])
    }
  }
  return ''
}

# Il palloncino deve anche dipingersi: restituisce chiari/scuri/letti, o il motivo
# per cui la superficie non si e' potuta misurare.
function Get-TipPaint([uint32]$procId_) {
  $tip = [T2]::Find($procId_, 'tooltips_class32')
  if ($tip -eq [IntPtr]::Zero) { return 'senza finestra' }
  $bmp = [T4]::Shot($tip)
  if (-not $bmp) { return 'senza superficie' }
  $light = 0; $dark = 0; $n = 0
  for ($y = 1; $y -lt $bmp.Height; $y += 2) { for ($x = 1; $x -lt $bmp.Width; $x += 2) {
    $px = $bmp.GetPixel($x, $y); $lum = ($px.R + $px.G + $px.B) / 3; $n++
    if ($lum -gt 190) { $light++ } elseif ($lum -lt 120) { $dark++ } } }
  $bmp.Dispose()
  return ('{0}/{1}/{2}' -f $light, $dark, $n)
}
function Test-Paint([string]$p) {
  if ($p -notmatch '^(\d+)/(\d+)/(\d+)$') { return $false }
  return ([int]$Matches[1] * 5 -gt [int]$Matches[3] * 3) -and ([int]$Matches[2] * 50 -gt [int]$Matches[3])
}

function Hover([string]$name, [int]$id, [string]$expect, [IntPtr]$hwnd, [uint32]$procId) {
  Park-Mouse
  $ctl = [T2]::GetDlgItem($hwnd, $id)
  if ($ctl -eq [IntPtr]::Zero) { Check $name $false "id $id non c'e'"; return }
  if (-not [T2]::IsWindowVisible($ctl)) { Write-Output ("  SKIP {0}: id=$id nascosto, il puntatore non puo' capitarci sopra" -f $name); return }
  $over = [T2]::Over($ctl)
  $sopra = ''
  if ($over -ne $ctl) { $sopra = " (sopra " + [T2]::Cls($over) + " id " + [T2]::IdOf($over) + ")" }
  $txt = Read-Tip $procId $ctl 4000
  if ($txt -eq '@fuori') { Check $name $false "id=$id il mouse e' altrove, prova nulla"; return }
  # Il testo da solo non basta: un palloncino che non si dipinge ha comunque la
  # sua stringa. Si misura la superficie, chiara col testo scuro.
  $paint = if ($txt) { Get-TipPaint $procId } else { 'nessun testo' }
  Check $name (($txt -and ($txt -match [regex]::Escape($expect))) -and (Test-Paint $paint)) ("id=$id attivo=" + [T2]::Enabled($ctl) + $sopra + " dipinto=" + $paint + " '" + $txt + "'")
}

# La guida al primo avvio compare senza ini: per vederla si mette da parte la
# sua memoria, che viene ridata indietro alla fine.
$bak = Join-Path $work 'cindylooper.ini.bak.tooltip'
if (Test-Path $ini) { Copy-Item $ini $bak -Force }
$hidden = $null
if (Test-Path $ini) { $hidden = Join-Path $work 'cindylooper.ini.hidden'; Move-Item $ini $hidden -Force
  Write-Output "ini messo da parte per il test" }
function Restore-Ini {
  if ($hidden -and (Test-Path $hidden)) { Move-Item $hidden $ini -Force; Write-Output "ini ripristinato" }
}

$p = Start-Process -FilePath $exe -PassThru
$procId = [uint32]$p.Id
$h = [IntPtr]::Zero
for ($try = 0; $try -lt 30 -and $h -eq [IntPtr]::Zero; $try++) {
  Start-Sleep -Milliseconds 250
  $h = [T2]::Find($procId, 'CindyLooperMain')
}
if ($h -eq [IntPtr]::Zero) { Write-Output 'FAIL: main window not found'; Restore-Ini
  Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue; exit 1 }

# --------------------------------------------------------------- la guida iniziale
$sp = [IntPtr]::Zero
for ($try = 0; $try -lt 20 -and $sp -eq [IntPtr]::Zero; $try++) {
  Start-Sleep -Milliseconds 250
  $sp = [T2]::Find($procId, 'CindyLooperSplash')
}
if ($sp -ne [IntPtr]::Zero) {
  [T2]::Lift($sp)
  Start-Sleep -Milliseconds 300
  Hover 'guida: Ho capito ha la sua spiegazione' 2101 'Chiude la guida' $sp $procId
  [void][T2]::SendMessageW([T2]::GetDlgItem($sp, 2101), 0xF5, [IntPtr]::Zero, [IntPtr]::Zero)   # BM_CLICK
  Start-Sleep -Milliseconds 500
} else { Write-Output "  (nessuna guida: l'ini era gia' vista)" }

# ------------------------------------------------------- Opzioni audio, se aperta
# Senza ini il programma apre anche le opzioni da solo: si provano li' i suoi
# controlli e poi si chiude, cosi' la colonna di sinistra resta libera.
$o = [T2]::Find($procId, 'CindyLooperOptions')
function Test-Options([IntPtr]$o, [uint32]$procId) {
  [T2]::Lift($o)
  Start-Sleep -Milliseconds 300
  foreach ($pair in @(
      @(2001, 'driver ASIO trovati'), @(2009, 'pannello del driver'), @(2002, 'registratore legge'),
      @(2003, 'mix di tutte le piste'), @(2004, 'scarta la griglia'), @(2005, 'prima senti la voce'),
      @(2011, 'ridisegnano i livelli'), @(2012, 'driver che trasforma'), @(2006, 'partito davvero'),
      @(2010, 'Applica le scelte'), @(2007, 'senza applicare'))) {
    $ctl = [T2]::GetDlgItem($o, $pair[0])
    if ($ctl -eq [IntPtr]::Zero) { Check "opzioni id $($pair[0])" $false "non c'e'"; continue }
    if (-not [T2]::IsWindowVisible($ctl)) { Write-Output ("  SKIP opzioni: id $($pair[0]) nascosto"); continue }
    Park-Mouse
    $over = [T2]::Over($ctl)
    $sopra = ''
    if ($over -ne $ctl) { $sopra = " (sopra " + [T2]::Cls($over) + " id " + [T2]::IdOf($over) + ")" }
    $txt = Read-Tip $procId $ctl 3000
    $paint = if ($txt) { Get-TipPaint $procId } else { 'nessun testo' }
    Check "opzioni: id $($pair[0])" ($txt -and ($txt -match [regex]::Escape($pair[1])) -and (Test-Paint $paint)) ($sopra + " dipinto=" + $paint + " '" + $txt + "'")
  }
  [void][T2]::SendMessageW([T2]::GetDlgItem($o, 2007), 0xF5, [IntPtr]::Zero, [IntPtr]::Zero)  # Chiudi
  Start-Sleep -Milliseconds 400
}
if ($o -ne [IntPtr]::Zero) { Test-Options $o $procId } else { Write-Output '  (opzioni non aperta dal programma)' }

# ------------------------------------------------------------ la colonna di sinistra
# In alto a sinistra, con il bordo di sotto lontano dal fondo dello schermo: il
# pannello del sequencer apre la finestra verso il basso e li' sotto il palloncino
# deve avere lo spazio per uscire.
[T2]::SetWindowPos($h, [IntPtr](-1), 40, 20, 0, 0, 0x0001 -bor 0x0200) | Out-Null
[T2]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 500

Hover 'AVVIA'            1002 'streaming del driver' $h $procId
Hover 'Opzioni audio'    1001 'Driver ASIO'          $h $procId
Hover 'Importa progetto' 1007 'progetto salvato'     $h $procId
Hover 'Esporta progetto' 1006 'file .json'           $h $procId
Hover 'guida ?'          1008 'primi passi'          $h $procId
Hover 'display'          1010 'Misura e battito'     $h $procId
Hover 'readout sessione' 1004 'BPM, battute'         $h $procId
Hover 'riga Sessione'    1003 'Che cosa sta facendo' $h $procId

# ---------------------------------------------------------------- pannello tempo
Hover 'casella BPM'      2013 'due decimali'         $h $procId
Hover 'TAP'              2014 'media degli ultimi'   $h $procId
Hover 'Beat'             2015 'nota che porta'       $h $procId
Hover 'selettore pista'  2080 'Mostra i parametri della pista 1' $h $procId
Hover 'Partenza'         2120 'FADE IN'              $h $procId
Hover 'Arresto'          2121 'in dissolvenza'       $h $procId
Hover 'Azione Rec (ordine)' 4401 'pulsante rotondo'  $h $procId
Hover 'Azione Rec (confine)' 4401 'confine del giro'  $h $procId
Hover 'Loop sync'        2124 'capo del loop'        $h $procId
Hover 'Reverse'          2122 'ultimo campione'      $h $procId
Hover 'One shot'         2123 'una volta sola'       $h $procId
Hover 'Avvio di gruppo'  2061 'TUTTI AVVIA'          $h $procId
# ------------------------------------------------------------------- il pannello
# Il registro non sta piu' sulla finestra: la chiave "Pannello" apre la banda dockata
# sotto le due colonne e li' stanno i suoi controlli.  Il palloncino di una finestra
# figlia deve comunque uscire, perche' il possessore della nota e' la finestra vera.
Hover 'Sequencer: chiave pannello' 2153 'Apre e chiude il pannello' $h $procId
[void][T2]::SendMessageW([T2]::GetDlgItem($h, 2153), 0xF5, [IntPtr]::Zero, [IntPtr]::Zero)   # BM_CLICK
Start-Sleep -Milliseconds 600
$dock = [T2]::Child($h, 'CindyLooperDock')
Check "il pannello si e' aperto" ($dock -ne [IntPtr]::Zero) ('hwnd=' + $dock)
if ($dock -ne [IntPtr]::Zero) {
  Hover 'Sequencer: Registra'   2150 'luce al registro'  $dock $procId
  Hover 'Sequencer: Riproduci'  2151 'mette prima il mixer in silenzio' $dock $procId
  Hover 'Sequencer: riga'       2152 'Quanti gesti'      $dock $procId
} else {
  Check 'Sequencer: Registra' $false 'pannello chiuso, niente da sorvolare'
}

# -------------------------------------------------------------------- le strisce
foreach ($i in 0..7) {
  $num = $i + 1
  Hover "pista ${num}: tasto rotondo" (3000 + $i) "Pista $num" $h $procId
}
Hover 'pista 3: STOP'   3052 'due secondi'          $h $procId
Hover 'pista 3: UNDO'   3062 'ultimo take'          $h $procId
Hover 'pista 3: fader'  3202 'Volume della pista 3' $h $procId

# ----------------------------------------------------------------------- master
Hover 'Master fader' 3701 'uscita generale' $h $procId
Hover 'Master meter' 3700 'Livello del mix' $h $procId

# ------------------------------------------------- Opzioni audio aperta da noi
[void][T2]::SendMessageW([T2]::GetDlgItem($h, 1001), 0xF5, [IntPtr]::Zero, [IntPtr]::Zero)  # BM_CLICK
Start-Sleep -Milliseconds 800
$o2 = [T2]::Find($procId, 'CindyLooperOptions')
Check 'finestra Opzioni aperta' ($o2 -ne [IntPtr]::Zero) ('hwnd=' + $o2)
if ($o2 -ne [IntPtr]::Zero) { Test-Options $o2 $procId }

# Un controllo spento non deve prendere in giro: il palloncino deve esserci lo
# stesso, perche' su questa finestra la griglia si accende solo con un tempo.
Park-Mouse
$all = [T2]::GetDlgItem($h, 1009)
$alive = [T2]::Enabled($all)
$txt = Read-Tip $procId $all 2500
Write-Output ("  INFO TUTTI AVVIA (spento=" + (-not $alive) + "): '" + $txt + "'")

Park-Mouse
Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
Restore-Ini

if ($fail -eq 0) { Write-Output '==> tooltip: tutto ok'; exit 0 }
Write-Output "==> FAIL: $fail checks"; exit 1
