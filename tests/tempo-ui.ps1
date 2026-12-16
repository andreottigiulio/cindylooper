<#
  Drives the "Tempo sessione" panel that lives on the main window (it used to be
  inside Opzioni audio) and checks the value reaches the engine, the ini and the
  loop readout. Also covers what hangs under the groove: the per-track mute key and
  the sequencer row that counts the gestures. Saves a screenshot of the window so
  the layout can be eyeballed without clicking by hand.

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
  [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetWindowTextW(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll", CharSet=CharSet.Ansi, EntryPoint="SendMessage")] public static extern IntPtr SendA(IntPtr h, uint m, IntPtr w, StringBuilder l);
  [DllImport("user32.dll")] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
  // A NULL key empties a whole section, which is how the run gets factory timing.
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode)] public static extern bool
    WritePrivateProfileStringW(string sec, string key, string val, string path);
  public static IntPtr Find(uint pid, string cls){ IntPtr f=IntPtr.Zero;
    EnumWindows((h,l)=>{ uint p; GetWindowThreadProcessId(h,out p); if(p!=pid||!IsWindowVisible(h)) return true;
      var sb=new StringBuilder(256); GetClassNameW(h,sb,256); if(sb.ToString()==cls){f=h;return false;} return true;},IntPtr.Zero); return f;}
  public static string Txt(IntPtr h){ if(h==IntPtr.Zero) return "<null>"; var sb=new StringBuilder(1024); GetWindowTextW(h,sb,sb.Capacity); return sb.ToString();}
  public static void Cmd(IntPtr h,int id){ SendMessageW(h,0x111,(IntPtr)id,IntPtr.Zero); }   // WM_COMMAND BN_CLICKED
  // A real mouse click on a checkbox: BM_CLICK also raises BN_CLICKED, which
  // WM_COMMAND alone does not for a control the user never touched.
  public static void Click(IntPtr c){ if(c!=IntPtr.Zero) SendMessageW(c,0xF5,IntPtr.Zero,IntPtr.Zero); } // BM_CLICK
  public static bool Enabled(IntPtr h){ return h!=IntPtr.Zero && IsWindowEnabled(h); }
  // CB_SETCURSEL alone is silent, so a picker test has to raise the notification
  // the real mouse pick would send (code 1 = CBN_SELCHANGE).
  public static void Sel(IntPtr parent,IntPtr cmb,int id,int i){
    SendMessageW(cmb,0x14E,(IntPtr)i,IntPtr.Zero);
    SendMessageW(parent,0x111,(IntPtr)(int)((1<<16)|(uint)(ushort)id),cmb); }
  public static int Items(IntPtr cmb){ return (int)SendMessageW(cmb,0x146,IntPtr.Zero,IntPtr.Zero); } // CB_GETCOUNT
  public static string Item(IntPtr cmb,int i){ var sb=new StringBuilder(64); SendA(cmb,0x148,(IntPtr)i,sb); return sb.ToString(); } // CB_GETLBTEXT
  public static int CurSel(IntPtr cmb){ return (int)SendMessageW(cmb,0x147,IntPtr.Zero,IntPtr.Zero); }
  public static int GetCheck(IntPtr c){ return c==IntPtr.Zero ? -1 : (int)SendMessageW(c,0xF0,IntPtr.Zero,IntPtr.Zero); } // BM_GETCHECK
  // GWL_STYLE, to tell a latching key (BS_PUSHLIKE + BS_AUTOCHECKBOX) from a plain
  // checkbox or a momentary button: the look and the hold come from those bits.
  [DllImport("user32.dll", EntryPoint="GetWindowLongW")] public static extern int GetWindowLong(IntPtr h, int idx);
  public static int Style(IntPtr h){ return h==IntPtr.Zero ? 0 : GetWindowLong(h,-16); }
  // The mixer keys are read in the message loop, so a probe has to put a real
  // WM_KEYDOWN in the queue and let it drain: SendMessage straight to the
  // window would skip the path the keyboard of the user goes through.
  [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h,uint m,IntPtr w,IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  public static void Key(IntPtr h,int vk,int repeat){
    PostMessageW(h,0x100,(IntPtr)vk,(IntPtr)(repeat<<30)); } // WM_KEYDOWN
  public static string Cls(IntPtr h){ var sb=new StringBuilder(64); GetClassNameW(h,sb,64); return sb.ToString(); }
  // Il pannello del sequencer e' un figlio della finestra, non una finestra sua:
  // EnumWindows non lo vede, e GetDlgItem della main non trova le sue chiavi.
  [DllImport("user32.dll")] public static extern bool EnumChildWindows(IntPtr p, EnumWindowsProc cb, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr GetParent(IntPtr h);
  public static IntPtr Child(IntPtr parent, string cls){ IntPtr f=IntPtr.Zero;
    EnumChildWindows(parent,(c,l)=>{ var n=new StringBuilder(64); GetClassNameW(c,n,64);
      if(n.ToString()==cls && IsWindowVisible(c)){f=c;return false;} return true;},IntPtr.Zero); return f;}
  public static int[] Box(IntPtr h){ RECT r; GetWindowRect(h,out r); return new int[]{r.L,r.T,r.R,r.B}; }
  // The tempo box is an edit with a format filter, so a probe has to type the way
  // a person does: EM_SETSEL to pick what to replace, WM_CHAR one glyph at a time
  // through the filter, VK_RETURN to hand it over.
  [DllImport("user32.dll")] public static extern bool SetFocus(IntPtr h);
  public static void SelectAll(IntPtr c){ SendMessageW(c,0x00B1,IntPtr.Zero,(IntPtr)(-1)); } // EM_SETSEL
  public static void TypeStr(IntPtr c,string s){
    foreach(char ch in s) SendMessageW(c,0x0102,(IntPtr)(int)ch,IntPtr.Zero); }      // WM_CHAR
  public static void EnterKey(IntPtr c){ SendMessageW(c,0x0100,(IntPtr)13,IntPtr.Zero); } // VK_RETURN
  public static void Wipe(IntPtr c){ SelectAll(c); SendMessageW(c,0x0303,IntPtr.Zero,IntPtr.Zero); } // WM_CLEAR
  // Il centro di un controllo nello spazio della finestra: il saggio di colore
  // deve seguire il rect del controllo, non un offset di pixel fisso.
  public static int CenterX(IntPtr parent, int id){
    IntPtr c = GetDlgItem(parent, id); if (c == IntPtr.Zero) return -1;
    RECT cr; GetWindowRect(c, out cr); RECT pr; GetWindowRect(parent, out pr);
    return (cr.L + cr.R)/2 - pr.L; }
  public static int CenterY(IntPtr parent, int id){
    IntPtr c = GetDlgItem(parent, id); if (c == IntPtr.Zero) return -1;
    RECT cr; GetWindowRect(c, out cr); RECT pr; GetWindowRect(parent, out pr);
    return (cr.T + cr.B)/2 - pr.T; }
  // I bordi nello spazio dello schermo: servono a dire che una riga sta davvero
  // sotto un'altra, senza indovinare altezze di pixel.
  public static int Top(IntPtr parent, int id){
    IntPtr c = GetDlgItem(parent, id); if (c == IntPtr.Zero) return -1;
    RECT cr; GetWindowRect(c, out cr); return cr.T; }
  public static int Bottom(IntPtr parent, int id){
    IntPtr c = GetDlgItem(parent, id); if (c == IntPtr.Zero) return -1;
    RECT cr; GetWindowRect(c, out cr); return cr.B; }
  public static Bitmap Grab(IntPtr h){ RECT r; GetWindowRect(h,out r); int w=r.R-r.L, hh=r.B-r.T;
    var bmp=new Bitmap(w,hh,PixelFormat.Format32bppArgb); using(Graphics g=Graphics.FromImage(bmp)){ IntPtr dc=g.GetHdc(); PrintWindow(h,dc,2); g.ReleaseHdc(dc);} return bmp; }
}
"@

# GetWindowText is documented not to read a control owned by another process, and
# for this EDIT it really does answer empty while WM_GETTEXTLENGTH reports the
# digits, so the box is read through UI Automation; statics and combos keep
# [W2]::Txt. Asking the element for its ValuePattern is what makes the bridge
# resolve the text (a bare Current.Name answers with the label of the panel), and
# the name read afterwards is the same text.
Add-Type -ReferencedAssemblies UIAutomationClient, UIAutomationTypes @"
using System;using System.Windows.Automation;
public class W4 {
  public static string Name(IntPtr h){
    if (h == IntPtr.Zero) return "<null>";
    try {
      AutomationElement el = AutomationElement.FromHandle(h);
      if (el == null) return "<nil>";
      try { return ((ValuePattern) el.GetCurrentPattern(ValuePattern.Pattern)).Current.Value; }
      catch { return el.Current.Name; }
    }
    catch (Exception e) { return "<eccezione: " + e.GetType().Name + ">"; }
  }
}
"@

$exe = Join-Path $RepoRoot 'bin\cindylooper.exe'
$ini = Join-Path $RepoRoot 'bin\cindylooper.ini'
$work = Join-Path $PSScriptRoot 'out'
if (-not (Test-Path $work)) { New-Item -ItemType Directory -Path $work | Out-Null }

function Dump-State([string]$label) {
  Write-Output "=== $label"
  if (Test-Path $ini) {
    Get-Content $ini | Select-String -Pattern '^\[|Bpm|Beat|Loop|Quantize|CountIn|Fade|RecAction|Channel|Metronome' | ForEach-Object { Write-Output ("  " + $_.Line) }
  } else { Write-Output "  (no ini)" }
}

$fail = 0
function Check([string]$name, [bool]$ok, [string]$got) {
  if ($ok) { Write-Output ("  OK   {0}: {1}" -f $name, $got) }
  else { Write-Output ("  FAIL {0}: {1}" -f $name, $got); $script:fail++ }
}

# Quante strisce ci sono davvero sulla finestra (il pulsante rotondo di ognuna).
function StripCount([IntPtr]$hwnd) { $n = 0; for ($i = 0; $i -lt 8; $i++) {
  if ([W2]::GetDlgItem($hwnd, 3000 + $i) -ne [IntPtr]::Zero) { $n++ } }; $n }

Dump-State "before"

# The test rewrites tempo, grid and channel counts, so keep his real config and
# put it back whatever happens.
$bak = Join-Path $work 'cindylooper.ini.bak'
if (Test-Path $ini) { Copy-Item $ini $bak -Force }
# The panel assertions describe the factory state, so the run starts from it:
# only [Timing] is wiped, his driver and indicator settings stay untouched.
if (Test-Path $ini) {
  # [NullString]::Value, not $null: PowerShell turns $null into an empty string
  # for a P/Invoke string parameter and the API then deletes nothing at all.
  [void][W2]::WritePrivateProfileStringW('Timing', [NullString]::Value, [NullString]::Value, $ini)
  Write-Output "sezione [Timing] azzerata per il test"
}
function Restore-Ini {
  if (Test-Path $bak) { Copy-Item $bak $ini -Force; Write-Output "ini ripristinato da $bak" }
}

$p = Start-Process -FilePath $exe -PassThru
$h = [IntPtr]::Zero
for ($try = 0; $try -lt 20 -and $h -eq [IntPtr]::Zero; $try++) {
  Start-Sleep -Milliseconds 250
  $h = [W2]::Find([uint32]$p.Id, "CindyLooperMain")
}
if ($h -eq [IntPtr]::Zero) { Write-Output "FAIL: main window not found"; Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue; exit 1 }

# The timing panel must be on the main window now, not in the options dialog.
# 2013 is the tempo box, an edit rather than a combo, so it is asked for its text
# instead of a list selection.
foreach ($id in 2014,2015,2016,2017,2018,2019) {
  $c = [W2]::GetDlgItem($h, $id)
  $sel = [W2]::CurSel($c)
  $label = if ($c -eq [IntPtr]::Zero -or $sel -lt 0) { [W2]::Txt($c) } else { [W2]::Item($c, $sel) }
  Check ("main id $id present") ($c -ne [IntPtr]::Zero) ("sel=$sel '$label'")
}

# ------------------------------------------------------------ il BPM non definito
# A fresh session has no tempo, which the panel has to say instead of pretending
# a number: a text box, empty, and every control that counts bars greyed out.
$tempoCtl = [W2]::GetDlgItem($h, 2013)
Check "tempo: casella di testo" (([W2]::Cls($tempoCtl) -eq 'Edit')) ("classe='" + [W2]::Cls($tempoCtl) + "'")
Check "tempo: vuota all'avvio" (([W4]::Name($tempoCtl) -eq '')) ("testo='" + [W4]::Name($tempoCtl) + "'")
$loopFree = [W2]::Txt([W2]::GetDlgItem($h, 1004))
Check "readout: BPM non definito" ($loopFree -match 'BPM non definito') ("'" + $loopFree + "'")
$posFree = [W2]::Txt([W2]::GetDlgItem($h, 1010))
Check "display: BPM non definito" ($posFree -match 'BPM non definito') ("'" + $posFree + "'")
$greyed = @()
foreach ($id in 2016,2017,2018,2019,2100,2130,2020,1009) {
  if ([W2]::Enabled([W2]::GetDlgItem($h, $id))) { $greyed += $id }
}
Check "senza BPM tutto cio' che conta battute e' spento" ($greyed.Count -eq 0) ("attivi: " + ($greyed -join ','))
Check "Beat resta attivo" ([W2]::Enabled([W2]::GetDlgItem($h, 2015))) ("attivo=" + [W2]::Enabled([W2]::GetDlgItem($h, 2015)))
Check "TAP resta attivo" ([W2]::Enabled([W2]::GetDlgItem($h, 2014))) ("attivo=" + [W2]::Enabled([W2]::GetDlgItem($h, 2014)))

# The filter, typed a character at a time. Each case starts from an empty box and
# waits, because every accepted keystroke raises EN_CHANGE and the app answers with a
# deferred rewrite of the box: typing into a number already normalized would test that
# rewrite instead of the filter. The probe cannot put the caret inside a control of
# another process (SetFocus only works on its own windows), so what it can see is the
# unfocused box; the digits a person types stay alone until Enter through the focused
# branch of SyncTempoEdit, and the accepted values are covered by the headless harness.
function Type-Tempo([string]$digits) {
  [W2]::Wipe($tempoCtl)
  Start-Sleep -Milliseconds 300
  [W2]::TypeStr($tempoCtl, $digits)
  Start-Sleep -Milliseconds 300
}
Type-Tempo '1a1'
Check "filtri: una lettera non entra" (([W4]::Name($tempoCtl) -eq '11')) ("testo='" + [W4]::Name($tempoCtl) + "'")
Type-Tempo '12.34.5'
Check "filtri: un secondo punto non entra" (([W4]::Name($tempoCtl) -eq '12.34')) ("testo='" + [W4]::Name($tempoCtl) + "'")
Type-Tempo '39.999'
Check "filtri: la terza cifra decimale non entra" (([W4]::Name($tempoCtl) -eq '39.99')) ("testo='" + [W4]::Name($tempoCtl) + "'")
# Leading zeros keep every prefix under 40, so nothing is a valid tempo and the box
# is free to grow to its six-character ceiling instead of being rewritten first.
Type-Tempo '0039999'
Check "filtri: la casella si ferma a sei caratteri" (([W4]::Name($tempoCtl) -eq '003999')) ("testo='" + [W4]::Name($tempoCtl) + "'")
# Out of range is refused when the box is handed over: the number that comes back is
# the one the session actually has, which after this wipe is none.
Type-Tempo '300'
[W2]::EnterKey($tempoCtl)
Start-Sleep -Milliseconds 250
Check "fuori da 40-250 viene rifiutato" (([W4]::Name($tempoCtl) -eq '')) ("testo='" + [W4]::Name($tempoCtl) + "'")
Check "il rifiuto lascia la sessione senza BPM" (([W2]::Txt([W2]::GetDlgItem($h, 1004)) -match 'BPM non definito')) ([W2]::Txt([W2]::GetDlgItem($h, 1004)))
# A single digit is not a tempo yet, two of them are, and the box answers with the
# two decimals the session now runs at.
Type-Tempo '9'
Check "una cifra sola non e' ancora un BPM" (([W2]::Txt([W2]::GetDlgItem($h, 1004)) -match 'BPM non definito') -and
  ([W4]::Name($tempoCtl) -eq '9')) ("testo='" + [W4]::Name($tempoCtl) + "'")
[W2]::TypeStr($tempoCtl, '7')
Start-Sleep -Milliseconds 250
Check "il BPM si applica mentre si scrive" (([W2]::Txt([W2]::GetDlgItem($h, 1004)) -match '97.00 BPM')) ([W2]::Txt([W2]::GetDlgItem($h, 1004)))
Check "la casella scrive due decimali" (([W4]::Name($tempoCtl) -eq '97.00')) ("testo='" + [W4]::Name($tempoCtl) + "'")
$unlocked = @()
foreach ($id in 2016,2017,2018,2019,2100,2130,2020) {
  if (-not [W2]::Enabled([W2]::GetDlgItem($h, $id))) { $unlocked += $id }
}
Check "col BPM i controlli a battute si accendono" ($unlocked.Count -eq 0) ("spenti: " + ($unlocked -join ','))
# Back to nothing: an empty box is the undefined state again, not a missing value.
[W2]::Wipe($tempoCtl)
Start-Sleep -Milliseconds 250
Check "la casella vuota toglie il BPM" (-not [W2]::Enabled([W2]::GetDlgItem($h, 2017))) ("attivo=" + [W2]::Enabled([W2]::GetDlgItem($h, 2017)))
Check "il readout torna non definito" (([W2]::Txt([W2]::GetDlgItem($h, 1004)) -match 'BPM non definito')) ([W2]::Txt([W2]::GetDlgItem($h, 1004)))
# 120 typed straight, so the rest of the run has the groove the checks below read.
[W2]::TypeStr($tempoCtl, '120')
[W2]::EnterKey($tempoCtl)
Start-Sleep -Milliseconds 250
Check "il BPM digitato resta in casella" (([W4]::Name($tempoCtl) -eq '120.00')) ("testo='" + [W4]::Name($tempoCtl) + "'")

# Le otto piste ci sono gia' all'avvio, senza aggiungere niente: la griglia le
# mostra tutte e sotto le strisce non c'e' piu' nessun pulsante.
Check "le piste sono otto" ((StripCount $h) -eq 8) ("piste=" + (StripCount $h))
Check "niente pulsante Aggiungi canale" ([W2]::GetDlgItem($h, 1005) -eq [IntPtr]::Zero) ("id 1005 presente")
Check "niente selettore UNDO globale" ([W2]::GetDlgItem($h, 4400) -eq [IntPtr]::Zero) ("id 4400 presente")
Check "ch1 measure combo" ([W2]::IsWindowVisible([W2]::GetDlgItem($h, 2020))) ("sel=" + [W2]::CurSel([W2]::GetDlgItem($h, 2020)))
Check "ch3 measure combo" ([W2]::IsWindowVisible([W2]::GetDlgItem($h, 2022))) ("sel=" + [W2]::CurSel([W2]::GetDlgItem($h, 2022)))
Check "ch8 measure combo" ([W2]::IsWindowVisible([W2]::GetDlgItem($h, 2027))) ("sel=" + [W2]::CurSel([W2]::GetDlgItem($h, 2027)))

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

# TAP tempo: five clicks 500 ms apart = 120 BPM. Cmd is a synchronous
# SendMessage, so sleeping 500 ms after each click adds the handler's own time
# to the interval and the tap drifts to ~109 BPM. Anchor the clicks to absolute
# deadlines instead.
$tap0 = Get-Date
1..5 | ForEach-Object {
  [W2]::Cmd($h, 2014)
  $wait = [int](($tap0.AddMilliseconds(500 * $_)) - (Get-Date)).TotalMilliseconds
  if ($wait -gt 0) { Start-Sleep -Milliseconds $wait }
}
Start-Sleep -Milliseconds 400

# --- Avvio di gruppo: TUTTI + All Start + Start Mode -----------------------
$allBtn = [W2]::GetDlgItem($h, 1009)
$allOn = [W2]::Enabled($allBtn)
$posTxt = [W2]::Txt([W2]::GetDlgItem($h, 1010))
Check "pulsante TUTTI presente" ($allBtn -ne [IntPtr]::Zero) ("attivo=" + $allOn)
Check "readout misura/tempo" ($posTxt -ne '') $posTxt
# The button is only useful with a running stream, and the readout says when it
# is not running: the two must agree or one of them lies.
Check "TUTTI e readout coerenti" ($allOn -eq ($posTxt -notmatch 'Streaming fermo')) ("attivo=" + $allOn + " readout='" + $posTxt + "'")

for ($i = 0; $i -lt 8; $i++) {
  $chk = [W2]::GetDlgItem($h, 2060 + $i)
  $tab = [W2]::GetDlgItem($h, 2080 + $i)
  $want = $true   # otto piste dall'avvio: tutti gli slot della griglia esistono
  Check ("slot " + ($i + 1) + " avvio di gruppo + selettore") ($chk -ne [IntPtr]::Zero -and $tab -ne [IntPtr]::Zero -and
    ([W2]::IsWindowVisible($chk) -eq $want) -and ([W2]::IsWindowVisible($tab) -eq $want))
    ("all=" + [W2]::IsWindowVisible($chk) + " tab=" + [W2]::IsWindowVisible($tab) + " etichetta='" + [W2]::Txt($tab) + "'")
}

# ---------------------------------------------------------------- la striscia
# The unit has two buttons and one fader per track; this mixer adds the undo and
# the mute of that track, so the set of controls on a strip is fixed and nothing
# else may appear on it. The id 3080 is listed: a free slot after the mute, where
# a stray control (a redo, say) must not grow back.
$extra = @()
foreach ($id in @(3080,3100,3300,3400,3500,3800,3900,4000,4100)) {
  if ([W2]::GetDlgItem($h, $id) -ne [IntPtr]::Zero) { $extra += $id }
}
Check "nessun altro controllo per canale" ($extra.Count -eq 0) ("rimasti: " + ($extra -join ','))
for ($i = 0; $i -lt 8; $i++) {
  $b = [W2]::GetDlgItem($h, 3000 + $i)
  $s = [W2]::GetDlgItem($h, 3050 + $i)
  $u = [W2]::GetDlgItem($h, 3060 + $i)
  $m = [W2]::GetDlgItem($h, 3070 + $i)
  Check ("tasto rotondo ch" + ($i + 1)) ([W2]::Cls($b) -eq 'CindyLooperTrackBtn') ("classe='" + [W2]::Cls($b) + "'")
  Check ("tasto stop ch" + ($i + 1)) ([W2]::Cls($s) -eq 'CindyLooperStopBtn') ("classe='" + [W2]::Cls($s) + "'")
  Check ("tasto undo ch" + ($i + 1)) ([W2]::Cls($u) -eq 'CindyLooperUndoBtn') ("classe='" + [W2]::Cls($u) + "'")
  Check ("tasto muto ch" + ($i + 1)) ([W2]::Cls($m) -eq 'CindyLooperMuteBtn') ("classe='" + [W2]::Cls($m) + "'")
  $sx = [W2]::CenterX($h, 3050 + $i); $ux = [W2]::CenterX($h, 3060 + $i)
  $mx = [W2]::CenterX($h, 3070 + $i)
  $fx = [W2]::CenterX($h, 3200 + $i)
  $uy = [W2]::CenterY($h, 3060 + $i); $fy = [W2]::CenterY($h, 3200 + $i)
  $my = [W2]::CenterY($h, 3070 + $i)
  # L'ordine chiesto: rotondo, stop, undo, muto, poi lo slider del volume.
  Check ("undo dopo lo stop ch" + ($i + 1)) ($ux -gt $sx) ("x=" + $ux + " contro " + $sx)
  Check ("muto dopo undo ch" + ($i + 1)) ($mx -gt $ux) ("x=" + $mx + " contro " + $ux)
  Check ("slider dopo muto ch" + ($i + 1)) ($fx -gt $mx) ("x=" + $fx + " contro " + $mx)
  # Il tasto sta sull'asse dello slider, non sopra o sotto la striscia.
  Check ("undo centrato sullo slider ch" + ($i + 1)) ([Math]::Abs($uy - $fy) -le 2) ("y=" + $uy + " contro " + $fy)
  Check ("muto centrato sullo slider ch" + ($i + 1)) ([Math]::Abs($my - $fy) -le 2) ("y=" + $my + " contro " + $fy)
  $rd = [W2]::Txt([W2]::GetDlgItem($h, 4200 + $i))
  Check ("readout ch" + ($i + 1)) ($rd -eq 'Traccia vuota') ("'" + $rd + "'")
}

# Senza presa la storia e vuota: il tasto si disegna a riposo, cioe' la faccia
# del kit scolorita (Disabled di button_back #5B5B5B = 91*0.72 = 66). Un tasto
# pronto si disegnerebbe a 91, quindi il valore misura davvero il riposo.
$shotHist = [W2]::Grab($h)
$pxRest = $shotHist.GetPixel([W2]::CenterX($h, 3060) - 8, [W2]::CenterY($h, 3060))
$restDetail = "rgb=" + $pxRest.R + "," + $pxRest.G + "," + $pxRest.B
Check "undo a riposo sulla traccia vuota" ([Math]::Abs($pxRest.R - 66) -le 4 -and
  [Math]::Abs($pxRest.G - 66) -le 4 -and [Math]::Abs($pxRest.B - 66) -le 4) $restDetail
$shotHist.Dispose()

# An arrested track has a dark LED: the kit paints it with stand_by_selection_back
# (#646464), while an armed one would carry a track colour. Sampled above the
# play/record marking, so the colour has to come out of the painted button.
$shot = [W2]::Grab($h)
$px = $shot.GetPixel([W2]::CenterX($h, 3000), [W2]::CenterY($h, 3000) - 12)
Check "LED spento sulla traccia vuota" ([Math]::Abs($px.R - 100) -le 4 -and
  [Math]::Abs($px.G - 100) -le 4 -and [Math]::Abs($px.B - 100) -le 4) ("rgb=" + $px.R + "," + $px.G + "," + $px.B)
$shot.Dispose()

# ------------------------------------------------------- il muto, premuto davvero
# The mute has to answer to the key of the fourth row, not only to the mouse, and
# it has to say what it did in the language of the kit: a control at rest carries
# button_back (#5B5B5B of the default suit = 91), an armed one carries
# selected_button_back (#DA602D). The same suit assumption the two checks above
# make with 66 and 100.
$shotRest = [W2]::Grab($h)
$pxMuteRest = $shotRest.GetPixel([W2]::CenterX($h, 3070) - 8, [W2]::CenterY($h, 3070))
$shotRest.Dispose()
Check "muto a riposo ha la faccia di un controllo" ([Math]::Abs($pxMuteRest.R - 91) -le 4 -and
  [Math]::Abs($pxMuteRest.G - 91) -le 4 -and [Math]::Abs($pxMuteRest.B - 91) -le 4)
  ("rgb=" + $pxMuteRest.R + "," + $pxMuteRest.G + "," + $pxMuteRest.B)

[W2]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 300
[W2]::Key($h, 0x5A, 0); Start-Sleep -Milliseconds 500        # 'Z'
$rdZ = [W2]::Txt([W2]::GetDlgItem($h, 4200))
Check "Z zittisce la pista 1" ($rdZ -like '*in muto*') ("readout='" + $rdZ + "'")
$shotArm = [W2]::Grab($h)
$pxMuteArm = $shotArm.GetPixel([W2]::CenterX($h, 3070) - 8, [W2]::CenterY($h, 3070))
$shotArm.Dispose()
Check "il tasto armato prende l'accento" ([Math]::Abs($pxMuteArm.R - 218) -le 6 -and
  [Math]::Abs($pxMuteArm.G - 96) -le 6 -and [Math]::Abs($pxMuteArm.B - 45) -le 6) ("rgb=" + $pxMuteArm.R + "," + $pxMuteArm.G + "," + $pxMuteArm.B)
# Held down, the key must not chatter: auto-repeat is the message queue, not a
# person asking for the track back.
[W2]::Key($h, 0x5A, 1); Start-Sleep -Milliseconds 500
Check "Z tenuta giu' non la rimette a sentire" ([W2]::Txt([W2]::GetDlgItem($h, 4200)) -like '*in muto*')
[W2]::Key($h, 0x5A, 0); Start-Sleep -Milliseconds 500
Check "ripremuta, la scritta torna pulita" ([W2]::Txt([W2]::GetDlgItem($h, 4200)) -eq 'Traccia vuota')
  ("readout='" + [W2]::Txt([W2]::GetDlgItem($h, 4200)) + "'")

# Il selettore globale non c'e' piu': l'Undo vive sul pulsante di ogni striscia,
# quindi sotto le piste non resta niente da armare.
Check "nessun selettore UNDO sotto le piste" ([W2]::GetDlgItem($h, 4400) -eq [IntPtr]::Zero) ("id 4400")
Check "nessun pulsante Aggiungi canale" ([W2]::GetDlgItem($h, 1005) -eq [IntPtr]::Zero) ("id 1005")

# ------------------------------------------------------------------ il metronomo
# He asked for a key, not a checkbox: press it and it stays down with the click
# running, press it again and it lets go. That is BS_AUTOCHECKBOX (3) carrying
# BS_PUSHLIKE (0x1000), the same feel the channel selector uses.
$meta = [W2]::GetDlgItem($h, 2130)
Check "tasto metronomo presente" ($meta -ne [IntPtr]::Zero) ("classe='" + [W2]::Cls($meta) + "' testo='" + [W2]::Txt($meta) + "'")
$ms = [W2]::Style($meta)
Check "metronomo e' una chiave a scatto" ((($ms -band 0xF) -eq 3) -and (($ms -band 0x1000) -ne 0)) ("stile=0x" + $ms.ToString('X8'))
Check "metronomo spento di default" ([W2]::GetCheck($meta) -eq 0) ("check=" + [W2]::GetCheck($meta))
$shotUp = [W2]::Grab($h)
# Sampled off-centre to the left, away from the caption: what has to change is
# the face of the key, not the text.
$pxUp = $shotUp.GetPixel([W2]::CenterX($h, 2130) - 55, [W2]::CenterY($h, 2130))
$shotUp.Dispose()
[W2]::Click($meta); Start-Sleep -Milliseconds 300
Check "prima pressione: il tasto resta giu'" ([W2]::GetCheck($meta) -eq 1) ("check=" + [W2]::GetCheck($meta))
$shotDown = [W2]::Grab($h)
$pxDown = $shotDown.GetPixel([W2]::CenterX($h, 2130) - 55, [W2]::CenterY($h, 2130))
$shotDown.Save((Join-Path $work 'metronome-on.png'), [System.Drawing.Imaging.ImageFormat]::Png) | Out-Null
$shotDown.Dispose()
$changed = [Math]::Abs($pxUp.R - $pxDown.R) + [Math]::Abs($pxUp.G - $pxDown.G) + [Math]::Abs($pxUp.B - $pxDown.B)
Check "il tasto si vede premuto" ($changed -gt 20) ("su=rgb $($pxUp.R),$($pxUp.G),$($pxUp.B) giu'=rgb $($pxDown.R),$($pxDown.G),$($pxDown.B)")
# The state has to survive the panel being refreshed by another edit, or the key
# would pop back up while the click is still running.
[W2]::Click([W2]::GetDlgItem($h, 2122)); Start-Sleep -Milliseconds 300
Check "metronomo ancora giu' dopo un'altra modifica" ([W2]::GetCheck($meta) -eq 1) ("check=" + [W2]::GetCheck($meta))
[W2]::Click([W2]::GetDlgItem($h, 2122)); Start-Sleep -Milliseconds 300
[W2]::Click($meta); Start-Sleep -Milliseconds 300
Check "seconda pressione: il tasto si rilascia" ([W2]::GetCheck($meta) -eq 0) ("check=" + [W2]::GetCheck($meta))
# Leave it on so the ini write and the restart below have something to read back.
[W2]::Click($meta); Start-Sleep -Milliseconds 300
Check "terza pressione: il metronomo e' di nuovo giu'" ([W2]::GetCheck($meta) -eq 1) ("check=" + [W2]::GetCheck($meta))

# ----------------------------------------------------------------- il sequencer
# Il registro non vive piu' sulla finestra: sta nel pannello dockato sotto le due
# colonne, e la chiave "Pannello" lo apre.  Prima di parlare delle sue chiavi il
# pannello va aperto, perche' chiuso i controlli non sono a portata di mano.
$panelKey = [W2]::GetDlgItem($h, 2153)
Check "la chiave del pannello c'e'" ($panelKey -ne [IntPtr]::Zero) ("classe='" + [W2]::Cls($panelKey) + "' testo='" + [W2]::Txt($panelKey) + "'")
$pstyle = [W2]::Style($panelKey)
Check "il pannello lo apre una chiave a scatto" ((($pstyle -band 0xF) -eq 3) -and (($pstyle -band 0x1000) -ne 0)) ("stile=0x" + $pstyle.ToString('X8'))
Check "il pannello parte chiuso" ([W2]::Child($h, 'CindyLooperDock') -eq [IntPtr]::Zero) ("figlio visibile=" + [W2]::Child($h, 'CindyLooperDock'))
function Pitch([IntPtr]$main) { [Math]::Round((([W2]::Box([W2]::GetDlgItem($main, 4207))[1]) -
  ([W2]::Box([W2]::GetDlgItem($main, 4200))[1])) / 7) }
$pitchClosed = Pitch $h
$winClosed = [W2]::Box($h)[3] - [W2]::Box($h)[1]
[W2]::Click($panelKey); Start-Sleep -Milliseconds 500
$dock = [W2]::Child($h, 'CindyLooperDock')
Check "la chiave apre il pannello" ($dock -ne [IntPtr]::Zero) ("hwnd=" + $dock)
if ($dock -eq [IntPtr]::Zero) { Write-Output '  FAIL: senza pannello le chiavi del registro non si provano'; $fail++ }
$dbox = [W2]::Box($dock)
# Sotto le colonne, non sopra: la riga che stava in fondo al pannello tempo ora e'
# li', e la finestra e' cresciuta di quanto il pannello ha preso senza toccare il
# passo delle piste, che e' la misura le mani gia' conoscono.
Check "il pannello sta sotto la griglia" ($dbox[1] -ge [W2]::Bottom($h, 1004))
  ("pannello " + $dbox[1] + ", griglia fino a " + [W2]::Bottom($h, 1004))
Check "il pannello non tocca la misura delle piste" ((Pitch $h) -eq $pitchClosed) ("passo $pitchClosed -> " + (Pitch $h))
Check "la finestra e' cresciuta del pannello" (([W2]::Box($h)[3] - [W2]::Box($h)[1]) -gt $winClosed + 60)
  ("finestra $winClosed -> " + ([W2]::Box($h)[3] - [W2]::Box($h)[1]))
# Two latching keys and the line that says what the log holds. The keys are a
# keyboard row like the metronome, so they have to carry the same BS_AUTOCHECKBOX
# (3) + BS_PUSHLIKE (0x1000) face, and the line has to sit beside them rather than
# on top of either.
$seqArm = [W2]::GetDlgItem($dock, 2150)
$seqPlay = [W2]::GetDlgItem($dock, 2151)
$seqLine = [W2]::GetDlgItem($dock, 2152)
Check "chiave Registra presente" ($seqArm -ne [IntPtr]::Zero) ("classe='" + [W2]::Cls($seqArm) + "' testo='" + [W2]::Txt($seqArm) + "'")
Check "chiave Riproduci presente" ($seqPlay -ne [IntPtr]::Zero) ("classe='" + [W2]::Cls($seqPlay) + "' testo='" + [W2]::Txt($seqPlay) + "'")
Check "riga di stato presente" (([W2]::Cls($seqLine) -eq 'CindyLooperReadout')) ("classe='" + [W2]::Cls($seqLine) + "'")
Check "le chiavi stanno nel pannello" ([W2]::GetParent($seqArm) -eq $dock)
  ("genitore=" + [W2]::GetParent($seqArm) + " pannello=" + $dock)
Check "sulla finestra le chiavi non ci sono piu'" ([W2]::GetDlgItem($h, 2150) -eq [IntPtr]::Zero)
  ("id 2150 sulla finestra=" + [W2]::GetDlgItem($h, 2150))
foreach ($pair in @(@(2150, 'Registra'), @(2151, 'Riproduci'))) {
  $st = [W2]::Style([W2]::GetDlgItem($dock, $pair[0]))
  Check ("'" + $pair[1] + "' e' una chiave a scatto") ((($st -band 0xF) -eq 3) -and (($st -band 0x1000) -ne 0)) ("stile=0x" + $st.ToString('X8'))
}
Check "il pannello sta sotto One shot" ($dbox[1] -ge [W2]::Bottom($h, 2123))
  ("oneshot=" + [W2]::Bottom($h, 2123) + " pannello=" + $dbox[1])
$ab = [W2]::Box($seqArm); $pb = [W2]::Box($seqPlay); $lb = [W2]::Box($seqLine)
Check "chiavi in ordine, stato a destra" (($ab[0] -lt $pb[0]) -and ($pb[0] -lt $lb[0]))
  ("x=" + $ab[0] + "," + $pb[0] + "," + $lb[0])
Check "stato centrato sulla riga delle chiavi" ([Math]::Abs((($lb[1] + $lb[3])/2) - (($ab[1] + $ab[3])/2)) -le 2)
  ("y=" + (($lb[1] + $lb[3])/2) + " contro " + (($ab[1] + $ab[3])/2))
# A session that never wrote a gesture has nothing to replay: the line says so and
# the key that would silence the mixer for nothing stays out of reach.
$seqTxt0 = [W2]::Txt($seqLine)
Check "registro vuoto all'avvio" ($seqTxt0 -eq 'vuoto') ("'" + $seqTxt0 + "'")
Check "senza gesti Riproduci e' spento" (-not [W2]::Enabled($seqPlay)) ("attivo=" + [W2]::Enabled($seqPlay))
[W2]::Click($seqArm); Start-Sleep -Milliseconds 300
Check "Registra resta giu'" ([W2]::GetCheck($seqArm) -eq 1) ("check=" + [W2]::GetCheck($seqArm))
$seqTxt1 = [W2]::Txt([W2]::GetDlgItem($dock, 2152))
Check "il registro dice che e' acceso" ($seqTxt1 -match 'registro acceso') ("'" + $seqTxt1 + "'")
# The mute of the track is the gesture this build can capture by keyboard, and the
# line has to count it - the engine owns the number, the panel only reports it.
[W2]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 300
[W2]::Key($h, 0x5A, 0); Start-Sleep -Milliseconds 400
[W2]::Key($h, 0x5A, 0); Start-Sleep -Milliseconds 400
$seqTxt2 = [W2]::Txt([W2]::GetDlgItem($dock, 2152))
Check "due pressioni di Z, due gesti nel registro" ($seqTxt2 -match 'registro acceso: 2 gesti') ("'" + $seqTxt2 + "'")
[W2]::Click([W2]::GetDlgItem($dock, 2150)); Start-Sleep -Milliseconds 300
Check "seconda pressione: il registro si congela" ([W2]::GetCheck([W2]::GetDlgItem($dock, 2150)) -eq 0)
  ("check=" + [W2]::GetCheck([W2]::GetDlgItem($dock, 2150)))
$seqTxt3 = [W2]::Txt([W2]::GetDlgItem($dock, 2152))
Check "la riga dice su quanti giri sta" ($seqTxt3 -match '^2 gesti su [0-9]+ (giro|giri)$') ("'" + $seqTxt3 + "'")
Check "con i gesti Riproduci diventa raggiungibile" ([W2]::Enabled([W2]::GetDlgItem($dock, 2151))) ("attivo=" + [W2]::Enabled([W2]::GetDlgItem($dock, 2151)))
# Frozen means frozen: what the hand does to the mixer after the release must not
# lengthen the arrangement that was just written.
[W2]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 300
[W2]::Key($h, 0x5A, 0); Start-Sleep -Milliseconds 400
Check "con il registro spento nessun gesto si aggiunge" ([W2]::Txt([W2]::GetDlgItem($dock, 2152)) -eq $seqTxt3)
  ("'" + [W2]::Txt([W2]::GetDlgItem($dock, 2152)) + "' contro '" + $seqTxt3 + "'")
[W2]::Click([W2]::GetDlgItem($dock, 2151)); Start-Sleep -Milliseconds 400
Check "Riproduci resta giu'" ([W2]::GetCheck([W2]::GetDlgItem($dock, 2151)) -eq 1) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($dock, 2151)))
Check "la riga passa a in riproduzione" ([W2]::Txt([W2]::GetDlgItem($dock, 2152)) -match '^in riproduzione: 2 gesti$')
  ("'" + [W2]::Txt([W2]::GetDlgItem($dock, 2152)) + "'")
