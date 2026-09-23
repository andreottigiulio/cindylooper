// main.cpp � "ASIO Pass": minimal single-driver ASIO pass-through with a
// tiny Win32 UI. One input channel -> one output channel of the SAME driver.
//
// Targets the modernized ASIO SDK (strong-typed ASIOSampleRate class).
// Project rules: identifiers/comments in English, UI strings in Italian.

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#define IEEE754_64FLOAT 1  // Ensure ASIOSampleRate is typedef'd as double, not a struct
#include <windows.h>
#include <objbase.h>       // CoInitializeEx/CoUninitialize (LEAN_AND_MEAN omits ole2)

#include <asio.h>          // SDK: common/asio.h
#include <asiodrivers.h>   // SDK: host/asiodrivers.h

#ifndef _WIN64
#include <iasiothiscallresolver.h>  // 32-bit builds only
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------- constants
constexpr const char* kAppClass = "CindyLooperMain";
constexpr const char* kOptClass = "CindyLooperOptions";
constexpr const char* kAppTitle = "CindyLooper";
constexpr const char* kIniSectionAudio = "Audio";
constexpr UINT kMsgUnloadSelectedDriver = WM_APP + 121;
constexpr UINT kMsgUnloadDriverFromOk = WM_APP + 122;

enum : int {
  IDC_BTN_OPTIONS = 1001,
  IDC_BTN_TOGGLE  = 1002,
  IDC_ST_STATUS   = 1003,
  IDC_BTN_REC_PLAY = 1004,
  IDC_CMB_DRIVER  = 2001,
  IDC_CMB_IN      = 2002,
  IDC_CMB_OUT     = 2003,
  IDC_CMB_RATE    = 2004,
  IDC_CMB_BUFFER  = 2005,
  IDC_ST_INFO     = 2006,
  IDC_BTN_CLOSE   = 2007,
  IDC_BTN_REFRESH = 2008,
  IDC_BTN_CONTROL_PANEL = 2009,
  IDC_BTN_OK      = 2010,
};

enum class LooperMode { STOPPED, REC, PLAY };

constexpr double kRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
constexpr int    kNumRates    = static_cast<int>(sizeof(kRates) / sizeof(kRates[0]));
constexpr int    kMaxDrivers  = 64;
constexpr int    kAsioNameLen = 32;   // asiolist stores driver names in char[32]

// ---------------------------------------------------- ASIOSampleRate shim
// With IEEE754_64FLOAT defined, ASIOSampleRate is a simple typedef to double.
// Converts a native double into the ASIO sample-rate type used by the SDK.
ASIOSampleRate ToAsioRate(double d)   { return d; }
// Converts the ASIO sample-rate type back to a native double value.
double         FromAsioRate(const ASIOSampleRate& r) { return r; }

// ---------------------------------------------------------------- helpers
// Clamps a value inside the [lo, hi] range.
template <typename T> T Clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Returns sample size in bytes for supported ASIO sample formats.
long SampleWidth(long type)
{
  switch (type) {
    case ASIOSTInt16LSB:   return 2;
    case ASIOSTInt24LSB:   return 3;   // packed 3 bytes per sample
    case ASIOSTInt32LSB:   return 4;
    case ASIOSTFloat32LSB: return 4;
    default:               return 0;   // unsupported
  }
}

// Human-readable label for supported ASIO sample formats.
const char* FormatTypeName(long type)
{
  switch (type) {
    case ASIOSTInt16LSB:   return "16 bit int";
    case ASIOSTInt24LSB:   return "24 bit int";
    case ASIOSTInt32LSB:   return "32 bit int";
    case ASIOSTFloat32LSB: return "32 bit float";
    default:               return "formato non gestito";
  }
}

// Decodes a single sample from the ASIO input buffer into normalized double.
double ReadSample(const unsigned char* p, long type)
{
  switch (type) {
    case ASIOSTInt16LSB: {
      short v; std::memcpy(&v, p, 2); return v / 32768.0;
    }
    case ASIOSTInt24LSB: {
      int v = p[0] | (p[1] << 8) | (static_cast<signed char>(p[2]) << 16);
      return v / 8388608.0;
    }
    case ASIOSTInt32LSB: {
      int v; std::memcpy(&v, p, 4); return v / 2147483648.0;
    }
    case ASIOSTFloat32LSB: {
      float v; std::memcpy(&v, p, 4); return v;
    }
    default: return 0.0;
  }
}

// Encodes a normalized double sample into the target ASIO output format.
void WriteSample(unsigned char* p, long type, double s)
{
  switch (type) {
    case ASIOSTInt16LSB: {
      int v = static_cast<int>(std::lround(s * 32767.0));
      short o = static_cast<short>(Clamp(v, -32768, 32767));
      std::memcpy(p, &o, 2);
      break;
    }
    case ASIOSTInt24LSB: {
      int v = static_cast<int>(std::lround(s * 8388607.0));
      v = Clamp(v, -8388608, 8388607);
      p[0] = static_cast<unsigned char>(v & 0xFF);
      p[1] = static_cast<unsigned char>((v >> 8) & 0xFF);
      p[2] = static_cast<unsigned char>((v >> 16) & 0xFF);
      break;
    }
    case ASIOSTInt32LSB: {
      // Clamp on double: the literal -2147483648 as int is ill-formed C++
      // (unary minus applied to unsigned).
      double d = s * 2147483647.0;
      int v = static_cast<int>(Clamp(d, -2147483648.0, 2147483647.0));
      std::memcpy(p, &v, 4);
      break;
    }
    case ASIOSTFloat32LSB: {
      float o = static_cast<float>(s);
      std::memcpy(p, &o, 4);
      break;
    }
    default: break;
  }
}

// --------------------------------------------------------------- app state
// Looper state: shared between UI thread and audio thread with mutex protection
struct LooperState {
  std::vector<double> buffer;      // recording buffer (mono, normalized -1.0 to 1.0)
  LooperMode mode = LooperMode::STOPPED;
  size_t playPosition = 0;          // current playback position in buffer
  std::mutex mutex;                // protects buffer and mode
  
