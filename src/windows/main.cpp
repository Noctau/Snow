#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
// Windows SDK and GDI+ declarations require this include order.
// clang-format off
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
// clang-format on
#include "../menu.hpp"
#include "../window_tracking.hpp"
#include "raster.hpp"
#include <atomic>
#include <chrono>
#include <commdlg.h>
#include <cstring>
#include <dwmapi.h>
#include <memory>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <string>
#include <wtsapi32.h>

namespace {
namespace gd = Gdiplus;
using namespace snow;
constexpr wchar_t key[] = L"Software\\Noctau\\Snow";
constexpr wchar_t runKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr UINT trayEvent = WM_APP + 1;
constexpr UINT frameEvent = WM_APP + 3;
HINSTANCE instance;
HWND host;
UINT taskbarCreated;
NOTIFYICONDATAW tray{};
Settings cfg;
std::unique_ptr<gd::Bitmap> picture, badgeImage;
bool suspended = false, locked = false, eco = false, smoke = false;
unsigned smokeFrames = 0;
HANDLE queueTimer = nullptr;
std::atomic_bool framePending{false};
double previous = 0, nextPowerCheck = 0;
WindowTracking tracking;
int currentRate = 0;
DWORD readNumber(const wchar_t *name, DWORD fallback, DWORD limit) {
  DWORD value = 0, size = sizeof value;
  if (RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_DWORD, nullptr,
                   &value, &size) != ERROR_SUCCESS)
    return fallback;
  return std::min(value, limit);
}
bool writeValue(const wchar_t *path, const wchar_t *name, DWORD type,
                const void *bytes, DWORD size) {
  HKEY k = nullptr;
  if (RegCreateKeyExW(HKEY_CURRENT_USER, path, 0, nullptr, 0, KEY_SET_VALUE,
                      nullptr, &k, nullptr) != ERROR_SUCCESS)
    return false;
  auto err =
      RegSetValueExW(k, name, 0, type, static_cast<const BYTE *>(bytes), size);
  RegCloseKey(k);
  return err == ERROR_SUCCESS;
}
std::wstring readText(const wchar_t *path, const wchar_t *name) {
  DWORD bytes = 0;
  if (RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_REG_SZ, nullptr,
                   nullptr, &bytes) != ERROR_SUCCESS ||
      bytes > 131072)
    return {};
  std::vector<wchar_t> text(bytes / sizeof(wchar_t) + 1);
  if (RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_REG_SZ, nullptr,
                   text.data(), &bytes) != ERROR_SUCCESS)
    return {};
  return text.data();
}
bool writeText(const wchar_t *path, const wchar_t *name,
               const std::wstring &text) {
  return writeValue(path, name, REG_SZ, text.c_str(),
                    DWORD((text.size() + 1) * sizeof(wchar_t)));
}
bool loadImage(const std::wstring &path, std::unique_ptr<gd::Bitmap> &target) {
  if (path.empty())
    return false;
  auto image = std::make_unique<gd::Bitmap>(path.c_str());
  if (image->GetLastStatus() != gd::Ok || !image->GetWidth() ||
      !image->GetHeight())
    return false;
  // Keep a small decoded image so the original file can be moved or replaced.
  auto copy = std::make_unique<gd::Bitmap>(112, 96, PixelFormat32bppPARGB);
  float k = std::min(112.f / image->GetWidth(), 96.f / image->GetHeight());
  float w = image->GetWidth() * k, h = image->GetHeight() * k;
  gd::Graphics g(copy.get());
  g.SetInterpolationMode(gd::InterpolationModeHighQualityBicubic);
  if (g.DrawImage(image.get(), gd::RectF((112 - w) / 2, 96 - h, w, h)) !=
      gd::Ok)
    return false;
  target = std::move(copy);
  return true;
}
bool importImage(const wchar_t *path, bool vehicle) {
  std::unique_ptr<gd::Bitmap> image;
  if (!loadImage(path, image))
    return false;
  PWSTR local = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)))
    return false;
  std::wstring dir = std::wstring(local) + L"\\Noctau\\Snow";
  CoTaskMemFree(local);
  int status = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
  if (status != ERROR_SUCCESS && status != ERROR_ALREADY_EXISTS &&
      status != ERROR_FILE_EXISTS)
    return false;
  const auto file = dir + (vehicle ? L"\\picture.png" : L"\\badge.png");
  const auto tmp = file + L".tmp";
  UINT n = 0, size = 0;
  if (gd::GetImageEncodersSize(&n, &size) != gd::Ok || !size)
    return false;
  std::vector<BYTE> bytes(size);
  auto codecs = reinterpret_cast<gd::ImageCodecInfo *>(bytes.data());
  if (gd::GetImageEncoders(n, size, codecs) != gd::Ok)
    return false;
  for (UINT i = 0; i < n; ++i) {
    if (wcscmp(codecs[i].MimeType, L"image/png") != 0)
      continue;
    if (image->Save(tmp.c_str(), &codecs[i].Clsid, nullptr) != gd::Ok)
      return false;
    if (!MoveFileExW(tmp.c_str(), file.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
      DeleteFileW(tmp.c_str());
      return false;
    }
    if (!writeText(key, vehicle ? L"Picture" : L"Badge", file))
      return false;
    (vehicle ? picture : badgeImage) = std::move(image);
    return true;
  }
  return false;
}
void preferences(bool save) {
  auto field = [&](const wchar_t *name, auto &target, DWORD limit) {
    DWORD v = target;
    if (save)
      writeValue(key, name, REG_DWORD, &v, sizeof v);
    else
      target = readNumber(name, v, limit);
  };
  field(L"Weather", cfg.weather, 2);
  field(L"Wind", cfg.wind, 2);
  field(L"Tool", cfg.tool, 2);
  field(L"Scene", cfg.scene, 3);
  field(L"Vehicle", cfg.vehicle, 5);
  field(L"Lights", cfg.lights, 1);
  field(L"Power", cfg.power, 1);
  field(L"Fullscreen", cfg.fullscreen, 1);
  field(L"Paused", cfg.paused, 1);
  field(L"AutoPlow", cfg.autoPlow, 1);
}