Check "riprendo, Registra resta su" ([W2]::GetCheck([W2]::GetDlgItem($dock, 2150)) -eq 0) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($dock, 2150)))
# A replay is not a new recording: the log stays the one it is reading from.
[W2]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 300
[W2]::Key($h, 0x5A, 0); Start-Sleep -Milliseconds 400
Check "in riproduzione il registro non cresce" ([W2]::Txt([W2]::GetDlgItem($dock, 2152)) -match '^in riproduzione: 2 gesti$')
  ("'" + [W2]::Txt([W2]::GetDlgItem($dock, 2152)) + "'")
[W2]::Click([W2]::GetDlgItem($dock, 2151)); Start-Sleep -Milliseconds 400
Check "Riproduci si rilascia" ([W2]::GetCheck([W2]::GetDlgItem($dock, 2151)) -eq 0) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($dock, 2151)))
Check "la riga torna al conteggio" ([W2]::Txt([W2]::GetDlgItem($dock, 2152)) -eq $seqTxt3) ("'" + [W2]::Txt([W2]::GetDlgItem($dock, 2152)) + "'")
# Replay stops the tracks it owns, and a cycle ends on the last gesture written: the
# row has to leave the strip as the player left it, not mute it for the rest of the run.
$rdStop = [W2]::Txt([W2]::GetDlgItem($h, 4200))
if ($rdStop -like '*in muto*') {
  [W2]::SetForegroundWindow($h) | Out-Null; Start-Sleep -Milliseconds 300
  [W2]::Key($h, 0x5A, 0); Start-Sleep -Milliseconds 400
}
Check "la pista 1 torna come prima della ripresa" ([W2]::Txt([W2]::GetDlgItem($h, 4200)) -eq 'Traccia vuota')
  ("readout='" + [W2]::Txt([W2]::GetDlgItem($h, 4200)) + "'")