  // Clears recorded audio and returns looper to stopped state.
  void Clear() {
    std::lock_guard<std::mutex> lock(mutex);
    buffer.clear();
    playPosition = 0;
    mode = LooperMode::STOPPED;
  }
  
  // Starts a new recording by resetting buffer and position.
  void StartRecord() {
    std::lock_guard<std::mutex> lock(mutex);
    buffer.clear();
    playPosition = 0;
    mode = LooperMode::REC;
  }
  
  // Finishes recording and switches looper to playback mode.
  void StopRecordAndPlay() {
    std::lock_guard<std::mutex> lock(mutex);
    playPosition = 0;
    mode = LooperMode::PLAY;
  }
  
  // Stops loop playback/recording without deleting recorded buffer.
  void StopPlayback() {
    std::lock_guard<std::mutex> lock(mutex);
    mode = LooperMode::STOPPED;
  }
};

// StreamParams: immutable snapshot handed to the audio thread, published via
// atomic pointer. The audio callback never touches UI-owned state.
struct StreamParams {
  long frames;
  long inType;
  long outType;
  ASIOBufferInfo buffers[2];
};

// Runtime driver state managed mostly by the UI thread.
struct DriverState {              // UI thread only (srCurrent is shared)
  bool loaded = false;
  std::string name;
  long version = 0;
  long numIn = 0, numOut = 0;
  long bMin = 0, bMax = 0, bPref = 0, bGran = 0;
  std::atomic<double> srCurrent{0.0};   // written by driver thread on rate change
  double srWanted = 48000.0;
  long inChannel = 0, outChannel = 0;
  long bufferSize = 0;            // 0 = driver preferred
  long inType = 0, outType = 0;
  bool buffersCreated = false;
  bool started = false;

  // Explicit reset instead of whole-struct assignment: the atomic member
  // makes the implicit copy-assignment deleted.
  // Resets all cached driver/runtime fields to defaults.
  void Reset()
  {
    loaded = false;
    name.clear();
    version = 0;
    numIn = numOut = 0;
    bMin = bMax = bPref = bGran = 0;
    srCurrent.store(0.0, std::memory_order_relaxed);
    srWanted = 48000.0;
    inChannel = outChannel = 0;
    bufferSize = 0;
    inType = outType = 0;
    buffersCreated = false;
    started = false;
  }
};

HINSTANCE g_hInst = nullptr;
HWND      g_main = nullptr;
HWND      g_opts = nullptr;
DriverState g_drv;
LooperState g_looper;
AsioDrivers* g_drivers = nullptr;   // our own instance; no SDK global needed
std::atomic<bool>          g_resetRequested{false};
std::atomic<StreamParams*> g_active{nullptr};
ASIOCallbacks g_callbacks{};
bool g_driverOpInProgress = false;
bool g_optionsUiSyncInProgress = false;
bool g_skipNextOptionsActivateRefresh = false;
bool g_unloadInProgress = false;
bool g_asioInitialized = false;
char g_iniPath[MAX_PATH] = {};

struct SavedSettings {
  std::string driverName;
  double sampleRate = 48000.0;
  long inChannel = 0;
  long outChannel = 0;
  long bufferSize = 0;
};

// Lazily creates and returns the ASIO driver-list helper object.
AsioDrivers* EnsureAsioDrivers()
{
  if (!g_drivers) g_drivers = new AsioDrivers();
  return g_drivers;
}

// forward decls (mutually recursive UI helpers)
std::vector<std::string> EnumDrivers();
bool LoadDriver(const std::string& name, HWND sysRef);
void UnloadDriverInternal();
void StopStream();
void UpdateToggleText();
void UpdateStatus();
void UpdateInfo();
void RefreshOptionsControls();
void SafeRefreshOptions();
void ApplyOptionsFromDialog(HWND hopts);
void OpenOptions();
void SaveSettings();

void InitIniPath()
{
  DWORD len = GetModuleFileNameA(nullptr, g_iniPath, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) {
    std::strcpy(g_iniPath, "cindylooper.ini");
    return;
  }

  for (int i = static_cast<int>(len) - 1; i >= 0; --i) {
    if (g_iniPath[i] == '\\' || g_iniPath[i] == '/') {
      std::strcpy(g_iniPath + i + 1, "cindylooper.ini");
      return;
    }
  }
  std::strcpy(g_iniPath, "cindylooper.ini");
}

bool DriverExists(const std::vector<std::string>& names, const std::string& name)
{
  return std::find(names.begin(), names.end(), name) != names.end();
}

bool LoadSavedSettings(SavedSettings* out)
{
  if (!out) return false;

  char driver[256] = {};
  GetPrivateProfileStringA(kIniSectionAudio, "Driver", "", driver, sizeof(driver), g_iniPath);
  if (!driver[0]) return false;

  out->driverName = driver;
  out->sampleRate = GetPrivateProfileIntA(kIniSectionAudio, "SampleRate", 48000, g_iniPath);
  out->inChannel = GetPrivateProfileIntA(kIniSectionAudio, "InputChannel", 0, g_iniPath);
  out->outChannel = GetPrivateProfileIntA(kIniSectionAudio, "OutputChannel", 0, g_iniPath);
  out->bufferSize = GetPrivateProfileIntA(kIniSectionAudio, "BufferSize", 0, g_iniPath);
  return true;
}

void ApplySavedSettingsToDriver(const SavedSettings& s)
{
  if (g_drv.numIn > 0) g_drv.inChannel = Clamp(s.inChannel, 0L, g_drv.numIn - 1);
  else g_drv.inChannel = 0;
  if (g_drv.numOut > 0) g_drv.outChannel = Clamp(s.outChannel, 0L, g_drv.numOut - 1);
  else g_drv.outChannel = 0;

  g_drv.bufferSize = s.bufferSize;
  if (g_drv.bufferSize > 0) {
    if (g_drv.bufferSize < g_drv.bMin) g_drv.bufferSize = g_drv.bMin;
    if (g_drv.bufferSize > g_drv.bMax) g_drv.bufferSize = g_drv.bMax;
  }

  g_drv.srWanted = s.sampleRate > 0.0 ? s.sampleRate : 48000.0;
}

