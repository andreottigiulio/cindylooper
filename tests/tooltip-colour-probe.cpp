// Probe: perche' il palloncino non prende i colori del kit.
//
// Senza manifest il processo usa la comctl32 v5, e li' TTM_SETTIPBKCOLOR /
// TTM_SETTIPTEXTCOLOR spengono la scritta: il palloncino esce come un rettangolo
// piatto senza una riga di testo. Misurato il 2026-12-11 su questo pc, tre varianti
// dello stesso programma (finestra + bottone + palloncino, il puntatore ci passa
// sopra a mano):
//   senza colori ........ bordo 219,219,202 con la scritta scura leggibile
//   colori alla creazione  bordo 80,80,80   centro 79,79,79   testo assente
//   colori dopo ADDTOOL .. bordo 107,107,107 ovunque, testo assente
// Da qui la regola in TipWindow: nessun colore proprio, il palloncino di sistema
// e' gia' la nota chiara con la scritta scura che vuole il kit.
//
//   g++ -std=c++17 -O1 tests/tooltip-colour-probe.cpp -o tests/out/tipcolour.exe -lcomctl32
//   g++ -std=c++17 -O1 -DTIP_COLOURS ... -o tests/out/tipcolour-col.exe -lcomctl32
//
// Da lanciare da un terminale: senza console la stampa d'apertura ammazza il
// processo prima che il palloncino esca.
#include <windows.h>
#include <commctrl.h>
#include <cstdio>
#include <cstring>

static HWND g_main, g_tt, g_btn;

static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_CREATE: {
      g_main = h;
      g_tt = CreateWindowExA(0, TOOLTIPS_CLASS, nullptr,
                             WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                             CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                             h, nullptr, GetModuleHandleA(nullptr), nullptr);
      SendMessageA(g_tt, TTM_SETDELAYTIME, TTDT_INITIAL, 250);
      SendMessageA(g_tt, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);
#ifdef TIP_COLOURS
      SendMessageA(g_tt, TTM_SETTIPBKCOLOR, 0, RGB(0xFF, 0xFF, 0xFF));
      SendMessageA(g_tt, TTM_SETTIPTEXTCOLOR, 0, RGB(0x41, 0x41, 0x41));
#endif
      g_btn = CreateWindowExA(0, "BUTTON", "passaci sopra", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                              20, 20, 200, 40, h, nullptr, GetModuleHandleA(nullptr), nullptr);
      TOOLINFOA ti;
      std::memset(&ti, 0, sizeof(ti));
      ti.cbSize = sizeof(ti);
      ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
      ti.hwnd = h;
      ti.uId = reinterpret_cast<UINT_PTR>(g_btn);
      ti.lpszText = const_cast<char*>("Spiegazione del palloncino di prova.");
      SendMessageA(g_tt, TTM_ADDTOOL, 0, reinterpret_cast<LPARAM>(&ti));
      break;
    }
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }
  return DefWindowProcA(h, m, w, l);
}

int main()
{
  std::setbuf(stdout, nullptr);
  INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_USEREX_CLASSES};
  InitCommonControlsEx(&icc);
  WNDCLASSA wc;
  std::memset(&wc, 0, sizeof(wc));
  wc.lpfnWndProc = Proc;
  wc.hInstance = GetModuleHandleA(nullptr);
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpszClassName = "TipMin";
  RegisterClassA(&wc);
  g_main = CreateWindowExA(0, "TipMin", "TipMin - palloncino", WS_OVERLAPPEDWINDOW,
                           80, 80, 460, 260, nullptr, nullptr, wc.hInstance, nullptr);
  ShowWindow(g_main, SW_SHOW);
  UpdateWindow(g_main);
  std::printf("ferma il puntatore sul bottone: esce il palloncino\n");
  MSG msg;
  while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageA(&msg);
  }
  return 0;
}