# Rec:Rec Action e la scelta di fine presa stanno nel pannello dei parametri.
$cmbAction = [W2]::GetDlgItem($h, 4401)
Check "combo Azione Rec" ([W2]::Items($cmbAction) -eq 2) ("voci=" + [W2]::Items($cmbAction))
Check "Azione Rec di fabbrica" ([W2]::Item($cmbAction, [W2]::CurSel($cmbAction)) -eq 'REC > OVERDUB') ("scelta='" + [W2]::Item($cmbAction, [W2]::CurSel($cmbAction)) + "'")
# "Fine: dub" era la seconda copia dello stesso parametro dell'unita': ora il
# confine del giro lo decide Azione Rec, e la casella non deve tornare.
Check "la casella Fine: dub non esiste piu'" ([W2]::GetDlgItem($h, 4402) -eq [IntPtr]::Zero)

function SelText1([IntPtr]$hwnd, [int]$id) {
  $c = [W2]::GetDlgItem($hwnd, $id)
  if ($c -eq [IntPtr]::Zero) { return "<assente>" }
  $i = [W2]::CurSel($c)
  if ($i -lt 0) { return "(nessuno)" }
  [W2]::Item($c, $i)
}

# Factory defaults: every channel joins TUTTI, the settings block edits channel 1
# and every parameter is off.
Check "All Start attivo di default" ([W2]::GetCheck([W2]::GetDlgItem($h, 2061)) -eq 1) ([W2]::Txt([W2]::GetDlgItem($h, 2061)))
Check "canale 1 selezionato" ([W2]::GetCheck([W2]::GetDlgItem($h, 2080)) -eq 1) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2080)))
Check "Partenza di default" ((SelText1 $h 2120) -eq 'IMMEDIATA') (SelText1 $h 2120)
Check "Arresto di default" ((SelText1 $h 2121) -eq 'IMMEDIATO') (SelText1 $h 2121)
Check "Reverse di default" ([W2]::GetCheck([W2]::GetDlgItem($h, 2122)) -eq 0) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2122)))
Check "One shot di default" ([W2]::GetCheck([W2]::GetDlgItem($h, 2123)) -eq 0) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2123)))
# The RC-505 ships with Track:Loop Sync ON, so a fresh CindyLooper starts synced.
Check "Loop sync attivo di default" ([W2]::GetCheck([W2]::GetDlgItem($h, 2124)) -eq 1) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2124)))
Check "misura ch1 attiva col sync" ([W2]::Enabled([W2]::GetDlgItem($h, 2020))) ("enabled=" + [W2]::Enabled([W2]::GetDlgItem($h, 2020)))

