#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#define IEEE754_64FLOAT 1

#include <windows.h>
#include <objbase.h>

#include <asio.h>
#include <asiodrivers.h>

#ifndef _WIN64
#include <iasiothiscallresolver.h>
#endif

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr const char* kWindowClass = "AsioTestWindow";
constexpr const char* kWindowTitle = "ASIO Test";
constexpr int kMaxDrivers = 64;

enum : int {
  IDC_BTN_LOAD = 1001,
  IDC_BTN_UNLOAD = 1002,
};

HINSTANCE g_hInst = nullptr;
HWND g_main = nullptr;
AsioDrivers* g_drivers = nullptr;
std::vector<std::string> g_driverNames;
int g_selectedIndex = -1;
bool g_driverLoaded = false;
bool g_unloadInProgress = false;
bool g_asioInitialized = false;

AsioDrivers* EnsureDrivers()
{
  if (!g_drivers) g_drivers = new AsioDrivers();
  return g_drivers;
}

void EnumerateDrivers()
{
  g_driverNames.clear();
  g_selectedIndex = -1;

  AsioDrivers* d = EnsureDrivers();
  if (!d) return;

  char names[kMaxDrivers][32] = {};
  char* namePtrs[kMaxDrivers] = {};
  for (int i = 0; i < kMaxDrivers; ++i) {
    namePtrs[i] = names[i];
  }

  const long count = d->getDriverNames(namePtrs, kMaxDrivers);
  for (long i = 0; i < count; ++i) {
    if (namePtrs[i] && namePtrs[i][0]) {
      g_driverNames.emplace_back(namePtrs[i]);
    }
  }

  if (!g_driverNames.empty()) {
    g_selectedIndex = 0;
  }
}

std::string SelectedDriverName()
{
  if (g_selectedIndex < 0 || g_selectedIndex >= static_cast<int>(g_driverNames.size())) {
    return "";
  }
  return g_driverNames[static_cast<size_t>(g_selectedIndex)];
}

bool LoadSelectedDriver(HWND owner)
{
  if (g_driverLoaded) {
    MessageBoxA(owner, "Driver gia caricato.", kWindowTitle, MB_ICONINFORMATION);
    return true;
  }

  const std::string name = SelectedDriverName();
  if (name.empty()) {
    MessageBoxA(owner, "Nessun driver ASIO trovato.", kWindowTitle, MB_ICONWARNING);
    return false;
  }

  AsioDrivers* d = EnsureDrivers();
  if (!d->loadDriver(const_cast<char*>(name.c_str()))) {
    MessageBoxA(owner, "loadDriver fallita.", kWindowTitle, MB_ICONERROR);
    return false;
  }

  ASIODriverInfo info = {};
  info.asioVersion = 2;
  info.sysRef = owner;

  if (ASIOInit(&info) != ASE_OK) {
    d->removeCurrentDriver();
    MessageBoxA(owner, "ASIOInit fallita.", kWindowTitle, MB_ICONERROR);
    return false;
  }

  g_asioInitialized = true;
  g_driverLoaded = true;
  std::string msg = "Caricato driver: " + name;
  MessageBoxA(owner, msg.c_str(), kWindowTitle, MB_ICONINFORMATION);
  return true;
}

void UnloadDriverInternal(HWND owner, bool showUi)
{
  if (g_unloadInProgress) return;
  g_unloadInProgress = true;

  if (!g_driverLoaded) {
    if (showUi) {
      MessageBoxA(owner, "Nessun driver caricato.", kWindowTitle, MB_ICONINFORMATION);
    }
    g_unloadInProgress = false;
    return;
  }

  if (g_asioInitialized) {
#if defined(_MSC_VER)
    __try {
      ASIOExit();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      // Some buggy drivers may raise SEH exceptions during teardown.
    }
#else
    ASIOExit();
#endif
    g_asioInitialized = false;
  }

#if defined(_MSC_VER)
  __try {
    EnsureDrivers()->removeCurrentDriver();
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    // Keep app alive even if driver unload path is unstable.
  }
#else
  EnsureDrivers()->removeCurrentDriver();
#endif

  g_driverLoaded = false;
  g_unloadInProgress = false;

  if (showUi) {
    MessageBoxA(owner, "Driver scaricato.", kWindowTitle, MB_ICONINFORMATION);
  }
}

void UnloadDriver(HWND owner)
{
  UnloadDriverInternal(owner, true);
}

HWND AddControl(HWND parent,
                const char* cls,
                const char* text,
                DWORD style,
                int x,
                int y,
                int w,
                int h,
                int id)
{
  return CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                         x, y, w, h, parent,
                         reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                         g_hInst, nullptr);
}

LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_CREATE: {
      AddControl(h, "BUTTON", "Carica primo ASIO", BS_PUSHBUTTON | WS_TABSTOP,
                 20, 20, 220, 36, IDC_BTN_LOAD);
      AddControl(h, "BUTTON", "Scarica ASIO", BS_PUSHBUTTON | WS_TABSTOP,
                 20, 68, 220, 36, IDC_BTN_UNLOAD);

      const std::string first = SelectedDriverName();
      if (first.empty()) {
        MessageBoxA(h, "Nessun dispositivo ASIO disponibile.", kWindowTitle, MB_ICONWARNING);
      } else {
        std::string msg = "Primo dispositivo ASIO: " + first;
        MessageBoxA(h, msg.c_str(), kWindowTitle, MB_ICONINFORMATION);
      }
      break;
    }
    case WM_COMMAND:
      if (LOWORD(w) == IDC_BTN_LOAD) {
        LoadSelectedDriver(h);
      } else if (LOWORD(w) == IDC_BTN_UNLOAD) {
        UnloadDriver(h);
      }
      break;
    case WM_DESTROY:
      if (g_driverLoaded) UnloadDriverInternal(h, false);
      delete g_drivers;
      g_drivers = nullptr;
      PostQuitMessage(0);
      break;
    default:
      return DefWindowProcA(h, m, w, l);
  }
  return 0;
}

}  // namespace

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int show)
{
  g_hInst = hInst;
  EnumerateDrivers();

  WNDCLASSA wc = {};
  wc.hInstance = hInst;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpfnWndProc = &MainProc;
  wc.lpszClassName = kWindowClass;
  if (!RegisterClassA(&wc)) return 1;

  if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;

  g_main = CreateWindowExA(0, kWindowClass, kWindowTitle,
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                           CW_USEDEFAULT, CW_USEDEFAULT, 280, 170,
                           nullptr, nullptr, hInst, nullptr);
  if (!g_main) {
    CoUninitialize();
    return 1;
  }

  ShowWindow(g_main, show);
  UpdateWindow(g_main);

  MSG msg;
  while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageA(&msg);
  }

  CoUninitialize();
  return static_cast<int>(msg.wParam);
}
