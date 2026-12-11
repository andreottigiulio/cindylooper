// Probe: le scritte STATIC dell'app prendono il mouse (WindowFromPoint restituisce
// la scritta), quindi un'area appesa al genitore non puo' scattare.  Quale
// aggancio funziona in quel caso?  Qui le scritte rispondono HTCLIENT come
// quelle dell'app, per riprodurre la condizione vera.
//   btn      = riferimento, TTF_IDISHWND
//   vuotaX   = testo vuoto, area appesa alla SCRITTA STESSA
//   vuotaY   = testo vuoto, area appesa al GENITORE
//   vuotaZ   = testo vuoto, TTF_IDISHWND
//   pienaW   = con testo, area appesa alla SCRITTA STESSA
// Esito misurato: col mouse preso dalla scritta escono btn, vuotaX, vuotaZ e
// pienaW; vuotaY, appesa al genitore, non esce mai.  Da qui la regola in
// InstallTip: si chiede al controllo se prende il mouse (WM_NCHITTEST) e si
// sceglie di conseguenza.
//   g++ -std=c++17 -O1 tests/tipprobe.cpp -o tests/out/tipprobe.exe -lcomctl32
#include <windows.h>
#include <commctrl.h>
#include <cstdio>
#include <cstring>

static HWND g_main, g_tt;
static HWND g_btn, g_vuotaX, g_vuotaY, g_vuotaZ, g_pienaW;
static ULONGLONG g_t0;
static WNDPROC g_staticPrev;

// Nell'app le scritte prendono il mouse (WindowFromPoint restituisce la scritta),
// mentre una STATIC normale risponde HTTRANSPARENT e lascia passare il punto al
// genitore.  Qui si riproduce la condizione dell'app: la scritta risponde HTCLIENT.
static LRESULT CALLBACK StaticProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  if (m == WM_NCHITTEST) return HTCLIENT;
  return CallWindowProcA(g_staticPrev, h, m, w, l);
}

static void MakeOpaque(HWND st)
{
  g_staticPrev = reinterpret_cast<WNDPROC>(
      SetWindowLongPtrA(st, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(StaticProc)));
}

static void AddWin(HWND owner, HWND tool, const char* text, bool byHwnd)
{
  TOOLINFOA ti;
  std::memset(&ti, 0, sizeof(ti));
  ti.cbSize = sizeof(ti);
  ti.hwnd = owner;
  ti.uId = reinterpret_cast<UINT_PTR>(tool);
  ti.lpszText = const_cast<LPSTR>(text);
  if (byHwnd) {
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
  } else {
    RECT rc;
    GetWindowRect(tool, &rc);
    MapWindowPoints(nullptr, owner, reinterpret_cast<POINT*>(&rc), 2);
    ti.rect = rc;
    ti.uFlags = TTF_SUBCLASS;
  }
  const BOOL ok = static_cast<BOOL>(SendMessageA(g_tt, TTM_ADDTOOL, 0, reinterpret_cast<LPARAM>(&ti)));
  std::printf("addtool %-10s ok=%d\n", text, (int) ok);
}

static void AddSelf(HWND tool, const char* text)
{
  TOOLINFOA ti;
  std::memset(&ti, 0, sizeof(ti));
  ti.cbSize = sizeof(ti);
  ti.hwnd = tool;
  ti.uId = 1;
  ti.lpszText = const_cast<LPSTR>(text);
  RECT rc{0, 0, 0, 0};
  GetClientRect(tool, &rc);
  ti.rect = rc;
  ti.uFlags = TTF_SUBCLASS;
  const BOOL ok = static_cast<BOOL>(SendMessageA(g_tt, TTM_ADDTOOL, 0, reinterpret_cast<LPARAM>(&ti)));
  std::printf("addself %-10s ok=%d\n", text, (int) ok);
}

static void Cls(HWND w, char* out, int n)
{
  if (!w) { std::strcpy(out, "(null)"); return; }
  GetClassNameA(w, out, n);
}