# The parameters belong to one channel: switch the selector to 2 and set all four
# there, then go back to 1 and confirm it was left alone.
[W2]::Click([W2]::GetDlgItem($h, 2081))
Start-Sleep -Milliseconds 300
Check "selettore su 2" ([W2]::GetCheck([W2]::GetDlgItem($h, 2081)) -eq 1 -and
  [W2]::GetCheck([W2]::GetDlgItem($h, 2080)) -eq 0) ("1=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2080)) + " 2=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2081)))

Pick "ch2 Partenza FADE IN"  2120 "FADE IN"
Pick "ch2 Arresto FINE LOOP" 2121 "FINE LOOP"
[W2]::Click([W2]::GetDlgItem($h, 2122))      # Reverse
Start-Sleep -Milliseconds 250
[W2]::Click([W2]::GetDlgItem($h, 2123))      # One shot
Start-Sleep -Milliseconds 250
[W2]::Click([W2]::GetDlgItem($h, 2124))      # Loop sync off
Start-Sleep -Milliseconds 250
Check "ch2 reverse" ([W2]::GetCheck([W2]::GetDlgItem($h, 2122)) -eq 1) ([W2]::Txt([W2]::GetDlgItem($h, 2122)))
Check "ch2 one shot" ([W2]::GetCheck([W2]::GetDlgItem($h, 2123)) -eq 1) ([W2]::Txt([W2]::GetDlgItem($h, 2123)))
Check "ch2 sync spento" ([W2]::GetCheck([W2]::GetDlgItem($h, 2124)) -eq 0) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2124)))
# Track:Measure esiste solo con Loop Sync ON: la cella della pista si grigia.
Check "misura ch2 spenta col sync" (-not [W2]::Enabled([W2]::GetDlgItem($h, 2021))) ("enabled=" + [W2]::Enabled([W2]::GetDlgItem($h, 2021)))
Check "misura ch3 non toccata" ([W2]::Enabled([W2]::GetDlgItem($h, 2022))) ("enabled=" + [W2]::Enabled([W2]::GetDlgItem($h, 2022)))