bool RestoreSavedSettings()
{
  SavedSettings saved;
  if (!LoadSavedSettings(&saved)) return false;

  const std::vector<std::string> names = EnumDrivers();
  if (!DriverExists(names, saved.driverName)) return false;
  if (!LoadDriver(saved.driverName, g_main)) return false;

  ApplySavedSettingsToDriver(saved);
  UpdateToggleText();
  UpdateStatus();
  return true;
}

void SaveSettings()
{
  if (!g_drv.loaded || !g_iniPath[0]) return;

  char value[64];
  WritePrivateProfileStringA(kIniSectionAudio, "Driver", g_drv.name.c_str(), g_iniPath);

  std::sprintf(value, "%.0f", g_drv.srWanted);
  WritePrivateProfileStringA(kIniSectionAudio, "SampleRate", value, g_iniPath);

  std::sprintf(value, "%ld", g_drv.inChannel);
  WritePrivateProfileStringA(kIniSectionAudio, "InputChannel", value, g_iniPath);

  std::sprintf(value, "%ld", g_drv.outChannel);
  WritePrivateProfileStringA(kIniSectionAudio, "OutputChannel", value, g_iniPath);

  std::sprintf(value, "%ld", g_drv.bufferSize);
  WritePrivateProfileStringA(kIniSectionAudio, "BufferSize", value, g_iniPath);
}

// Re-reads capabilities and runtime defaults from the currently loaded driver.
void RefreshLoadedDriverState()
{
  if (!g_drv.loaded) return;

  ASIOGetChannels(&g_drv.numIn, &g_drv.numOut);
  ASIOGetBufferSize(&g_drv.bMin, &g_drv.bMax, &g_drv.bPref, &g_drv.bGran);
  ASIOSampleRate srApi{};
  if (ASIOGetSampleRate(&srApi) == ASE_OK) {
    double sr = FromAsioRate(srApi);
    g_drv.srCurrent.store(sr);
    if (sr > 0.0) g_drv.srWanted = sr;
  }
}

// --------------------------------------------------------------- ASIO glue
// Enumerates available ASIO driver names from the SDK driver list.
std::vector<std::string> EnumDrivers()
{
  std::vector<std::string> out;
  AsioDrivers* d = EnsureAsioDrivers();

  char  store[kMaxDrivers][kAsioNameLen] = {};
  char* ptrs[kMaxDrivers];
  for (int i = 0; i < kMaxDrivers; ++i) ptrs[i] = store[i];

  long n = kMaxDrivers;
  // Compiles against both historical forms:
  //   bool getDriverNames(char**, long&)   (SDK 2.3.x � writes back n)
  //   long getDriverNames(char**, long)
  // We recover the real names by skipping empty slots either way.
  d->getDriverNames(ptrs, n);

  for (int i = 0; i < kMaxDrivers; ++i) {
    std::string s(store[i]);
    if (!s.empty()) out.push_back(s);
  }
  return out;
}

// Stops active stream and fully unloads the currently selected ASIO driver.
void UnloadDriverInternal()
{
  if (g_unloadInProgress) return;
  g_unloadInProgress = true;

  StopStream();

  if (g_asioInitialized) {
    __try {
      ASIOExit();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      // Some drivers are unstable during teardown; keep the UI alive.
    }
    g_asioInitialized = false;
  }

  if (g_drivers) {
    __try {
      g_drivers->removeCurrentDriver();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      // Keep app alive even if the vendor unload path faults.
    }
  }

  g_drv.Reset();
  g_unloadInProgress = false;
}

void UnloadDriver()
{
  UnloadDriverInternal();
}

// Loads and initializes one ASIO driver, then caches its capabilities.
bool LoadDriver(const std::string& name, HWND sysRef)
{
  UnloadDriver();
  g_drv.Reset();
  AsioDrivers* d = EnsureAsioDrivers();

  std::vector<char> nm(name.begin(), name.end());
  nm.push_back('\0');                    // loadDriver takes char*, not const
  if (!d->loadDriver(nm.data())) {
    MessageBoxA(g_main, "Impossibile caricare il driver.", kAppTitle, MB_ICONERROR);
    return false;
  }

  ASIODriverInfo di{};
  di.asioVersion = 2;
  di.sysRef = sysRef;
  if (ASIOInit(&di) != ASE_OK) {
    char msg[256];
    sprintf(msg, "ASIOInit fallita:\n%s",
            di.errorMessage[0] ? di.errorMessage : name.c_str());
    MessageBoxA(g_main, msg, kAppTitle, MB_ICONERROR);
    d->removeCurrentDriver();
    return false;
  }

  g_asioInitialized = true;
  g_drv.loaded  = true;
  g_drv.name    = name;
  g_drv.version = di.driverVersion;
  RefreshLoadedDriverState();
  if (g_drv.srCurrent.load() <= 0.0) g_drv.srWanted = 48000.0;
  g_drv.inChannel = 0;
  g_drv.outChannel = 0;
  g_drv.bufferSize = 0;
  return true;
}

