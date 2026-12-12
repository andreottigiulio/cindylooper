// tests/meter-render.cpp -- renderizza PaintMeter su un bitmap.
//
// Serve a vedere la rampa del meter senza un driver audio: disegna la stessa
// funzione che usa MeterProc a livelli crescenti e scrive un BMP che
// tests/meter-shot.ps1 converte in PNG da confrontare con reference/applied-app.png.
#include "../src/theme.hpp"
#include "../src/theme_paint.hpp"

#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

bool SaveBmp(const char* path, HDC dc, HBITMAP bmp, int w, int h)
{
  BITMAPINFOHEADER bi{};
  bi.biSize = sizeof(bi);
  bi.biWidth = w;
  bi.biHeight = -h;                 // top-down, come il buffer che riempiamo
  bi.biPlanes = 1;
  bi.biBitCount = 32;
  bi.biCompression = BI_RGB;

  std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4);
  if (!GetDIBits(dc, bmp, 0, h, pixels.data(), reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS))
    return false;

  BITMAPFILEHEADER fh{};
  fh.bfType = 0x4D42;
  fh.bfOffBits = static_cast<DWORD>(sizeof(fh) + sizeof(bi));
  fh.bfSize = fh.bfOffBits + static_cast<DWORD>(pixels.size());

  FILE* f = std::fopen(path, "wb");
  if (!f) return false;
  const bool ok = std::fwrite(&fh, sizeof(fh), 1, f) == 1 &&
                  std::fwrite(&bi, sizeof(bi), 1, f) == 1 &&
                  std::fwrite(pixels.data(), pixels.size(), 1, f) == 1;
  std::fclose(f);
  return ok;
}

}  // namespace

int main(int argc, char** argv)
{
  const char* out = argc > 1 ? argv[1] : "tests/out/meter-render.bmp";
  const int theme = argc > 2 ? std::atoi(argv[2]) : 0;
  th::SetTheme(theme);

  const int kW = 186, kH = 14, kGap = 6;      // kW come il meter del reference
  const double kLevel[] = { 0.00, 0.10, 0.25, 0.42, 0.55, 0.68, 0.86, 1.00 };
  const double kHold[]  = { 0.00, 0.35, 0.50, 0.66, 0.80, 0.95, 1.00, 1.00 };
  const int kRows = static_cast<int>(sizeof(kLevel) / sizeof(kLevel[0]));

  // Colonna sinistra: level e hold della riga. Colonna destra: gli stessi due
  // valori scambiati, cosi' si vede la linea di picco anche sotto il livello.
  const int bmpW = kW * 2 + kGap;
  const int bmpH = kRows * (kH + kGap) + kGap;

  HDC screen = ::GetDC(nullptr);
  HDC dc = CreateCompatibleDC(screen);
  HBITMAP bmp = CreateCompatibleBitmap(screen, bmpW, bmpH);
  HGDIOBJ oldBmp = SelectObject(dc, bmp);

  RECT bg{ 0, 0, bmpW, bmpH };
  FillRect(dc, &bg, th::RBrush(th::g_pal.main_back));

  // The meter now asks which surface it sits on, so the renderer owns a window to
  // be painted on. It stays off screen: only its parentage matters here.
  HWND owner = CreateWindowExA(0, "STATIC", "", WS_POPUP, -32000, -32000, bmpW, bmpH, nullptr,
                               nullptr, GetModuleHandleA(nullptr), nullptr);

  for (int i = 0; i < kRows; ++i)
  {
    const int y = kGap + i * (kH + kGap);
    RECT a{ kGap / 2, y, kGap / 2 + kW, y + kH };
    th::PaintMeter(dc, owner, a, kLevel[i], kHold[i]);
    // stessa coppia di valori sul tema corrente ma piu' corta, per vedere il
    // comportamento quando la barra e' quasi piena
    RECT b{ kGap / 2 + kW + kGap, y, kGap / 2 + kW * 2, y + kH };
    th::PaintMeter(dc, owner, b, kHold[i], kLevel[i] > kHold[i] ? kLevel[i] : kHold[i]);
  }

  const bool ok = SaveBmp(out, dc, bmp, bmpW, bmpH);
  if (owner) DestroyWindow(owner);
  SelectObject(dc, oldBmp);
  DeleteObject(bmp);
  DeleteDC(dc);
  ::ReleaseDC(nullptr, screen);
  th::FreeThemeGdi();

  std::printf("%s %dx%d tema=%d\n", ok ? "saved" : "FAILED", bmpW, bmpH, theme);
  return ok ? 0 : 1;
}