[W2]::Click([W2]::GetDlgItem($h, 2080))      # back to channel 1
Start-Sleep -Milliseconds 300
Check "ch1 Partenza intatta" ((SelText1 $h 2120) -eq 'IMMEDIATA') (SelText1 $h 2120)
Check "ch1 Arresto intatto" ((SelText1 $h 2121) -eq 'IMMEDIATO') (SelText1 $h 2121)
Check "ch1 Reverse intatto" ([W2]::GetCheck([W2]::GetDlgItem($h, 2122)) -eq 0) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2122)))
Check "ch1 One shot intatto" ([W2]::GetCheck([W2]::GetDlgItem($h, 2123)) -eq 0) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2123)))
Check "ch1 Loop sync intatto" ([W2]::GetCheck([W2]::GetDlgItem($h, 2124)) -eq 1) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h, 2124)))
Check "misura ch1 di nuovo attiva" ([W2]::Enabled([W2]::GetDlgItem($h, 2020))) ("enabled=" + [W2]::Enabled([W2]::GetDlgItem($h, 2020)))
[W2]::Click([W2]::GetDlgItem($h, 2061))      # ch2 fuori da TUTTI
Start-Sleep -Milliseconds 300
Check "ch2 esclusa da TUTTI" ([W2]::GetCheck([W2]::GetDlgItem($h, 2061)) -eq 0) ([W2]::Txt([W2]::GetDlgItem($h, 2061)))
Check "ch3 ancora dentro TUTTI" ([W2]::GetCheck([W2]::GetDlgItem($h, 2062)) -eq 1) ([W2]::Txt([W2]::GetDlgItem($h, 2062)))