// Main audio callback: handles passthrough, record, and loop playback.
void OnBufferSwitch(long index, ASIOBool /*directProcess*/)
{
  StreamParams* p = g_active.load(std::memory_order_acquire);
  if (!p) return;
  const long wIn = SampleWidth(p->inType), wOut = SampleWidth(p->outType);
  if (wIn == 0 || wOut == 0) { ASIOOutputReady(); return; }

  const unsigned char* src = static_cast<const unsigned char*>(p->buffers[0].buffers[index]);
  unsigned char*       dst = static_cast<unsigned char*>(p->buffers[1].buffers[index]);
  
  LooperMode currentMode;
  {
    std::lock_guard<std::mutex> lock(g_looper.mutex);
    currentMode = g_looper.mode;
  }
  
  if (currentMode == LooperMode::REC) {
    // Record: copy input to buffer, pass through to output
    for (long i = 0; i < p->frames; ++i) {
      double sample = ReadSample(src + i * wIn, p->inType);
      g_looper.buffer.push_back(sample);
      WriteSample(dst + i * wOut, p->outType, sample);
    }
  } else if (currentMode == LooperMode::PLAY) {
    // Playback: read from looper buffer in loop, write to output
    std::lock_guard<std::mutex> lock(g_looper.mutex);
    if (!g_looper.buffer.empty()) {
      for (long i = 0; i < p->frames; ++i) {
        double sample = g_looper.buffer[g_looper.playPosition];
        WriteSample(dst + i * wOut, p->outType, sample);
        g_looper.playPosition = (g_looper.playPosition + 1) % g_looper.buffer.size();
      }
    }
  } else {
    // Passthrough when stopped
    for (long i = 0; i < p->frames; ++i)
      WriteSample(dst + i * wOut, p->outType, ReadSample(src + i * wIn, p->inType));
  }
  ASIOOutputReady();
}

// ASIO callback for sample-rate changes notified by the driver.
void OnRateChange(ASIOSampleRate rate) { g_drv.srCurrent.store(FromAsioRate(rate)); }

// Time-info callback wrapper that reuses the plain buffer callback path.
ASIOTime* OnBufferSwitchTimeInfo(ASIOTime*, long index, ASIOBool direct)
{
  OnBufferSwitch(index, direct);
  return nullptr;
}

// Generic ASIO message callback used for reset/support notifications.
long OnAsioMessage(long selector, long value, void* /*message*/, double* /*opt*/)
{
  switch (selector) {
    case kAsioSelectorSupported:
      return (value == kAsioEngineVersion || value == kAsioResetRequest ||
              value == kAsioBufferSizeChange || value == kAsioResyncRequest ||
              value == kAsioLatenciesChanged) ? 1 : 0;
    case kAsioEngineVersion:    return 2;
    case kAsioSupportsTimeInfo: return 0;    // plain bufferSwitch only
    case kAsioSupportsTimeCode: return 0;
    case kAsioResetRequest:
    case kAsioBufferSizeChange:
      g_resetRequested.store(true, std::memory_order_relaxed);
      return 1;
    case kAsioResyncRequest:
    case kAsioLatenciesChanged: return 1;
    default:                    return 0;
  }
}

// Registers function pointers used by ASIO for audio and control callbacks.
void SetupCallbacks()
{
  g_callbacks.bufferSwitch         = &OnBufferSwitch;
  g_callbacks.sampleRateDidChange  = &OnRateChange;
  g_callbacks.asioMessage          = &OnAsioMessage;
  g_callbacks.bufferSwitchTimeInfo = &OnBufferSwitchTimeInfo;
}

// Creates ASIO buffers and starts real-time streaming with current settings.
bool StartStream(HWND parent)
{
  if (g_drv.started) return true;

  if (!g_drv.loaded) {
    std::vector<std::string> names = EnumDrivers();
    if (names.empty()) {
      MessageBoxA(parent, "Nessun driver ASIO trovato.", kAppTitle, MB_ICONERROR);
      return false;
    }
    if (!LoadDriver(names[0], parent)) return false;
  }
  if (g_drv.numIn <= 0 || g_drv.numOut <= 0) {
    MessageBoxA(parent, "Il driver non espone canali di ingresso o di uscita.",
                kAppTitle, MB_ICONERROR);
    return false;
  }

  // Sample rate: apply if accepted, otherwise keep the driver's own.
  double target = g_drv.srWanted;
  if (ASIOCanSampleRate(ToAsioRate(target)) == ASE_OK &&
      g_drv.srCurrent.load() != target)
    ASIOSetSampleRate(ToAsioRate(target));
  ASIOSampleRate srApi{};
  ASIOGetSampleRate(&srApi);
  g_drv.srCurrent.store(FromAsioRate(srApi));

  // Buffer size.
  long bufsz = g_drv.bufferSize ? g_drv.bufferSize : g_drv.bPref;
  if (bufsz < g_drv.bMin) bufsz = g_drv.bMin;
  if (bufsz > g_drv.bMax) bufsz = g_drv.bMax;

  auto* p = new StreamParams{};
  p->buffers[0].isInput = ASIOTrue;  p->buffers[0].channelNum = g_drv.inChannel;
  p->buffers[1].isInput = ASIOFalse; p->buffers[1].channelNum = g_drv.outChannel;
  SetupCallbacks();
  if (ASIOCreateBuffers(p->buffers, 2, bufsz, &g_callbacks) != ASE_OK) {
    delete p;
    MessageBoxA(parent, "ASIOCreateBuffers fallita.", kAppTitle, MB_ICONERROR);
    return false;
  }
  g_drv.buffersCreated = true;
  g_drv.bufferSize = bufsz;

  ASIOChannelInfo ci{};
  ci.channel = g_drv.inChannel;  ci.isInput = ASIOTrue;
  ASIOGetChannelInfo(&ci);
  g_drv.inType = ci.type;
  ci.channel = g_drv.outChannel; ci.isInput = ASIOFalse;
  ASIOGetChannelInfo(&ci);
  g_drv.outType = ci.type;

  p->frames = bufsz;
  p->inType = g_drv.inType;
  p->outType = g_drv.outType;

  if (SampleWidth(p->inType) == 0 || SampleWidth(p->outType) == 0) {
    char msg[160];
    sprintf(msg, "Formato campioni non gestito (in: %ld, out: %ld).\n"
                 "Gestiti: int16 / int24 / int32 / float32 LSB.",
            p->inType, p->outType);
    StopStream();   // disposes the buffers just created
    delete p;
    MessageBoxA(parent, msg, kAppTitle, MB_ICONERROR);
    return false;
  }

  g_active.store(p, std::memory_order_release);
  if (ASIOStart() != ASE_OK) {
    StopStream();   // publishes nullptr, disposes buffers, deletes p
    MessageBoxA(parent, "ASIOStart fallita.", kAppTitle, MB_ICONERROR);
    return false;
  }
  g_drv.started = true;
  return true;
}