// Copy premultiplied pixels once, while the resource stream is still alive.
std::vector<uint32_t> loadWinterArt() {
  HRSRC res = FindResourceW(instance, MAKEINTRESOURCEW(2), RT_RCDATA);
  if (!res)
    return {};
  const auto *bytes =
      static_cast<const BYTE *>(LockResource(LoadResource(instance, res)));
  if (!bytes)
    return {};
  IStream *stream = SHCreateMemStream(bytes, SizeofResource(instance, res));
  if (!stream)
    return {};
  std::vector<uint32_t> pixels;
  {
    gd::Bitmap sheet(stream);
    constexpr int width = sheetWidth * artScale,
                  height = sheetHeight * artScale;
    gd::Rect area(0, 0, width, height);
    gd::BitmapData data{};
    if (sheet.GetWidth() == width && sheet.GetHeight() == height &&
        sheet.LockBits(&area, gd::ImageLockModeRead, PixelFormat32bppPARGB,
                       &data) == gd::Ok) {
      pixels.resize(width * height);
      for (int y = 0; y < height; ++y) {
        auto *row = static_cast<const BYTE *>(data.Scan0) + y * data.Stride;
        std::memcpy(pixels.data() + y * width, row, width * sizeof(uint32_t));
      }
      sheet.UnlockBits(&data);
    }
  }
  stream->Release();
  return pixels;
}
const std::vector<uint32_t> &winterArt() {
  static const auto pixels = loadWinterArt();
  return pixels;
}
class WinPainter final : public DibPainter {
public:
  using DibPainter::DibPainter;
  void illustration(Illustration id, Rect r, int pose,
                    bool mirror = false) override {
    const auto &pixels = winterArt();
    if (!pixels.empty())
      drawTile(tileIndex(id, pose), r, pixels.data(), mirror);
  }
  bool picture(Rect r, bool badge) override {
    auto &selected = badge ? badgeImage : ::picture;
    if (!selected)
      return false;
    gd::Rect area(0, 0, selected->GetWidth(), selected->GetHeight());
    gd::BitmapData data{};
    if (selected->LockBits(&area, gd::ImageLockModeRead, PixelFormat32bppPARGB,
                           &data) != gd::Ok)
      return false;
    image(r, static_cast<const uint8_t *>(data.Scan0), area.Width, area.Height,
          data.Stride);
    selected->UnlockBits(&data);
    return true;
  }
};
struct Layer {
  RECT bounds{};
  float scale = 1, ground = 0;
  HWND hwnd = nullptr;
  HDC dc = nullptr;
  HBITMAP dib = nullptr;
  HGDIOBJ original = nullptr;
  std::unique_ptr<WinPainter> painter;
  std::unique_ptr<World> world;
  bool full = false;
  ~Layer() {
    painter.reset();
    if (dc && original)
      SelectObject(dc, original);
    if (dib)
      DeleteObject(dib);
    if (dc)
      DeleteDC(dc);
    if (hwnd)
      DestroyWindow(hwnd);
  }
  bool make(HMONITOR monitor) {
    MONITORINFO info{sizeof info};
    if (!GetMonitorInfoW(monitor, &info))
      return false;
    bounds = info.rcMonitor;
    int w = bounds.right - bounds.left, h = bounds.bottom - bounds.top;
    UINT dx = 96, dy = 96;
    if (SUCCEEDED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dx, &dy)))
      scale = dx / 96.f;
    ground = (info.rcWork.bottom - bounds.top) / scale;
    world = std::make_unique<World>(
        w / scale, h / scale, DWORD(GetTickCount64()) ^ DWORD(bounds.left));
    hwnd =
        CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
                            WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                        L"Snow.Overlay", L"", WS_POPUP, bounds.left, bounds.top,
                        w, h, nullptr, nullptr, instance, nullptr);
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    dc = CreateCompatibleDC(nullptr);
    dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hwnd || !dc || !dib || !bits)
      return false;
    original = SelectObject(dc, dib);
    if (!original || original == HGDI_ERROR)
      return false;
    painter = std::make_unique<WinPainter>(static_cast<uint32_t *>(bits), w, h,
                                           scale);
    return true;
  }
  bool draw() {
    painter->clearFrame();
    paint(*painter, *world, cfg, FlakeLayer::BehindWindows);
    SIZE size{bounds.right - bounds.left, bounds.bottom - bounds.top};
    POINT dst{bounds.left, bounds.top}, src{};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(hwnd, nullptr, &dst, &size, dc, &src, 0, &blend,
                             ULW_ALPHA))
      return false;
    if (!IsWindowVisible(hwnd))
      ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    return true;
  }
};
std::vector<std::unique_ptr<Layer>> layers;
BOOL CALLBACK addMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM) {
  auto layer = std::make_unique<Layer>();
  if (layer->make(monitor))
    layers.push_back(std::move(layer));
  return TRUE;
}
void displays() {
  layers.clear();
  EnumDisplayMonitors(nullptr, nullptr, addMonitor, 0);
  tracking.invalidate();
}
struct DesktopWindow {
  HWND hwnd;
  RECT rect;
  bool taskbar;
};
BOOL CALLBACK collect(HWND hwnd, LPARAM param) {
  if (!IsWindowVisible(hwnd) || IsIconic(hwnd))
    return TRUE;
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid == GetCurrentProcessId())
    return TRUE;
  wchar_t cls[128]{};
  GetClassNameW(hwnd, cls, 128);
  bool taskbar = wcscmp(cls, L"Shell_TrayWnd") == 0 ||
                 wcscmp(cls, L"Shell_SecondaryTrayWnd") == 0;
  if (!taskbar && (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
    return TRUE;
  if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0 ||
      hwnd == GetShellWindow())
    return TRUE;
  DWORD cloaked = 0;
  DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof cloaked);
  if (cloaked)
    return TRUE;
  RECT rect{};
  if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rect,
                                   sizeof rect)) &&
      !GetWindowRect(hwnd, &rect))
    return TRUE;
  if (rect.right - rect.left >= 30 && rect.bottom - rect.top >= 16)
    reinterpret_cast<std::vector<DesktopWindow> *>(param)->push_back(
        {hwnd, rect, taskbar});
  return TRUE;
}
bool geometry() {
  bool changed = false;
  std::vector<DesktopWindow> entries;
  EnumWindows(collect, reinterpret_cast<LPARAM>(&entries));
  HWND active = GetForegroundWindow();
  for (auto &l : layers) {
    std::vector<Window> windows;
    l->full = false;
    for (auto e : entries) {
      auto r = e.rect;
      float k = l->scale;
      if (e.hwnd == active && !e.taskbar && r.left <= l->bounds.left + 1 &&
          r.top <= l->bounds.top + 1 && r.right >= l->bounds.right - 1 &&
          r.bottom >= l->bounds.bottom - 1)
        l->full = true;
      windows.push_back(
          {reinterpret_cast<uintptr_t>(e.hwnd),
           {(r.left - l->bounds.left) / k, (r.top - l->bounds.top) / k,
            (r.right - r.left) / k, (r.bottom - r.top) / k},
           !e.taskbar ||
               std::abs((r.top - l->bounds.top) / k - l->ground) > 1});
    }
    if (l->world->layout(windows, l->ground))
      changed = true;
  }
  return changed;
}
// Keep at most one frame in the UI queue, including the frame being drawn.
VOID CALLBACK requestFrame(void *window, BOOLEAN) {
  if (!framePending.exchange(true) &&
      !PostMessageW(static_cast<HWND>(window), frameEvent, 0, 0))
    framePending.store(false);
}
void stopFrames() {
  if (queueTimer) {
    DeleteTimerQueueTimer(nullptr, queueTimer, INVALID_HANDLE_VALUE);
    queueTimer = nullptr;
  } else if (currentRate) {
    KillTimer(host, 1);
  }
  currentRate = 0;
}
void setFrameRate(int rate) {
  if (currentRate == rate)
    return;
  DWORD interval = (1000 + rate / 2) / rate;
  if (queueTimer &&
      ChangeTimerQueueTimer(nullptr, queueTimer, interval, interval)) {
    currentRate = rate;
    return;
  }
  stopFrames();
  HANDLE timer = nullptr;
  if (CreateTimerQueueTimer(&timer, nullptr, requestFrame, host, interval,
                            interval, WT_EXECUTEDEFAULT)) {
    queueTimer = timer;
    currentRate = rate;
  } else if (SetTimer(host, 1, interval, nullptr)) {
    currentRate = rate;
  }
}
void tick();
void schedule() {
  for (auto &l : layers)
    l->world->interruptBrush();
  previous = 0;
  nextPowerCheck = 0;
  tracking.invalidate();
  if (cfg.paused || suspended || locked) {
    stopFrames();
    for (auto &l : layers)
      ShowWindow(l->hwnd, SW_HIDE);
  } else {
    tick();
  }
}
void tick() {
  if (cfg.paused || suspended || locked)
    return;
  const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
  const double seconds = std::chrono::duration<double>(elapsed).count();
  POINT pos{};
  GetCursorPos(&pos);
  const int primary = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
  const bool pressed = (GetAsyncKeyState(primary) & 0x8000) != 0;
  if (tracking.shouldSample(seconds, pressed, {float(pos.x), float(pos.y)}) &&
      geometry())
    tracking.geometryChanged(seconds);
  if (seconds >= nextPowerCheck) {
    SYSTEM_POWER_STATUS power{};
    eco = cfg.power && GetSystemPowerStatus(&power) &&
          power.SystemStatusFlag == 1;
    nextPowerCheck = seconds + 1;
  }
  const int rate = tracking.frameRate(seconds, eco);
  setFrameRate(rate);
  float dt = previous ? float(seconds - previous) : 1.f / rate;
  previous = seconds;
  bool allPresented = true;
  for (auto &l : layers) {
    if (l->full && cfg.fullscreen) {
      l->world->interruptBrush();
      if (IsWindowVisible(l->hwnd))
        ShowWindow(l->hwnd, SW_HIDE);
      continue;
    }
    l->world->step(dt,
                   {(pos.x - l->bounds.left) / l->scale,
                    (pos.y - l->bounds.top) / l->scale},
                   cfg, eco, tracking.isDragFrame(seconds));
    if (!l->draw())
      allPresented = false;
  }
  if (smoke && allPresented && !layers.empty())
    ++smokeFrames;
}
void action(int c) {
  if (c == Quit) {
    DestroyWindow(host);
    return;
  }
  if (c == Help) {
    MessageBoxW(host, guide, L"Как пользоваться Snow",
                MB_OK | MB_ICONINFORMATION);
    return;
  }
  if (c == StartAtLogin) {
    bool ok = false;
    if (!readText(runKey, L"NoctauSnow").empty())
      ok = RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, L"NoctauSnow") ==
           ERROR_SUCCESS;
    else {
      wchar_t path[32768]{};
      DWORD len = GetModuleFileNameW(nullptr, path, 32768);
      if (len && len < 32768)
        ok = writeText(runKey, L"NoctauSnow",
                       L"\"" + std::wstring(path) + L"\"");
    }
    if (!ok)
      MessageBoxW(host, L"Проверьте разрешение на изменение параметров входа.",
                  L"Не удалось изменить автозапуск", MB_ICONWARNING);
    return;
  }
  if (c == RemoveBadge) {
    badgeImage.reset();
    RegDeleteKeyValueW(HKEY_CURRENT_USER, key, L"Badge");
    return;
  }
  if (c == ChooseImage || c == ChooseBadge) {
    wchar_t path[32768]{};
    OPENFILENAMEW dialog{sizeof dialog};
    dialog.hwndOwner = host;
    dialog.lpstrFile = path;
    dialog.nMaxFile = 32768;
    dialog.lpstrFilter = L"PNG и JPEG\0*.png;*.jpg;*.jpeg\0\0";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&dialog))
      return;
    if (!importImage(path, c == ChooseImage)) {
      MessageBoxW(host, L"Выберите файл PNG или JPEG.",
                  L"Не удалось открыть картинку", MB_ICONWARNING);
      return;
    }
    if (c == ChooseImage)
      cfg.vehicle = 3;
    for (auto &l : layers)
      l->world->plow();
  } else if (!cfg.change(c))
    for (auto &l : layers) {
      if (c == Clear)
        l->world->clear();
      if (c == PlowNow)
        l->world->plow();
      if (c == AddSnowman)
        l->world->snowman();
    }
  preferences(true);
  tracking.invalidate();
  schedule();
}
HMENU makeMenu(const std::vector<Item> &items) {
  HMENU m = CreatePopupMenu();
  for (auto &i : items) {
    if (i.text.empty())
      AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    else if (!i.items.empty())
      AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(makeMenu(i.items)),
                  i.text.c_str());
    else {
      bool marked = i.id == StartAtLogin
                        ? !readText(runKey, L"NoctauSnow").empty()
                        : cfg.checked(i.id);
      AppendMenuW(m, MF_STRING | (marked ? MF_CHECKED : 0), i.id,
                  i.text.c_str());
    }
  }
  return m;
}
void showMenu() {
  POINT pt;
  GetCursorPos(&pt);
  SetForegroundWindow(host);
  HMENU m = makeMenu(menu(cfg, bool(picture), bool(badgeImage)));
  int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0,
                         host, nullptr);
  DestroyMenu(m);
  PostMessageW(host, WM_NULL, 0, 0);
  if (c)
    action(c);
}
bool addTray() {
  tray.cbSize = sizeof tray;
  tray.hWnd = host;
  tray.uID = 1;
  tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
  tray.uCallbackMessage = trayEvent;
  tray.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
  wcscpy_s(tray.szTip, L"Snow — снег на рабочем столе");
  return Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
}
LRESULT CALLBACK controller(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (taskbarCreated && msg == taskbarCreated) {
    addTray();
    return 0;
  }
  switch (msg) {
  case WM_APP + 2:
    showMenu();
    return 0;
  case trayEvent:
    if (lp == WM_RBUTTONUP || lp == WM_LBUTTONUP || lp == NIN_KEYSELECT)
      showMenu();
    return 0;
  case frameEvent:
    if (currentRate)
      tick();
    framePending.store(false);
    return 0;
  case WM_TIMER:
    if (wp == 1 && currentRate && !queueTimer)
      tick();
    if (wp == 2) {
      KillTimer(hwnd, 2);
      DestroyWindow(hwnd);
    }
    return 0;
  case WM_DISPLAYCHANGE:
  case WM_DPICHANGED:
    if (host) {
      displays();
      schedule();
    }
    return 0;
  case WM_SETTINGCHANGE:
    if (host && wp == SPI_SETWORKAREA) {
      displays();
      schedule();
    }
    return 0;
  case WM_POWERBROADCAST:
    if (wp == PBT_APMSUSPEND)
      suspended = true;
    if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND)
      suspended = false;
    if (host)
      schedule();
    return TRUE;
  case WM_WTSSESSION_CHANGE:
    if (wp == WTS_SESSION_LOCK || wp == WTS_SESSION_UNLOCK) {
      locked = wp == WTS_SESSION_LOCK;
      schedule();
    }
    return 0;
  case WM_CLOSE:
    DestroyWindow(hwnd);
    return 0;
  case WM_DESTROY:
    stopFrames();
    Shell_NotifyIconW(NIM_DELETE, &tray);
    PostQuitMessage(0);
    return 0;
  default:
    return DefWindowProcW(hwnd, msg, wp, lp);
  }
}
LRESULT CALLBACK overlay(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_NCHITTEST)
    return HTTRANSPARENT;
  if (m == WM_MOUSEACTIVATE)
    return MA_NOACTIVATE;
  return DefWindowProcW(h, m, w, l);
}
} // namespace
int WINAPI wWinMain(HINSTANCE app, HINSTANCE, LPWSTR args, int) {
  instance = app;
  smoke = wcscmp(args, L"--smoke") == 0;
  HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\Noctau.Snow.Desktop");
  if (!mutex)
    return 1;
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    if (!smoke) {
      HWND running = FindWindowW(L"Snow.Controller", L"Snow");
      if (running) {
        DWORD pid = 0;
        GetWindowThreadProcessId(running, &pid);
        AllowSetForegroundWindow(pid);
        PostMessageW(running, WM_APP + 2, 0, 0);
      }
    }
    CloseHandle(mutex);
    return smoke ? 2 : 0;
  }
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  gd::GdiplusStartupInput input;
  ULONG_PTR token;
  if (gd::GdiplusStartup(&token, &input, nullptr) != gd::Ok)
    return 1;
  BOOL animations = TRUE;
  SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0);
  cfg.paused = !animations;
  preferences(false);
  if (smoke) {
    cfg.paused = false;
    cfg.fullscreen = false;
    cfg.scene = 1;
    if (winterArt().empty())
      return 4;
  }
  WNDCLASSW wc{};
  wc.hInstance = app;
  wc.lpfnWndProc = overlay;
  wc.lpszClassName = L"Snow.Overlay";
  RegisterClassW(&wc);
  wc.lpfnWndProc = controller;
  wc.lpszClassName = L"Snow.Controller";
  RegisterClassW(&wc);
  host = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"Snow", WS_POPUP,
                         0, 0, 1, 1, nullptr, nullptr, app, nullptr);
  taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
  if (!host)
    return 1;
  displays();
  if (layers.empty()) {
    DestroyWindow(host);
    return 1;
  }
  schedule();
  const bool firstFrame = smokeFrames > 0;
  if (!addTray()) {
    if (!smoke)
      MessageBoxW(nullptr, L"Не удалось добавить Snow в область уведомлений.",
                  L"Snow", MB_ICONERROR);
    DestroyWindow(host);
    layers.clear();
    gd::GdiplusShutdown(token);
    CloseHandle(mutex);
    return 1;
  }
  WTSRegisterSessionNotification(host, NOTIFY_FOR_THIS_SESSION);
  loadImage(readText(key, L"Badge"), badgeImage);
  if (!loadImage(readText(key, L"Picture"), picture) && cfg.vehicle == 3)
    cfg.vehicle = 0;
  if (smoke)
    SetTimer(host, 2, 2200, nullptr);
  MSG msg{};
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  layers.clear();
  picture.reset();
  badgeImage.reset();
  gd::GdiplusShutdown(token);
  CloseHandle(mutex);
  return smoke && (!firstFrame || smokeFrames < 3) ? 3 : 0;
}