# Fade Time lives in its own combo but is picked the same way.
function PickFade([string]$name, [string]$label) { Pick $name 2100 $label }

PickFade "fade 2 misure" "2 misure"
Start-Sleep -Milliseconds 300

$bmp = [W2]::Grab($h)
$png = Join-Path $work 'timing-panel.png'
$bmp.Save($png, [System.Drawing.Imaging.ImageFormat]::Png)
Write-Output ("window: {0}x{1}  saved tests/out/timing-panel.png" -f $bmp.Width, $bmp.Height)

Write-Output ("loop line: " + [W2]::Txt([W2]::GetDlgItem($h, 1004)))
Write-Output ("status  : " + (([W2]::Txt([W2]::GetDlgItem($h, 1003))) -replace "`r`n"," | "))
$loop = [W2]::Txt([W2]::GetDlgItem($h, 1004))
if ($loop -match '(\d+\.\d\d)\s*BPM') {
  $bpm = [double]$Matches[1]
  Check "TAP tempo ~120" ($bpm -gt 110 -and $bpm -lt 130) "BPM=$bpm da 5 colpi a 500 ms"
  Check "il readout scrive due decimali" ($loop -match '\d+\.\d\d BPM') $loop
} else { Check "TAP tempo ~120" $false "readout='$loop'" }
Check "beat nel readout"  ($loop -match '3/4')       $loop
Check "misure nel readout" ($loop -match '2 misure') $loop
Dump-State "after panel edits + tap"