// Stops ASIO processing and disposes callback snapshot and driver buffers.
void StopStream()
{
  // Order matters: detach first (callback becomes a no-op), then ASIOStop,
  // only then free the snapshot and the driver buffers.
  StreamParams* p = g_active.exchange(nullptr);
  if (g_drv.started) { ASIOStop(); g_drv.started = false; }
  delete p;
  if (g_drv.buffersCreated) { ASIODisposeBuffers(); g_drv.buffersCreated = false; }
}

// -------------------------------------------------------------- UI helpers
// Convenience helper to create one Win32 control and apply default GUI font.
HWND AddControl(HWND parent, const char* cls, const char* text, DWORD style,
                int x, int y, int w, int h, int id)
{
  HWND c = CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                           x, y, w, h, parent,
                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                           g_hInst, nullptr);
  SendMessageA(c, WM_SETFONT,
               reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
  return c;
}

// Finds a combobox item by its associated numeric item-data value.
int FindComboItemByData(HWND h, long data)
{
  int n = static_cast<int>(SendMessageA(h, CB_GETCOUNT, 0, 0));
  for (int i = 0; i < n; ++i)
    if (static_cast<long>(SendMessageA(h, CB_GETITEMDATA, i, 0)) == data) return i;
  return CB_ERR;
}

// Selects combobox item by item-data, with fallback to first element.
void SelectComboItemByData(HWND h, long data)
{
  int i = FindComboItemByData(h, data);
  if (i == CB_ERR && SendMessageA(h, CB_GETCOUNT, 0, 0) > 0) i = 0;
  if (i != CB_ERR) SendMessageA(h, CB_SETCURSEL, i, 0);
}

// Returns currently selected combobox item-data, or fallback on no selection.
long SelectedComboData(HWND h, long fallback)
{
  int i = static_cast<int>(SendMessageA(h, CB_GETCURSEL, 0, 0));
  if (i == CB_ERR) return fallback;
  return static_cast<long>(SendMessageA(h, CB_GETITEMDATA, i, 0));
}

// Selects combobox item by visible text, with fallback to first entry.
void SelectComboItemByText(HWND h, const std::string& text)
{
  int n = static_cast<int>(SendMessageA(h, CB_GETCOUNT, 0, 0));
  for (int i = 0; i < n; ++i) {
    int len = static_cast<int>(SendMessageA(h, CB_GETLBTEXTLEN, i, 0));
    if (len < 0) continue;
    std::vector<char> buf(static_cast<size_t>(len) + 1, '\0');
    if (SendMessageA(h, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(buf.data())) == CB_ERR) continue;
    if (text == buf.data()) { SendMessageA(h, CB_SETCURSEL, i, 0); return; }
  }
  if (n > 0) SendMessageA(h, CB_SETCURSEL, 0, 0);
}

// Populates input/output channel combobox from current driver channels.
void FillChannelCombo(HWND h, bool input)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  long count = input ? g_drv.numIn : g_drv.numOut;
  for (long i = 0; i < count; ++i) {
    char name[kAsioNameLen] = "";
    ASIOChannelInfo ci{};
    ci.channel = i;
    ci.isInput = input ? ASIOTrue : ASIOFalse;
    if (ASIOGetChannelInfo(&ci) == ASE_OK) {
      std::memcpy(name, ci.name, kAsioNameLen - 1);
      name[kAsioNameLen - 1] = '\0';
    }
    char label[96];
    sprintf(label, "%s %ld  %s", input ? "In" : "Out", i + 1, name);
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(i));
  }
  SelectComboItemByData(h, input ? g_drv.inChannel : g_drv.outChannel);
}

// Populates available sample-rate choices supported by the current driver.
void FillRateCombo(HWND h)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i < kNumRates; ++i) {
    if (g_drv.loaded && ASIOCanSampleRate(ToAsioRate(kRates[i])) != ASE_OK) continue;
    char label[64];
    sprintf(label, "%.0f Hz", kRates[i]);
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(i));
  }
  int n = static_cast<int>(SendMessageA(h, CB_GETCOUNT, 0, 0));
  int sel = n > 0 ? 0 : CB_ERR;
  for (int i = 0; i < n; ++i) {
    int ri = static_cast<int>(SendMessageA(h, CB_GETITEMDATA, i, 0));
    if (kRates[ri] == g_drv.srWanted) { sel = i; break; }
  }
  if (sel != CB_ERR) {
    SendMessageA(h, CB_SETCURSEL, sel, 0);
    g_drv.srWanted = kRates[static_cast<int>(SendMessageA(h, CB_GETITEMDATA, sel, 0))];
  }
}

// Populates buffer-size choices derived from driver limits and granularity.
void FillBufferCombo(HWND h)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  std::vector<long> cands;
  cands.push_back(g_drv.bPref);
  long v = g_drv.bMin;
  while (static_cast<long>(cands.size()) < 12 && v > 0 && v <= g_drv.bMax) {
    if (std::find(cands.begin(), cands.end(), v) == cands.end()) cands.push_back(v);
    v = (g_drv.bGran > 0) ? v + g_drv.bGran : v * 2;
  }
  if (cands.size() < 14 &&
      std::find(cands.begin(), cands.end(), g_drv.bMax) == cands.end())
    cands.push_back(g_drv.bMax);

  for (long c : cands) {
    char label[64];
    sprintf(label, "%ld campioni", c);
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(c));
  }
  SelectComboItemByData(h, g_drv.bufferSize ? g_drv.bufferSize : g_drv.bPref);
}