static void Report(const char* name, HWND target)
{
  RECT r;
  GetWindowRect(target, &r);
  POINT p{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
  char hit[64];
  HWND over = WindowFromPoint(p);
  Cls(over, hit, sizeof(hit));
  char txt[256] = "";
  if (g_tt) GetWindowTextA(g_tt, txt, sizeof(txt));
  std::printf("%-9s sopra=%-10s id=%-4d text=%s\n", name, hit,
              over ? GetDlgCtrlID(over) : 0, txt);
}

static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_CREATE: {
      g_main = h;
      g_tt = CreateWindowExA(WS_EX_TOPMOST, TOOLTIPS_CLASS, nullptr,
                             WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                             CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                             h, nullptr, GetModuleHandleA(nullptr), nullptr);
      SetWindowPos(g_tt, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
      SendMessageA(g_tt, TTM_SETDELAYTIME, TTDT_INITIAL, 250);
      SendMessageA(g_tt, TTM_SETDELAYTIME, TTDT_AUTOPOP, 1200);

      HINSTANCE inst = GetModuleHandleA(nullptr);
      g_btn = CreateWindowExA(0, "BUTTON", "btn", WS_CHILD | WS_VISIBLE,
                              20, 20, 200, 30, h, nullptr, inst, nullptr);
      g_vuotaX = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                 20, 70, 200, 30, h, (HMENU) 101, inst, nullptr);
      g_vuotaY = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                 20, 120, 200, 30, h, (HMENU) 102, inst, nullptr);
      g_vuotaZ = CreateWindowExA(0, "STATIC", "", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                 20, 170, 200, 30, h, (HMENU) 103, inst, nullptr);
      g_pienaW = CreateWindowExA(0, "STATIC", "pienaW", WS_CHILD | WS_VISIBLE | SS_LEFT,
                                 20, 220, 200, 30, h, (HMENU) 104, inst, nullptr);

      MakeOpaque(g_vuotaX);
      MakeOpaque(g_vuotaY);
      MakeOpaque(g_vuotaZ);
      MakeOpaque(g_pienaW);

      AddWin(h, g_btn, "palloncino btn", true);
      AddSelf(g_vuotaX, "vuotaX su se stessa");
      AddWin(h, g_vuotaY, "vuotaY sul genitore", false);
      AddWin(h, g_vuotaZ, "vuotaZ per hwnd", true);
      AddSelf(g_pienaW, "pienaW su se stessa");
      SetTimer(h, 1, 100, nullptr);
      g_t0 = GetTickCount64();
      break;
    }
    case WM_TIMER: {
      const ULONGLONG el = GetTickCount64() - g_t0;
      int phase = -1;
      if (el > 400 && el < 2800) phase = 0;
      else if (el > 3400 && el < 5800) phase = 1;
      else if (el > 6400 && el < 8800) phase = 2;
      else if (el > 9400 && el < 11800) phase = 3;
      else if (el > 12400 && el < 14800) phase = 4;
      if (phase >= 0) {
        const HWND targets[5] = { g_btn, g_vuotaX, g_vuotaY, g_vuotaZ, g_pienaW };
        const char* names[5] = { "btn", "vuotaX", "vuotaY", "vuotaZ", "pienaW" };
        const long inPhase = static_cast<long>(el) - (phase * 3000L) - 400L;
        if (inPhase < 800) {
          SetCursorPos(4, 4);
        } else {
          SetWindowPos(h, HWND_TOPMOST, 60, 60, 0, 0, SWP_NOSIZE | SWP_NOOWNERZORDER);
          SetForegroundWindow(h);
          RECT r;
          GetWindowRect(targets[phase], &r);
          SetCursorPos((r.left + r.right) / 2, (r.top + r.bottom) / 2);
        }
        if (inPhase > 1600 && inPhase < 2000) Report(names[phase], targets[phase]);
      } else if (el > 15500) {
        PostQuitMessage(0);
      }
      break;
    }
    case WM_DESTROY:
      PostQuitMessage(0);
      break;
  }
  return DefWindowProcA(h, m, w, l);
}

int main()
{
  std::setbuf(stdout, nullptr);
  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&icc);
  WNDCLASSA wc;
  std::memset(&wc, 0, sizeof(wc));
  wc.lpfnWndProc = MainProc;
  wc.hInstance = GetModuleHandleA(nullptr);
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpszClassName = "TipProbe3";
  RegisterClassA(&wc);
  HWND h = CreateWindowExA(0, "TipProbe3", "TipProbe3", WS_OVERLAPPEDWINDOW,
                           60, 60, 460, 340, nullptr, nullptr, wc.hInstance, nullptr);
  ShowWindow(h, SW_SHOW);
  UpdateWindow(h);
  MSG msg;
  while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageA(&msg);
  }
  return 0;
}