function IniKey([string]$re) {
  $l = (Get-Content $ini | Select-String $re | Select-Object -First 1).Line
  if ($l) { $l } else { '<assente>' }
}
Check "ini StartMode ch2"     ((IniKey '^Channel2StartMode=') -eq 'Channel2StartMode=1') (IniKey '^Channel2StartMode=')
Check "ini StartMode ch1"     ((IniKey '^Channel1StartMode=') -eq 'Channel1StartMode=0') (IniKey '^Channel1StartMode=')
Check "ini StopMode ch2"      ((IniKey '^Channel2StopMode=') -eq 'Channel2StopMode=2')   (IniKey '^Channel2StopMode=')
Check "ini Reverse ch2"       ((IniKey '^Channel2Reverse=') -eq 'Channel2Reverse=1')      (IniKey '^Channel2Reverse=')
Check "ini OneShot ch2"       ((IniKey '^Channel2OneShot=') -eq 'Channel2OneShot=1')      (IniKey '^Channel2OneShot=')
Check "ini OneShot ch1"       ((IniKey '^Channel1OneShot=') -eq 'Channel1OneShot=0')      (IniKey '^Channel1OneShot=')
Check "ini All Start ch2"     ((IniKey '^Channel2AllStart=') -eq 'Channel2AllStart=0')    (IniKey '^Channel2AllStart=')
Check "ini FadeMeasures"      ((IniKey '^FadeMeasures=') -eq 'FadeMeasures=2')            (IniKey '^FadeMeasures=')
Check "ini Metronome"         ((IniKey '^Metronome=') -eq 'Metronome=1')                  (IniKey '^Metronome=')
# The tempo is a thing of the session, not of the machine: the unit keeps it in
# the phrase memory, so an old Bpm key must not come back from the ini.
Check "ini: nessuna chiave Bpm" ((IniKey '^Bpm=') -eq '<assente>') (IniKey '^Bpm=')

# The display: the parameters are written out in words, not in cells.
$disp = [W2]::Txt([W2]::GetDlgItem($h, 1010))
Write-Output ("display: " + ($disp -replace "`r`n", " || "))
Check "display multiriga" ($disp -match "`r`n") ($disp.Split("`n").Count.ToString() + " righe")
Check "display reverse in parole" ($disp -match 'reverse su(l|i) canal(e|i) 2') $disp
Check "display one shot in parole" ($disp -match 'one shot su(l|i) canal(e|i) 2') $disp
Check "display partenza in parole" ($disp -match 'partenza in dissolvenza su(l|i) canal(e|i) 2') $disp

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

Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
Start-Sleep -Milliseconds 500