// Refreshes the driver list combobox and auto-loads the first driver if needed.
void FillDriverCombo(HWND h)
{
  g_optionsUiSyncInProgress = true;
  std::vector<std::string> names = EnumDrivers();
  SendMessageA(h, CB_RESETCONTENT, 0, 0);

  for (const std::string& n : names)
  {
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n.c_str()));
    SendMessageA(h, CB_SETITEMDATA, idx, idx);
  }

  if (g_drv.loaded) {
    SelectComboItemByText(h, g_drv.name);
  } else if (!names.empty()) {
    SendMessageA(h, CB_SETCURSEL, 0, 0);
  }
  g_optionsUiSyncInProgress = false;
}

// Refreshes all option controls to reflect current driver configuration.
void RefreshOptionsControls()
{
  if (!g_opts) return;
  FillChannelCombo(GetDlgItem(g_opts, IDC_CMB_IN), true);
  FillChannelCombo(GetDlgItem(g_opts, IDC_CMB_OUT), false);
  FillRateCombo(GetDlgItem(g_opts, IDC_CMB_RATE));
  FillBufferCombo(GetDlgItem(g_opts, IDC_CMB_BUFFER));
  UpdateInfo();
}

// Centralized safe refresh path for the options window.
void SafeRefreshOptions()
{
  if (!g_opts || g_driverOpInProgress) return;

  g_driverOpInProgress = true;
  g_optionsUiSyncInProgress = true;

  if (g_drv.loaded) {
    const std::string name = g_drv.name;
    const long inChannel = g_drv.inChannel;
    const long outChannel = g_drv.outChannel;
    const long bufferSize = g_drv.bufferSize;
    const double wantedRate = g_drv.srWanted;

    if (LoadDriver(name, g_main)) {
      if (g_drv.numIn > 0) g_drv.inChannel = Clamp(inChannel, 0L, g_drv.numIn - 1);
      else g_drv.inChannel = 0;
      if (g_drv.numOut > 0) g_drv.outChannel = Clamp(outChannel, 0L, g_drv.numOut - 1);
      else g_drv.outChannel = 0;
      g_drv.bufferSize = bufferSize;
      g_drv.srWanted = wantedRate;
    }
  }

  HWND hDrv = GetDlgItem(g_opts, IDC_CMB_DRIVER);
  std::string wanted = g_drv.name;
  FillDriverCombo(hDrv);
  if (!wanted.empty()) SelectComboItemByText(hDrv, wanted);

  RefreshOptionsControls();
  UpdateToggleText();
  UpdateStatus();
  g_optionsUiSyncInProgress = false;
  g_driverOpInProgress = false;
}

// ---------------------------------------------------------------- status UI
// Updates AVVIA/FERMA label according to stream running state.
void UpdateToggleText()
{
  SetWindowTextA(GetDlgItem(g_main, IDC_BTN_TOGGLE),
                 g_drv.started ? "FERMA" : "AVVIA");
}

// Updates main window status text with stream and latency information.
void UpdateStatus()
{
  char s[512];
  if (g_drv.started) {
    long il = 0, ol = 0;
    ASIOGetLatencies(&il, &ol);
    double sr = g_drv.srCurrent.load();
    double latms = sr > 0 ? (il + ol) * 1000.0 / sr : 0.0;
    sprintf(s, "ATTIVO\r\n%s\r\n%.0f Hz | %ld campioni | ~%.1f ms\r\nIn: %s | Out: %s",
            g_drv.name.c_str(), sr, g_drv.bufferSize, latms,
            FormatTypeName(g_drv.inType), FormatTypeName(g_drv.outType));
  } else if (g_drv.loaded) {
    sprintf(s, "Fermo\r\n%s (%ld in / %ld out)",
            g_drv.name.c_str(), g_drv.numIn, g_drv.numOut);
  } else {
    strcpy(s, "Fermo\r\nNessun driver\r\nApri Opzioni audio");
  }
  SetWindowTextA(GetDlgItem(g_main, IDC_ST_STATUS), s);
}

// Updates detailed driver info panel in the options window.
void UpdateInfo()
{
  if (!g_opts) return;
  if (!g_drv.loaded) {
    SetWindowTextA(GetDlgItem(g_opts, IDC_ST_INFO), "Nessun driver caricato.");
    return;
  }
  char s[512];
  double sr = g_drv.srCurrent.load();
  sprintf(s, "Driver: %s (v%ld)\r\nCanali: %ld in / %ld out\r\nBuffer: %ld..%ld (pref %ld)\r\nSample rate: %.0f Hz",
          g_drv.name.c_str(), g_drv.version, g_drv.numIn, g_drv.numOut,
          g_drv.bMin, g_drv.bMax, g_drv.bPref, sr);
  if (g_drv.started) {
    long il = 0, ol = 0;
    ASIOGetLatencies(&il, &ol);
    double latms = sr > 0 ? (il + ol) * 1000.0 / sr : 0.0;
    sprintf(s + strlen(s), "\r\nLatenza (in+out): ~%.1f ms\r\nIn: %s | Out: %s",
            latms, FormatTypeName(g_drv.inType), FormatTypeName(g_drv.outType));
  }
  SetWindowTextA(GetDlgItem(g_opts, IDC_ST_INFO), s);
}

// Handles user parameter changes, stopping stream if live reconfigure is needed.
void ParamChanged()
{
  if (g_drv.started) {
    StopStream();
    UpdateToggleText();
    MessageBoxA(g_main, "Parametro modificato: premi di nuovo AVVIA.",
                kAppTitle, MB_ICONINFORMATION);
  }
  UpdateStatus();
  UpdateInfo();
}

// Applies staged options only when user confirms with OK.
void ApplyOptionsFromDialog(HWND hopts)
{
  HWND hDrv = GetDlgItem(hopts, IDC_CMB_DRIVER);
  int sel = static_cast<int>(SendMessageA(hDrv, CB_GETCURSEL, 0, 0));
  if (sel == CB_ERR) {
    MessageBoxA(hopts, "Seleziona un driver.", kAppTitle, MB_ICONINFORMATION);
    return;
  }

  int len = static_cast<int>(SendMessageA(hDrv, CB_GETLBTEXTLEN, sel, 0));
  if (len < 0) return;
  std::vector<char> name(static_cast<size_t>(len) + 1, '\0');
  if (SendMessageA(hDrv, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(name.data())) == CB_ERR) return;

  bool driverChanged = (!g_drv.loaded || g_drv.name != name.data());
  if (driverChanged) {
    if (!LoadDriver(name.data(), g_main)) return;
    RefreshOptionsControls();
  }

  long inSel = SelectedComboData(GetDlgItem(hopts, IDC_CMB_IN), g_drv.inChannel);
  long outSel = SelectedComboData(GetDlgItem(hopts, IDC_CMB_OUT), g_drv.outChannel);
  long bufSel = SelectedComboData(GetDlgItem(hopts, IDC_CMB_BUFFER), g_drv.bufferSize);
  long rateIdx = SelectedComboData(GetDlgItem(hopts, IDC_CMB_RATE), -1);

  if (inSel >= 0 && inSel < g_drv.numIn) g_drv.inChannel = inSel;
  if (outSel >= 0 && outSel < g_drv.numOut) g_drv.outChannel = outSel;
  if (bufSel > 0) g_drv.bufferSize = bufSel;
  if (rateIdx >= 0 && rateIdx < kNumRates) g_drv.srWanted = kRates[rateIdx];

  SaveSettings();
  ParamChanged();
}

// ------------------------------------------------------------ options window
// Handles selection change of the ASIO driver combobox.
void OnDriverComboChange(HWND hopts)
{
  if (g_driverOpInProgress || g_optionsUiSyncInProgress) return;
  HWND hDrv = GetDlgItem(hopts, IDC_CMB_DRIVER);
  int i = static_cast<int>(SendMessageA(hDrv, CB_GETCURSEL, 0, 0));
  if (i == CB_ERR) return;

  int len = static_cast<int>(SendDlgItemMessageA(hopts, IDC_CMB_DRIVER, CB_GETLBTEXTLEN, i, 0));
  if (len < 0) return;
  std::vector<char> name(static_cast<size_t>(len) + 1, '\0');
  if (SendDlgItemMessageA(hopts, IDC_CMB_DRIVER, CB_GETLBTEXT, i,
                          reinterpret_cast<LPARAM>(name.data())) == CB_ERR) return;
  if (g_drv.loaded && g_drv.name == name.data()) return;
  if (LoadDriver(name.data(), g_main)) RefreshOptionsControls();
  ParamChanged();
}

// Opens vendor ASIO control panel for the currently loaded driver.
void ShowAsioControlPanel()
{
  if (!g_drv.loaded) {
    MessageBoxA(g_opts, "Nessun driver ASIO caricato.", kAppTitle, MB_ICONINFORMATION);
    return;
  }
  if (ASIOControlPanel() != ASE_OK) {
    MessageBoxA(g_opts, "Impossibile aprire il pannello di controllo del driver.", kAppTitle, MB_ICONERROR);
  }
}

// Creates (once) and shows the options popup window and its controls.
void OpenOptions()
{
  if (!g_opts) {
    RECT rc{0, 0, 300, 500};
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&rc, style, FALSE);
    g_opts = CreateWindowExA(0, kOptClass, "Opzioni audio", style,
                             CW_USEDEFAULT, CW_USEDEFAULT,
                             rc.right - rc.left, rc.bottom - rc.top,
                             g_main, nullptr, g_hInst, nullptr);
    if (!g_opts) return;

    AddControl(g_opts, "STATIC", "Driver ASIO (in e uscita stanno nello stesso driver):",
               SS_LEFT, 20, 12, 260, 18, 0);
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 32, 196, 240, IDC_CMB_DRIVER);
    AddControl(g_opts, "BUTTON", "Opzioni driver", BS_PUSHBUTTON | WS_TABSTOP,
           218, 30, 80, 24, IDC_BTN_CONTROL_PANEL);
    AddControl(g_opts, "STATIC", "Canale di ingresso:", SS_LEFT, 20, 68, 260, 18, 0);
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 88, 260, 240, IDC_CMB_IN);
    AddControl(g_opts, "STATIC", "Canale di uscita:", SS_LEFT, 20, 124, 260, 18, 0);
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 144, 260, 240, IDC_CMB_OUT);
    AddControl(g_opts, "STATIC", "Frequenza di campionamento:", SS_LEFT, 20, 180, 260, 18, 0);
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 200, 260, 240, IDC_CMB_RATE);
    AddControl(g_opts, "STATIC", "Buffer (latenza):", SS_LEFT, 20, 236, 260, 18, 0);
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 256, 260, 240, IDC_CMB_BUFFER);
    AddControl(g_opts, "STATIC", "", SS_LEFT | WS_BORDER, 20, 292, 260, 160, IDC_ST_INFO);
    AddControl(g_opts, "BUTTON", "OK", BS_PUSHBUTTON | WS_TABSTOP,
               64, 462, 84, 28, IDC_BTN_OK);
    AddControl(g_opts, "BUTTON", "Chiudi", BS_PUSHBUTTON | WS_TABSTOP,
               152, 462, 84, 28, IDC_BTN_CLOSE);
  }
  SafeRefreshOptions();
  ShowWindow(g_opts, SW_SHOW);
  SetForegroundWindow(g_opts);
}