# Restart: the timing must come back from the ini and repopulate the panel.
$p2 = Start-Process -FilePath $exe -PassThru
# The window can take a moment, and a silent crash used to show up here as a
# row of "<assente>", so say which of the two happened before checking anything.
$h2 = [IntPtr]::Zero
for ($try = 0; $try -lt 20 -and $h2 -eq [IntPtr]::Zero; $try++) {
  Start-Sleep -Milliseconds 250
  if (-not (Get-Process -Id $p2.Id -ErrorAction SilentlyContinue)) { break }
  $h2 = [W2]::Find([uint32]$p2.Id, "CindyLooperMain")
}
$alive = $null -ne (Get-Process -Id $p2.Id -ErrorAction SilentlyContinue)
Write-Output ("riavvio: pid=$($p2.Id) vivo=$alive window=$h2")
if (-not $alive) { $fail++; Write-Output '  FAIL istanza riavviata morta: controlli ripristino saltati' }
Write-Output ("loop line after restart: " + [W2]::Txt([W2]::GetDlgItem($h2, 1004)))
function SelText([int]$id) {
  $c = [W2]::GetDlgItem($h2, $id)
  if ($c -eq [IntPtr]::Zero) { return "<absent>" }
  $i = [W2]::CurSel($c)
  if ($i -lt 0) { return "(none)" }
  [W2]::Item($c, $i)
}
# The tempo is the one thing that does NOT come back: it belongs to the session,
# so a restart finds no BPM, an empty box and the bar-counting controls asleep.
$tempo2 = [W2]::GetDlgItem($h2, 2013)
Check "riavvio: la casella tempo e' vuota" (([W4]::Name($tempo2) -eq '')) ("testo='" + [W4]::Name($tempo2) + "'")
Check "riavvio: BPM non definito" (([W2]::Txt([W2]::GetDlgItem($h2, 1004)) -match 'BPM non definito')) ([W2]::Txt([W2]::GetDlgItem($h2, 1004)))
Check "riavvio: le battute sono di nuovo spente" (-not [W2]::Enabled([W2]::GetDlgItem($h2, 2017))) ("attivo=" + [W2]::Enabled([W2]::GetDlgItem($h2, 2017)))
Check "beat restored"      ((SelText 2015) -eq "3/4")      ("'" + (SelText 2015) + "'")
Check "loop len restored"  ((SelText 2016) -eq "2")        ("'" + (SelText 2016) + "'")
Check "quantize restored"  ((SelText 2017) -eq "MISURA")   ("'" + (SelText 2017) + "'")
Check "count-in restored"  ((SelText 2018) -eq "1 MISURA") ("'" + (SelText 2018) + "'")
Check "ch1 restored"       ((SelText 2020) -eq "4")        ("'" + (SelText 2020) + "'")
Check "Fade Time restored" ((SelText 2100) -eq "2 misure")  ("'" + (SelText 2100) + "'")

# Le piste non si salvano perche' sono sempre otto: la seconda istanza le trova
# gia' tutte, e i parametri per pista di canale 2 si vedono subito.
Check "riavvio: otto piste senza aggiungere niente" ((StripCount $h2) -eq 8) ("piste=" + (StripCount $h2))

# The per-track settings are not a combo each: check the selector comes back on
# channel 1 and that channel 2 still carries what was set for it.
$chk2 = [W2]::GetDlgItem($h2, 2061)
Check "All Start ripristinato" ([W2]::GetCheck($chk2) -eq 0) ("check=" + [W2]::GetCheck($chk2))
Check "il selettore riparte da 1" ([W2]::GetCheck([W2]::GetDlgItem($h2, 2080)) -eq 1) ("check1=" + [W2]::GetCheck([W2]::GetDlgItem($h2, 2080)))
[W2]::Click([W2]::GetDlgItem($h2, 2081))
Start-Sleep -Milliseconds 300
Check "Partenza ripristinata" ((SelText1 $h2 2120) -eq 'FADE IN') (SelText1 $h2 2120)
Check "Arresto ripristinato" ((SelText1 $h2 2121) -eq 'FINE LOOP') (SelText1 $h2 2121)
Check "Reverse ripristinato" ([W2]::GetCheck([W2]::GetDlgItem($h2, 2122)) -eq 1) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h2, 2122)))
Check "One shot ripristinato" ([W2]::GetCheck([W2]::GetDlgItem($h2, 2123)) -eq 1) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h2, 2123)))
Check "Loop sync ripristinato" ([W2]::GetCheck([W2]::GetDlgItem($h2, 2124)) -eq 0) ("check=" + [W2]::GetCheck([W2]::GetDlgItem($h2, 2124)))
# The metronome is a stage setting: the key has to come back down as he left it.
$meta2 = [W2]::GetDlgItem($h2, 2130)
Check "metronomo ripristinato giu'" ($meta2 -ne [IntPtr]::Zero -and [W2]::GetCheck($meta2) -eq 1) ("check=" + [W2]::GetCheck($meta2))
Check "misura ch2 ancora spenta" (-not [W2]::Enabled([W2]::GetDlgItem($h2, 2021))) ("enabled=" + [W2]::Enabled([W2]::GetDlgItem($h2, 2021)))
Check "display ripristinato" (([W2]::Txt([W2]::GetDlgItem($h2, 1010))) -match 'one shot su(l|i) canal(e|i) 2') (([W2]::Txt([W2]::GetDlgItem($h2, 1010))) -replace "`r`n", " || ")
Write-Output ("readout dopo il riavvio: " + [W2]::Txt([W2]::GetDlgItem($h2, 1010)))

# Audio settings survive the restart too, and the options dialog still opens
# (the crash that killed 0.3.1 came from opening it).
[W2]::Cmd($h2, 1001)
Start-Sleep -Milliseconds 1500
$o2 = [W2]::Find([uint32]$p2.Id, "CindyLooperOptions")
Check "options reopened after restart" ($o2 -ne [IntPtr]::Zero) "$o2"
if ($o2) {
  $drv = [W2]::GetDlgItem($o2, 2001)
  $drvText = if ($drv -eq [IntPtr]::Zero -or [W2]::CurSel($drv) -lt 0) { "<vuoto>" } else { [W2]::Item($drv, [W2]::CurSel($drv)) }
  # The restarted app is still writing its ini when the options window opens, and
  # a read landing mid-write sees the key with no value. Ask again until the file
  # has settled, so the check compares two finished strings.
  $iniDrv = ''
  for ($try = 0; $try -lt 10 -and -not $iniDrv; $try++) {
    $iniDrv = (Get-Content $ini | Select-String '^Driver=' | Select-Object -First 1).Line -replace '^Driver=', ''
    if (-not $iniDrv) { Start-Sleep -Milliseconds 200 }
  }
  Check "driver restored" ($drvText -eq $iniDrv) "combo='$drvText' ini='$iniDrv'"
  [W2]::Cmd($o2, 2007)
  Start-Sleep -Milliseconds 300
}

# ------------------------------------------------------------------ tastiera
# Tested on the second instance, after its options window is closed: the keys
# are read in the message loop, so they have to arrive as posted WM_KEYDOWN
# messages, which is the path the keyboard of the user takes, and only while
# the main window is the active one.
[W2]::SetForegroundWindow($h2) | Out-Null
Start-Sleep -Milliseconds 300
$before = StripCount $h2
Check "anche la seconda istanza parte con otto piste" ($before -eq 8) ("piste=" + $before)
[W2]::Key($h2, 0xBB, 0); Start-Sleep -Milliseconds 500      # '+'
Check "il + non aggiunge una pista" ((StripCount $h2) -eq $before) ("piste " + $before + " -> " + (StripCount $h2))
[W2]::Key($h2, 0xBB, 1); Start-Sleep -Milliseconds 500      # '+' held down
Check "la ripetizione del + non aggiunge piste" ((StripCount $h2) -eq $before) ("piste " + (StripCount $h2))
[W2]::Key($h2, 0x50, 0); Start-Sleep -Milliseconds 500      # 'p' is not a track key
Check "'p' non aggiunge piste" ((StripCount $h2) -eq $before) ("piste " + (StripCount $h2))
Stop-Process -Id $p2.Id -Force -ErrorAction SilentlyContinue

Restore-Ini
Dump-State "ini after restore"

if ($fail -eq 0) { Write-Output '==> tempo panel: tutto ok'; exit 0 }
Write-Output "==> FAIL: $fail checks"; exit 1