// ------------------------------------------------------------- window procs
// Window procedure for the options popup (controls, combos, refresh actions).
LRESULT CALLBACK OptProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  (void)l;
  switch (m) {
    case kMsgUnloadSelectedDriver:
      if (g_driverOpInProgress) return 0;
      g_driverOpInProgress = true;
      // Keep this path minimal: unload only, avoid re-enumeration/repopulation
      // while driver teardown is in progress.
      UnloadDriver();
      g_skipNextOptionsActivateRefresh = true;
      UpdateToggleText();
      UpdateStatus();
      UpdateInfo();
      g_driverOpInProgress = false;
      return 0;
    case WM_COMMAND: {
      int id = LOWORD(w), note = HIWORD(w);
      if (note == CBN_SELCHANGE && (g_driverOpInProgress || g_optionsUiSyncInProgress)) break;
      if (note != CBN_SELCHANGE) {
        if (id == IDC_BTN_REFRESH) {
          SafeRefreshOptions();
        }
        else if (id == IDC_BTN_OK) {
          ApplyOptionsFromDialog(h);
        }
        else if (id == IDC_BTN_CONTROL_PANEL) ShowAsioControlPanel();
        else if (id == IDC_BTN_CLOSE) ShowWindow(h, SW_HIDE);
        break;
      }
      switch (id) {
        case IDC_CMB_DRIVER:
          // Staged, apply on OK.
          break;
        case IDC_CMB_IN:
          // Staged, apply on OK.
          break;
        case IDC_CMB_OUT:
          // Staged, apply on OK.
          break;
        case IDC_CMB_RATE: {
          // Staged, apply on OK.
          break;
        }
        case IDC_CMB_BUFFER:
          // Staged, apply on OK.
          break;
      }
      break;
    }
    case WM_ACTIVATE:
      // When window regains focus (e.g., after closing ASIO control panel),
      // refresh all controls in case driver settings changed
      if (LOWORD(w) != WA_INACTIVE && !g_driverOpInProgress) {
        if (g_skipNextOptionsActivateRefresh) {
          g_skipNextOptionsActivateRefresh = false;
          break;
        }
        SafeRefreshOptions();
      }
      break;
    case WM_CLOSE:
      ShowWindow(h, SW_HIDE);
      return 0;
  }
  return DefWindowProcA(h, m, w, l);
}

// Window procedure for the main app window and periodic status updates.
LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case kMsgUnloadDriverFromOk:
      if (g_driverOpInProgress) return 0;
      g_driverOpInProgress = true;
      UnloadDriver();
      UpdateToggleText();
      UpdateStatus();
      if (g_opts && IsWindowVisible(g_opts)) SafeRefreshOptions();
      else if (g_opts) UpdateInfo();
      g_driverOpInProgress = false;
      return 0;
    case WM_CREATE:
      AddControl(h, "BUTTON", "Opzioni audio", BS_PUSHBUTTON | WS_TABSTOP,
                 20, 14, 200, 28, IDC_BTN_OPTIONS);
      AddControl(h, "BUTTON", "AVVIA", BS_PUSHBUTTON | WS_TABSTOP,
                 20, 50, 200, 46, IDC_BTN_TOGGLE);
      AddControl(h, "BUTTON", "REC", BS_PUSHBUTTON | WS_TABSTOP,
                 20, 104, 200, 28, IDC_BTN_REC_PLAY);
      AddControl(h, "STATIC", "", SS_LEFT, 14, 140, 212, 58, IDC_ST_STATUS);
      SetTimer(h, 1, 250, nullptr);
      break;
    case WM_TIMER:
      if (g_resetRequested.exchange(false) && g_drv.started) {
        StopStream();
        UpdateToggleText();
        MessageBoxA(h, "Il driver ha richiesto un reset.\nParametri cambiati: premi di nuovo AVVIA.",
                    kAppTitle, MB_ICONINFORMATION);
      }
      UpdateStatus();
      if (g_opts && IsWindowVisible(g_opts)) UpdateInfo();
      break;
    case WM_COMMAND:
      if (LOWORD(w) == IDC_BTN_OPTIONS) {
        OpenOptions();
      } else if (LOWORD(w) == IDC_BTN_TOGGLE) {
        if (g_drv.started) StopStream();
        else StartStream(h);
        UpdateToggleText();
        UpdateStatus();
      } else if (LOWORD(w) == IDC_BTN_REC_PLAY) {
        LooperMode currentMode;
        {
          std::lock_guard<std::mutex> lock(g_looper.mutex);
          currentMode = g_looper.mode;
        }
        if (currentMode == LooperMode::STOPPED || currentMode == LooperMode::PLAY) {
          g_looper.StartRecord();
          SetDlgItemTextA(h, IDC_BTN_REC_PLAY, "STOP");
        } else if (currentMode == LooperMode::REC) {
          if (!g_looper.buffer.empty()) {
            g_looper.StopRecordAndPlay();
            SetDlgItemTextA(h, IDC_BTN_REC_PLAY, "STOP");
          }
        }
      }
      break;
    case WM_DESTROY:
      KillTimer(h, 1);
      UnloadDriver();          // stop -> dispose -> ASIOExit -> remove driver
      PostQuitMessage(0);
      break;
    default:
      return DefWindowProcA(h, m, w, l);
  }
  return 0;
}

} // namespace

// Win32 entry point: registers windows, initializes COM, runs message loop.
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int show)
{
  g_hInst = hInst;
  InitIniPath();

  WNDCLASSA wc{};
  wc.hInstance     = hInst;
  wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon         = LoadIcon(nullptr, IDI_APPLICATION);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpfnWndProc   = &MainProc;
  wc.lpszClassName = kAppClass;
  RegisterClassA(&wc);
  wc.lpfnWndProc   = &OptProc;
  wc.lpszClassName = kOptClass;
  RegisterClassA(&wc);

  if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;

  RECT rc{0, 0, 240, 370};
  DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
  AdjustWindowRect(&rc, style, FALSE);
  g_main = CreateWindowExA(0, kAppClass, kAppTitle, style,
                           CW_USEDEFAULT, CW_USEDEFAULT,
                           rc.right - rc.left, rc.bottom - rc.top,
                           nullptr, nullptr, hInst, nullptr);
  if (!g_main) { CoUninitialize(); return 1; }
  ShowWindow(g_main, show);
  UpdateWindow(g_main);

  if (!RestoreSavedSettings()) {
    OpenOptions();
  }

  MSG msg;
  while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageA(&msg);
  }
  delete g_drivers;   // release the driver-list object before COM teardown
  g_drivers = nullptr;
  CoUninitialize();
  return static_cast<int>(msg.wParam);
}