// ==WindhawkMod==
// @id              notifications-placement
// @name            Customize Windows notifications placement
// @description     Choose where notifications appear and move them away from the mouse
// @version         1.3
// @author          m417z
// @github          https://github.com/m417z
// @twitter         https://twitter.com/m417z
// @homepage        https://m417z.com/
// @include         explorer.exe
// @include         ShellExperienceHost.exe
// @architecture    x86-64
// @compilerOptions -lole32 -loleaut32 -lruntimeobject -lshcore -lcomctl32
// ==/WindhawkMod==

// Source code is published under The GNU General Public License v3.0.
//
// For bug reports and feature requests, please open an issue here:
// https://github.com/ramensoftware/windhawk-mods/issues
//
// For pull requests, development takes place here:
// https://github.com/m417z/my-windhawk-mods

// ==WindhawkModReadme==
/*
# Customize Windows notifications placement

Move notifications to another monitor or another corner of the screen.

Only Windows 10 64-bit and Windows 11 are supported.

![Screenshot](https://i.imgur.com/4PxMvLg.png)

## Mouse avoidance

While notifications are displayed, the mod checks the cursor every 100 ms by
default. When the cursor is on the same monitor and within 300 DIP of a
notification body, the whole stack moves to the adjacent corner with more
clearance. At 150% scaling, 300 DIP is 450 pixels. The window keeps its new
corner for subsequent notifications until a placement setting changes.

Set **Mouse avoidance distance (DIP)** to 0 to move only when the cursor
overlaps a notification body. Negative distances are treated as 0.
**Mouse polling interval (ms)** uses 100 ms for values of 0 or less. Both
settings apply when saved. Choosing **Center** on either axis disables mouse
avoidance.

## Selecting a monitor

You can select a monitor by its number or by its interface name in the mod
settings.

### By monitor number

Set the **Monitor** setting to the desired monitor number (1, 2, 3, etc.). Note
that this number may differ from the monitor number shown in Windows Display
Settings.

Set the **Monitor** setting to 0 to use the monitor where the mouse cursor is
currently located.

Set the **Monitor** setting to -1 to use the primary monitor (the one with the
main taskbar).

### By interface name

If monitor numbers change frequently (e.g., after locking your PC or
restarting), you can use the monitor's interface name instead. To find the
interface name:

1. Go to the mod's **Advanced** tab.
2. Set **Debug logging** to **Mod logs**.
3. Click on **Show log output**.
4. In the mod settings, enter any text (e.g., `TEST`) in the **Monitor interface
   name** field.
5. Trigger a notification to appear.
6. In the log output, look for lines containing `Found display device`. You will
   see one line per monitor, for example:
   ```
   Found display device \\.\DISPLAY1, interface name: \\?\DISPLAY#DELA1D2#5&abc123#0#{e6f07b5f-ee97-4a90-b076-33f57bf4eaa7}
   Found display device \\.\DISPLAY2, interface name: \\?\DISPLAY#GSM5B09#4&def456#0#{e6f07b5f-ee97-4a90-b076-33f57bf4eaa7}
   ```
   Use the interface name that follows the "interface name:" text. You may need
   to experiment to determine which interface name corresponds to which physical
   monitor.
7. Copy the relevant interface name (or a unique substring of it) into the
   **Monitor interface name** setting.
8. Set **Debug logging** back to **None** when done.

The **Monitor interface name** setting takes priority over the **Monitor**
number when both are configured.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- monitor: 1
  $name: Monitor
  $description: >-
    The monitor number that notifications will appear on, set to zero to use the
    monitor where the mouse cursor is located, or to -1 to use the primary
    monitor.
- monitorInterfaceName: ""
  $name: Monitor interface name
  $description: >-
    If not empty, the given monitor interface name (can also be an interface
    name substring) will be used instead of the monitor number. Can be useful if
    the monitor numbers change often. To see all available interface names, set
    any interface name, enable mod logs, trigger a notification and look for
    "Found display device" messages.
- horizontalPlacement: right
  $name: Horizontal placement on the screen
  $options:
  - right: Right
  - left: Left
  - center: Center
- horizontalDistanceFromScreenEdge: 0
  $name: Distance from the right/left side of the screen
- verticalPlacement: bottom
  $name: Vertical placement on the screen
  $options:
  - bottom: Bottom
  - top: Top
  - center: Center
- verticalDistanceFromScreenEdge: 0
  $name: Distance from the bottom/top side of the screen
- mouseAvoidanceDistance: 300
  $name: Mouse avoidance distance (DIP)
  $description: Distance from the notification body. Zero checks for overlap.
- mousePollIntervalMs: 100
  $name: Mouse polling interval (ms)
  $description: Time between checks while notifications are displayed. Values of zero or less use 100 ms.
- animationDirection: automatic
  $name: Notification appearance animation direction
  $options:
  - automatic: Automatic
  - fromLeft: From left
  - fromRight: From right
  - fromTop: From top
  - fromBottom: From bottom
*/
// ==/WindhawkModSettings==

#include <windhawk_utils.h>
#include <commctrl.h>

#undef GetCurrentTime

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Media.Animation.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/base.h>

#include <algorithm>
#include <atomic>
#include <bit>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace winrt::Windows::UI::Xaml;

std::atomic<bool> g_unloading;

enum class HorizontalPlacement {
    right,
    left,
    center,
};

enum class VerticalPlacement {
    bottom,
    top,
    center,
};

enum class AnimationDirection {
    automatic,
    fromLeft,
    fromRight,
    fromTop,
    fromBottom,
};

constexpr DWORD kDefaultMousePollIntervalMs = 100;

struct Settings {
    int monitor;
    std::wstring monitorInterfaceName;
    HorizontalPlacement horizontalPlacement;
    int horizontalDistanceFromScreenEdge;
    VerticalPlacement verticalPlacement;
    int verticalDistanceFromScreenEdge;
    AnimationDirection animationDirection;
    int mouseAvoidanceDistance;
    DWORD mousePollIntervalMs;
};

Settings g_settings{};
std::mutex g_settingsMutex;

Settings GetSettings() {
    std::lock_guard lock(g_settingsMutex);
    return g_settings;
}

bool IsCornerPlacement(const Settings& settings) {
    return settings.horizontalPlacement != HorizontalPlacement::center &&
           settings.verticalPlacement != VerticalPlacement::center;
}

struct Placement {
    HorizontalPlacement horizontal;
    VerticalPlacement vertical;
};

// Explorer and ShellExperienceHost position the same HWND. Store the corner
// on that window so both processes use it for subsequent placement requests.
constexpr WCHAR kAvoidanceCornerProp[] =
    L"Windhawk.notifications-placement-fork.MouseAvoidanceCorner.v3";

HANDLE EncodeCorner(Placement placement) {
    unsigned bits =
        (placement.horizontal == HorizontalPlacement::right ? 1u : 0u) |
        (placement.vertical == VerticalPlacement::bottom ? 2u : 0u);
    return reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(bits + 1));
}

Placement EffectivePlacement(HWND hwnd, const Settings& settings) {
    if (g_unloading) {
        return {HorizontalPlacement::right, VerticalPlacement::bottom};
    }

    if (hwnd && IsCornerPlacement(settings)) {
        auto value =
            reinterpret_cast<ULONG_PTR>(GetPropW(hwnd, kAvoidanceCornerProp));
        if (value >= 1 && value <= 4) {
            unsigned bits = static_cast<unsigned>(value - 1);
            return {bits & 1u ? HorizontalPlacement::right
                              : HorizontalPlacement::left,
                    bits & 2u ? VerticalPlacement::bottom
                              : VerticalPlacement::top};
        }
    }

    return {settings.horizontalPlacement, settings.verticalPlacement};
}

enum class Target {
    Explorer,
    ShellExperienceHost,
};

Target g_target;

thread_local bool g_inCToastCenterExperienceManager_PositionView;

thread_local HWND g_toastWindow;
thread_local winrt::weak_ref<FrameworkElement> g_alignedToastCenterView;
thread_local std::optional<VerticalAlignment> g_originalToastCenterViewAlignment;

WINUSERAPI UINT WINAPI GetDpiForWindow(HWND hwnd);
typedef enum MONITOR_DPI_TYPE {
    MDT_EFFECTIVE_DPI = 0,
    MDT_ANGULAR_DPI = 1,
    MDT_RAW_DPI = 2,
    MDT_DEFAULT = MDT_EFFECTIVE_DPI
} MONITOR_DPI_TYPE;
STDAPI GetDpiForMonitor(HMONITOR hmonitor,
                        MONITOR_DPI_TYPE dpiType,
                        UINT* dpiX,
                        UINT* dpiY);

HMONITOR GetMonitorById(int monitorId) {
    HMONITOR monitorResult = nullptr;
    int currentMonitorId = 0;

    auto monitorEnumProc = [&](HMONITOR hMonitor) -> BOOL {
        if (currentMonitorId == monitorId) {
            monitorResult = hMonitor;
            return FALSE;
        }
        currentMonitorId++;
        return TRUE;
    };

    EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR hMonitor, HDC hdc, LPRECT lprcMonitor,
           LPARAM dwData) -> BOOL {
            auto& proc = *reinterpret_cast<decltype(monitorEnumProc)*>(dwData);
            return proc(hMonitor);
        },
        reinterpret_cast<LPARAM>(&monitorEnumProc));

    return monitorResult;
}

HMONITOR GetMonitorByInterfaceNameSubstr(PCWSTR interfaceNameSubstr) {
    HMONITOR monitorResult = nullptr;

    auto monitorEnumProc = [&](HMONITOR hMonitor) -> BOOL {
        MONITORINFOEX monitorInfo = {};
        monitorInfo.cbSize = sizeof(monitorInfo);

        if (GetMonitorInfo(hMonitor, &monitorInfo)) {
            DISPLAY_DEVICE displayDevice = {
                .cb = sizeof(displayDevice),
            };

            if (EnumDisplayDevices(monitorInfo.szDevice, 0, &displayDevice,
                                   EDD_GET_DEVICE_INTERFACE_NAME)) {
                Wh_Log(L"Found display device %s, interface name: %s",
                       monitorInfo.szDevice, displayDevice.DeviceID);

                if (wcsstr(displayDevice.DeviceID, interfaceNameSubstr)) {
                    Wh_Log(L"Matched display device");
                    monitorResult = hMonitor;
                    return FALSE;
                }
            }
        }
        return TRUE;
    };

    EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR hMonitor, HDC hdc, LPRECT lprcMonitor,
           LPARAM dwData) -> BOOL {
            auto& proc = *reinterpret_cast<decltype(monitorEnumProc)*>(dwData);
            return proc(hMonitor);
        },
        reinterpret_cast<LPARAM>(&monitorEnumProc));

    return monitorResult;
}

bool GetMonitorWorkArea(HMONITOR monitor, RECT* rc) {
    MONITORINFO monitorInfo{
        .cbSize = sizeof(MONITORINFO),
    };
    return GetMonitorInfo(monitor, &monitorInfo) &&
           CopyRect(rc, &monitorInfo.rcWork);
}

std::wstring GetProcessFileName(DWORD dwProcessId) {
    HANDLE hProcess =
        OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, dwProcessId);
    if (!hProcess) {
        return std::wstring{};
    }

    WCHAR processPath[MAX_PATH];

    DWORD dwSize = ARRAYSIZE(processPath);
    if (!QueryFullProcessImageName(hProcess, 0, processPath, &dwSize)) {
        CloseHandle(hProcess);
        return std::wstring{};
    }

    CloseHandle(hProcess);

    PCWSTR processFileName = wcsrchr(processPath, L'\\');
    if (!processFileName) {
        return std::wstring{};
    }

    processFileName++;
    return processFileName;
}

FrameworkElement EnumChildElements(
    FrameworkElement element,
    std::function<bool(FrameworkElement)> enumCallback) {
    int childrenCount = Media::VisualTreeHelper::GetChildrenCount(element);

    for (int i = 0; i < childrenCount; i++) {
        auto child = Media::VisualTreeHelper::GetChild(element, i)
                         .try_as<FrameworkElement>();
        if (!child) {
            Wh_Log(L"Failed to get child %d of %d", i + 1, childrenCount);
            continue;
        }

        if (enumCallback(child)) {
            return child;
        }
    }

    return nullptr;
}

FrameworkElement FindChildByName(FrameworkElement element, PCWSTR name) {
    return EnumChildElements(element, [name](FrameworkElement child) {
        return child.Name() == name;
    });
}

FrameworkElement FindChildByClassName(FrameworkElement element,
                                      PCWSTR className) {
    return EnumChildElements(element, [className](FrameworkElement child) {
        return winrt::get_class_name(child) == className;
    });
}

bool IsTargetCoreWindow(HWND hWnd) {
    WCHAR szClassName[32];
    if (!hWnd || GetClassName(hWnd, szClassName, ARRAYSIZE(szClassName)) == 0 ||
        _wcsicmp(szClassName, L"Windows.UI.Core.CoreWindow") != 0) {
        return false;
    }

    DWORD processId = 0;
    if (!GetWindowThreadProcessId(hWnd, &processId) ||
        _wcsicmp(GetProcessFileName(processId).c_str(),
                 L"ShellExperienceHost.exe") != 0) {
        return false;
    }

    // The window title is locale-dependent, and unfortunately I didn't find a
    // simpler way to identify the target window.
    // String source: Windows.UI.ShellCommon.<locale>.pri
    // String resource: \ActionCenter\AC_ToastCenter_Title
    // The strings were collected from here:
    // https://github.com/m417z/windows-language-files

    // clang-format off
    static const std::unordered_set<std::wstring> newNotificationStrings = {
        L"Nuwe kennisgewing", // AF-ZA
        L"አዲስ ማሳወቂያ", // AM-ET
        L"নতুন জাননী", // AS-IN
        L"Yeni bildiriş", // AZ-LATN-AZ
        L"Новае апавяшчэнне", // BE-BY
        L"নতুন বিজ্ঞপ্তি", // BN-IN
        L"Novo obavještenje", // BS-LATN-BA
        L"Notificació nova", // CA-ES-VALENCIA
        L"ᎢᏤᎢ ᎧᏃᎮᏓ", // CHR-CHER-US
        L"Hysbysiad newydd", // CY-GB
        L"اعلان جدید", // FA-IR
        L"Bagong notification", // FIL-PH
        L"Fógra nua", // GA-IE
        L"Brath ùr", // GD-GB
        L"નવી સૂચના", // GU-IN
        L"नई अधिसूचना", // HI-IN
        L"Նոր ծանուցում", // HY-AM
        L"Ný tilkynning", // IS-IS
        L"ახალი შეტყობინება", // KA-GE
        L"Жаңа хабарландыру", // KK-KZ
        L"ការ\u200bជូន\u200bដំណឹង\u200bថ្មី", // KM-KH
        L"ಹೊಸ ಪ್ರಕಟಣೆ", // KN-IN
        L"नवी अधिसुचोवणी", // KOK-IN
        L"Nei Notifikatioun", // LB-LU
        L"ການແຈ້ງເຕືອນໃໝ່", // LO-LA
        L"Whakamōhiotanga hōu", // MI-NZ
        L"Ново известување", // MK-MK
        L"പുതിയ അറിയിപ്പ്", // ML-IN
        L"नवीन सूचना", // MR-IN
        L"Pemberitahuan baharu", // MS-MY
        L"Notifika ġdida", // MT-MT
        L"नयाँ सूचना", // NE-NP
        L"Nytt varsel", // NN-NO
        L"ନୂତନ ବିଜ୍ଞପ୍ତି", // OR-IN
        L"ਨਵੀਂ ਸੂਚਨਾ", // PA-IN
        L"Musuq willana", // QUZ-PE
        L"Njoftim i ri", // SQ-AL
        L"Ново обавјештење", // SR-CYRL-BA
        L"Ново обавештење", // SR-CYRL-RS
        L"புதிய அறிவிப்பு", // TA-IN
        L"కొత్త నోటిఫికేషన్", // TE-IN
        L"Яңа белдерү", // TT-RU
        L"يېڭى ئۇقتۇرۇش", // UG-CN
        L"نئی اطلاع", // UR-PK
        L"Yangi xabarnoma", // UZ-LATN-UZ
        L"\u200f\u200fإعلام جديد", // AR-SA
        L"Ново известие", // BG-BG
        L"Notificació nova", // CA-ES
        L"Nové oznámení", // CS-CZ
        L"Ny meddelelse", // DA-DK
        L"Neue Benachrichtigung", // DE-DE
        L"Νέα ειδοποίηση", // EL-GR
        L"New notification", // EN-GB
        L"New notification", // EN-US
        L"Notificación nueva", // ES-ES
        L"Nueva notificación", // ES-MX
        L"Uus teatis", // ET-EE
        L"Jakinarazpen berria", // EU-ES
        L"Uusi ilmoitus", // FI-FI
        L"Nouvelle notification", // FR-CA
        L"Nouvelle notification", // FR-FR
        L"Nova notificación", // GL-ES
        L"הודעה חדשה", // HE-IL
        L"Nova obavijesti", // HR-HR
        L"Új értesítés", // HU-HU
        L"Pemberitahuan baru", // ID-ID
        L"Nuova notifica", // IT-IT
        L"新しい通知", // JA-JP
        L"새 알림", // KO-KR
        L"Naujas pranešimas", // LT-LT
        L"Jauns paziņojums", // LV-LV
        L"Ny varsling", // NB-NO
        L"Nieuwe melding", // NL-NL
        L"Nowe powiadomienie", // PL-PL
        L"Nova notificação", // PT-BR
        L"Nova notificação", // PT-PT
        L"Notificare nouă", // RO-RO
        L"Новое уведомление", // RU-RU
        L"Nové oznámenie", // SK-SK
        L"Novo obvestilo", // SL-SI
        L"Novo obaveštenje", // SR-LATN-RS
        L"Nytt meddelande", // SV-SE
        L"การแจ้งให้ทราบใหม่", // TH-TH
        L"Yeni bildirim", // TR-TR
        L"Нове сповіщення", // UK-UA
        L"Thông báo mới", // VI-VN
        L"新通知", // ZH-CN
        L"新通知", // ZH-TW
    };
    // clang-format on

    WCHAR szWindowText[256]{};
    if (GetWindowText(hWnd, szWindowText, ARRAYSIZE(szWindowText)) == 0 ||
        !newNotificationStrings.contains(szWindowText)) {
        Wh_Log(L"Not targeting CoreWindow, window text: %s", szWindowText);
        return false;
    }

    return true;
}

std::vector<HWND> GetCoreWindows() {
    struct ENUM_WINDOWS_PARAM {
        std::vector<HWND>* hWnds;
    };

    std::vector<HWND> hWnds;
    ENUM_WINDOWS_PARAM param = {&hWnds};
    EnumWindows(
        [](HWND hWnd, LPARAM lParam) -> BOOL {
            ENUM_WINDOWS_PARAM& param = *(ENUM_WINDOWS_PARAM*)lParam;

            DWORD processId = 0;
            if (GetWindowThreadProcessId(hWnd, &processId) &&
                processId == GetCurrentProcessId() &&
                IsTargetCoreWindow(hWnd)) {
                param.hWnds->push_back(hWnd);
            }

            return TRUE;
        },
        (LPARAM)&param);

    return hWnds;
}

POINT PositionInWorkArea(const RECT& workArea,
                        int width,
                        int height,
                        Placement placement,
                        const Settings& settings,
                        UINT dpiX,
                        UINT dpiY) {
    const bool unloading = g_unloading;
    const int marginX = unloading ? 0 : MulDiv(
        settings.horizontalDistanceFromScreenEdge, dpiX, 96);
    const int marginY = unloading ? 0 : MulDiv(
        settings.verticalDistanceFromScreenEdge, dpiY, 96);
    POINT position{};
    switch (placement.horizontal) {
        case HorizontalPlacement::right:
            position.x = workArea.right - width - marginX;
            break;

        case HorizontalPlacement::left:
            position.x = workArea.left + marginX;
            break;

        case HorizontalPlacement::center:
            position.x = workArea.left +
                         (workArea.right - workArea.left - width) / 2 + marginX;
            break;
    }

    switch (placement.vertical) {
        case VerticalPlacement::bottom:
            position.y = workArea.bottom - height - marginY;
            break;

        case VerticalPlacement::top:
            position.y = workArea.top + marginY;
            break;

        case VerticalPlacement::center:
            position.y = workArea.top +
                         (workArea.bottom - workArea.top - height) / 2 + marginY;
            break;
    }

    return position;
}

void AdjustCoreWindowPos(HWND hwnd, int* x, int* y, int* cx, int* cy) {
    const Settings settings = GetSettings();
    Wh_Log(L"Before: %dx%d %dx%d", *x, *y, *cx, *cy);

    RECT rc{
        .left = *x,
        .top = *y,
        .right = *x + *cx,
        .bottom = *y + *cy,
    };
    HMONITOR srcMonitor = MonitorFromRect(&rc, MONITOR_DEFAULTTONEAREST);

    UINT srcMonitorDpiX = 96;
    UINT srcMonitorDpiY = 96;
    GetDpiForMonitor(srcMonitor, MDT_DEFAULT, &srcMonitorDpiX, &srcMonitorDpiY);

    RECT srcMonitorWorkArea;
    if (!GetMonitorWorkArea(srcMonitor, &srcMonitorWorkArea)) {
        return;
    }

    HMONITOR destMonitor = nullptr;

    if (!g_unloading) {
        if (!settings.monitorInterfaceName.empty()) {
            destMonitor = GetMonitorByInterfaceNameSubstr(
                settings.monitorInterfaceName.c_str());
        } else if (settings.monitor == 0) {
            POINT pt;
            if (GetCursorPos(&pt)) {
                destMonitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
            }
        } else if (settings.monitor >= 1) {
            destMonitor = GetMonitorById(settings.monitor - 1);
        }
    }

    if (!destMonitor) {
        HMONITOR primaryMonitor =
            MonitorFromPoint({0, 0}, MONITOR_DEFAULTTONEAREST);

        destMonitor = primaryMonitor;
    }

    RECT destMonitorWorkArea;
    UINT destMonitorDpiX = srcMonitorDpiX;
    UINT destMonitorDpiY = srcMonitorDpiY;

    Wh_Log(L"Monitor %p->%p", srcMonitor, destMonitor);

    if (destMonitor != srcMonitor) {
        GetDpiForMonitor(destMonitor, MDT_DEFAULT, &destMonitorDpiX,
                         &destMonitorDpiY);

        if (!GetMonitorWorkArea(destMonitor, &destMonitorWorkArea)) {
            return;
        }

        *cx = MulDiv(*cx, destMonitorDpiX, srcMonitorDpiX);
        if (*y + *cy == srcMonitorWorkArea.bottom) {
            *y = destMonitorWorkArea.bottom -
                 MulDiv(*cy, destMonitorDpiY, srcMonitorDpiY);
            *cy = MulDiv(*cy, destMonitorDpiY, srcMonitorDpiY);
        } else {
            *cy = MulDiv(*cy, destMonitorDpiY, srcMonitorDpiY);
        }

        if (*y == destMonitorWorkArea.top &&
            *y + *cy > destMonitorWorkArea.bottom) {
            *cy = destMonitorWorkArea.bottom - destMonitorWorkArea.top;
        }
    } else {
        destMonitorWorkArea = srcMonitorWorkArea;
    }

    POINT position = PositionInWorkArea(destMonitorWorkArea, *cx, *cy,
                                        EffectivePlacement(hwnd, settings),
                                        settings, destMonitorDpiX, destMonitorDpiY);
    *x = position.x;
    *y = position.y;

    Wh_Log(L"After: %dx%d %dx%d", *x, *y, *cx, *cy);
}

using CToastCenterExperienceManager_PositionView_t =
    HRESULT(WINAPI*)(void* pThis);
CToastCenterExperienceManager_PositionView_t
    CToastCenterExperienceManager_PositionView_Original;
HRESULT WINAPI CToastCenterExperienceManager_PositionView_Hook(void* pThis) {
    Wh_Log(L">");

    g_inCToastCenterExperienceManager_PositionView = true;
    HRESULT ret = CToastCenterExperienceManager_PositionView_Original(pThis);
    g_inCToastCenterExperienceManager_PositionView = false;

    return ret;
}

using MonitorFromPoint_t = decltype(&MonitorFromPoint);
MonitorFromPoint_t MonitorFromPoint_Original;
HMONITOR WINAPI MonitorFromPoint_Hook(POINT pt, DWORD dwFlags) {
    Wh_Log(L">");

    if (g_inCToastCenterExperienceManager_PositionView && !g_unloading &&
        pt.x == 0 && pt.y == 0) {
        HMONITOR monitor = nullptr;
        const Settings settings = GetSettings();

        if (!settings.monitorInterfaceName.empty()) {
            monitor = GetMonitorByInterfaceNameSubstr(
                settings.monitorInterfaceName.c_str());
        } else if (settings.monitor == 0) {
            POINT cursorPt;
            if (GetCursorPos(&cursorPt)) {
                monitor =
                    MonitorFromPoint_Original(cursorPt, MONITOR_DEFAULTTONEAREST);
            }
        } else if (settings.monitor >= 1) {
            monitor = GetMonitorById(settings.monitor - 1);
        }

        if (monitor) {
            return monitor;
        }
    }

    return MonitorFromPoint_Original(pt, dwFlags);
}

// Returns the toast animation direction, or nullopt for the Windows default.
std::optional<AnimationDirection> GetAnimationDirection(const Settings& settings,
                                                        Placement placement) {
    if (g_unloading) {
        return std::nullopt;
    }

    if (settings.animationDirection != AnimationDirection::automatic) {
        return settings.animationDirection;
    }

    switch (placement.horizontal) {
        case HorizontalPlacement::right:
            return AnimationDirection::fromRight;

        case HorizontalPlacement::left:
            return AnimationDirection::fromLeft;

        case HorizontalPlacement::center:
            break;
    }

    return placement.vertical == VerticalPlacement::bottom
               ? AnimationDirection::fromBottom
               : AnimationDirection::fromTop;
}

// The axis of the toast slide animations, and the sign of their values.
bool IsVerticalSlide(std::optional<AnimationDirection> direction) {
    return direction == AnimationDirection::fromTop ||
           direction == AnimationDirection::fromBottom;
}

void GetSlideAxis(std::optional<AnimationDirection> direction,
                  bool* vertical,
                  double* sign) {
    *vertical = IsVerticalSlide(direction);
    *sign = direction == AnimationDirection::fromTop ? -1 : 1;
}

bool FindToastCenterElements(FrameworkElement* toastCenterView,
                             FrameworkElement* toastCenterGrid) {
    auto window = Window::Current();
    if (!window) {
        Wh_Log(L"Failed to get current window");
        return false;
    }

    FrameworkElement child = window.Content().try_as<FrameworkElement>();
    if (!child) {
        Wh_Log(L"Failed to get window content");
        return false;
    }

    if (!(child = FindChildByClassName(
              child, L"Windows.UI.Xaml.Controls.ContentPresenter")) ||
        !(child =
              FindChildByClassName(child, L"ActionCenter.ToastCenterPage")) ||
        !(child = FindChildByName(child, L"ToastCenterMainGrid")) ||
        !(child = FindChildByName(child, L"ToastCenterView"))) {
        return false;
    }

    *toastCenterView = child;

    if (!(child = FindChildByName(child, L"ToastCenterScrollViewer")) ||
        !(child = FindChildByName(child, L"Root")) ||
        !(child =
              FindChildByClassName(child, L"Windows.UI.Xaml.Controls.Grid")) ||
        !(child = FindChildByName(child, L"ScrollContentPresenter")) ||
        !(child = FindChildByName(child, L"ToastCenterGrid"))) {
        return false;
    }

    *toastCenterGrid = child;
    return true;
}

bool IsToastViewName(std::wstring_view name) {
    return name.starts_with(L"FlexibleNormalToastView") ||
           name.starts_with(L"FlexiblePriorityToastView");
}

// The states whose transitions slide the toast in (Appearing) or out (timeout,
// close button, click).
bool IsSlideState(std::wstring_view state) {
    return state == L"Appearing" || state == L"Dismissed" ||
           state == L"Decayed" || state.starts_with(L"Activated");
}

// Native slide values are non-negative, so a value's magnitude is its native
// value. This makes the change repeatable and lets the native axis restore it.
void RetargetSlideAnimations(Media::Animation::Storyboard storyboard,
                             bool vertical,
                             double sign) {
    constexpr WCHAR kTranslateX[] =
        L"(UIElement.RenderTransform).(CompositeTransform.TranslateX)";
    constexpr WCHAR kTranslateY[] =
        L"(UIElement.RenderTransform).(CompositeTransform.TranslateY)";

    PCWSTR targetProperty = vertical ? kTranslateY : kTranslateX;

    auto retargetValue = [sign](double value) { return std::abs(value) * sign; };

    for (auto timeline : storyboard.Children()) {
        auto property =
            Media::Animation::Storyboard::GetTargetProperty(timeline);
        if (property != kTranslateX && property != kTranslateY) {
            continue;
        }

        auto animation = timeline.try_as<Media::Animation::DoubleAnimation>();
        auto keyFrameAnimation =
            timeline.try_as<Media::Animation::DoubleAnimationUsingKeyFrames>();
        if (!animation && !keyFrameAnimation) {
            continue;
        }

        if (property != targetProperty) {
            Media::Animation::Storyboard::SetTargetProperty(timeline,
                                                            targetProperty);
        }

        if (animation) {
            if (auto from = animation.From();
                from && from.Value() != retargetValue(from.Value())) {
                animation.From(retargetValue(from.Value()));
            }
            if (auto to = animation.To();
                to && to.Value() != retargetValue(to.Value())) {
                animation.To(retargetValue(to.Value()));
            }
            if (auto by = animation.By();
                by && by.Value() != retargetValue(by.Value())) {
                animation.By(retargetValue(by.Value()));
            }
        } else {
            for (auto keyFrame : keyFrameAnimation.KeyFrames()) {
                if (keyFrame.Value() != retargetValue(keyFrame.Value())) {
                    keyFrame.Value(retargetValue(keyFrame.Value()));
                }
            }
        }
    }
}

// The slide animations are the storyboards of the transitions of the
// StateMachine visual state group, which animate MainGrid.
void ApplySlideAxis(FrameworkElement mainGrid, bool vertical, double sign) {
    for (auto group : VisualStateManager::GetVisualStateGroups(mainGrid)) {
        if (group.Name() != L"StateMachine") {
            continue;
        }

        for (auto transition : group.Transitions()) {
            if (!transition.From().empty() || !IsSlideState(transition.To())) {
                continue;
            }

            auto storyboard = transition.Storyboard();
            if (!storyboard) {
                continue;
            }

            // Fails while the storyboard runs, the next call retries.
            try {
                RetargetSlideAnimations(storyboard, vertical, sign);
            } catch (winrt::hresult_error const& e) {
                Wh_Log(L"Retargeting %s failed: %08X",
                       transition.To().c_str(), e.code().value);
            }
        }
    }
}

// Windows bottom-aligns the toasts in a window that's taller than them, with a
// larger gap above them. Aligning them to the placement keeps the native
// distance from the screen edge.
VerticalAlignment ToastVerticalAlignment(VerticalPlacement placement) {
    switch (placement) {
        case VerticalPlacement::bottom:
            return g_originalToastCenterViewAlignment.value_or(
                VerticalAlignment::Bottom);
        case VerticalPlacement::top:
            return VerticalAlignment::Top;
        case VerticalPlacement::center:
            return VerticalAlignment::Center;
    }
    return VerticalAlignment::Bottom;
}

void ApplyVerticalAlignment(FrameworkElement toastCenterView,
                            VerticalPlacement placement) {
    if (g_alignedToastCenterView.get() != toastCenterView) {
        g_alignedToastCenterView = winrt::make_weak(toastCenterView);
        g_originalToastCenterViewAlignment = toastCenterView.VerticalAlignment();
    }

    VerticalAlignment alignment = ToastVerticalAlignment(placement);

    if (toastCenterView.VerticalAlignment() != alignment) {
        toastCenterView.VerticalAlignment(alignment);
    }
}

// Versions up to 1.2.4 rotated these elements to change the animation
// direction and didn't undo it on unload.
void RemoveLegacyRotation(FrameworkElement element) {
    if (element.RenderTransform().try_as<Media::RotateTransform>()) {
        element.RenderTransform(nullptr);
    }
}

void SetFlowDirection(FrameworkElement element,
                      std::optional<FlowDirection> flowDirection) {
    if (flowDirection) {
        element.FlowDirection(*flowDirection);
    } else {
        element.ClearValue(FrameworkElement::FlowDirectionProperty());
    }
}

// A toast's drag track is about its width, and a drag past half of it
// dismisses the toast. A vertical drag is scaled to fit the toast's height, and
// its storyboard is scaled back, so that the toast follows the pointer.
constexpr float kVerticalDragScale = 2;

std::atomic<bool> g_toastDragHooked;

bool IsVerticalDragOnToastThread(bool* fromTop) {
    if (g_unloading || !g_toastWindow ||
        GetWindowThreadProcessId(g_toastWindow, nullptr) != GetCurrentThreadId()) {
        return false;
    }

    const Settings settings = GetSettings();
    auto direction = GetAnimationDirection(
        settings, EffectivePlacement(g_toastWindow, settings));
    *fromTop = direction == AnimationDirection::fromTop;
    return IsVerticalSlide(direction);
}

using ManipulationDeltaRoutedEventArgs_get_Cumulative_t =
    int32_t(WINAPI*)(void* pThis,
                     winrt::Windows::UI::Input::ManipulationDelta* value);
ManipulationDeltaRoutedEventArgs_get_Cumulative_t
    ManipulationDeltaRoutedEventArgs_get_Cumulative_Original;
int32_t WINAPI ManipulationDeltaRoutedEventArgs_get_Cumulative_Hook(
    void* pThis,
    winrt::Windows::UI::Input::ManipulationDelta* value) {
    int32_t ret =
        ManipulationDeltaRoutedEventArgs_get_Cumulative_Original(pThis, value);

    // The toast only handles a rightward drag, so a drag toward the slide edge
    // is reported as one.
    bool fromTop;
    if (ret >= 0 && value && IsVerticalDragOnToastThread(&fromTop)) {
        auto translation = value->Translation;
        float towardEdge = fromTop ? -translation.Y : translation.Y;
        value->Translation = {towardEdge * kVerticalDragScale, translation.X};
    }

    return ret;
}

using Storyboard_Begin_t = int32_t(WINAPI*)(void* pThis);
Storyboard_Begin_t Storyboard_Begin_Original;
int32_t WINAPI Storyboard_Begin_Hook(void* pThis) {
    // The toast builds its drag storyboard in code, with this property path.
    constexpr std::wstring_view kDragTranslateX = L"CompositeTransform.TranslateX";
    constexpr WCHAR kDragTranslateY[] = L"CompositeTransform.TranslateY";

    bool fromTop;
    if (IsVerticalDragOnToastThread(&fromTop)) {
        try {
            Media::Animation::Storyboard storyboard{nullptr};
            winrt::copy_from_abi(storyboard, pThis);

            double factor = (fromTop ? -1 : 1) / kVerticalDragScale;

            for (auto timeline : storyboard.Children()) {
                if (Media::Animation::Storyboard::GetTargetProperty(
                        timeline) != kDragTranslateX) {
                    continue;
                }

                Media::Animation::Storyboard::SetTargetProperty(
                    timeline, kDragTranslateY);

                if (auto animation =
                        timeline.try_as<Media::Animation::DoubleAnimation>()) {
                    if (auto from = animation.From()) {
                        animation.From(from.Value() * factor);
                    }
                    if (auto to = animation.To()) {
                        animation.To(to.Value() * factor);
                    }
                } else if (auto keyFrameAnimation = timeline.try_as<
                               Media::Animation::
                                   DoubleAnimationUsingKeyFrames>()) {
                    for (auto keyFrame : keyFrameAnimation.KeyFrames()) {
                        keyFrame.Value(keyFrame.Value() * factor);
                    }
                }
            }
        } catch (...) {
            HRESULT hr = winrt::to_hresult();
            Wh_Log(L"Error %08X", hr);
        }
    }

    return Storyboard_Begin_Original(pThis);
}

// The methods are found in the vtables of objects that can only be created on
// a XAML thread. The slots follow the 6 slots of IInspectable, see
// winrt/impl/Windows.UI.Xaml.Media.Animation.0.h and
// winrt/impl/Windows.UI.Xaml.Input.0.h.
void HookToastDrag() {
    constexpr int kStoryboardBeginSlot = 9;
    constexpr int kManipulationDeltaArgsCumulativeSlot = 10;

    if (g_unloading || g_toastDragHooked.exchange(true)) {
        return;
    }

    Media::Animation::Storyboard storyboard;
    Input::ManipulationDeltaRoutedEventArgs deltaArgs;

    void** storyboardVtable =
        *reinterpret_cast<void***>(winrt::get_abi(storyboard));
    void** deltaArgsVtable =
        *reinterpret_cast<void***>(winrt::get_abi(deltaArgs));

    WindhawkUtils::SetFunctionHook(
        reinterpret_cast<Storyboard_Begin_t>(
            storyboardVtable[kStoryboardBeginSlot]),
        Storyboard_Begin_Hook, &Storyboard_Begin_Original);
    WindhawkUtils::SetFunctionHook(
        reinterpret_cast<ManipulationDeltaRoutedEventArgs_get_Cumulative_t>(
            deltaArgsVtable[kManipulationDeltaArgsCumulativeSlot]),
        ManipulationDeltaRoutedEventArgs_get_Cumulative_Hook,
        &ManipulationDeltaRoutedEventArgs_get_Cumulative_Original);

    Wh_ApplyHookOperations();
}

// Toasts slide in and are dragged out along the X axis of their toast view,
// which is mirrored when the view is right-to-left. To slide in from the left,
// the toast view is made right-to-left, and its content keeps the system flow
// direction. To slide in from the top or bottom, the slide animations are moved
// to the Y axis.
void ApplyToastViewStyle(FrameworkElement toastView,
                         FlowDirection systemFlowDirection,
                         std::optional<AnimationDirection> direction) {
    FrameworkElement mainGrid = FindChildByName(toastView, L"MainGrid");
    if (!mainGrid) {
        return;
    }

    bool verticalSlide;
    double slideSign;
    GetSlideAxis(direction, &verticalSlide, &slideSign);
    ApplySlideAxis(mainGrid, verticalSlide, slideSign);

    // Older Windows 11 versions have both RevealGrid and RevealGrid2
    // (before ~Jul 2026). Newer builds only have RevealGrid.
    std::vector<FrameworkElement> contentGrids;
    for (PCWSTR contentGridName : {L"RevealGrid", L"RevealGrid2"}) {
        if (FrameworkElement contentGrid =
                FindChildByName(mainGrid, contentGridName)) {
            RemoveLegacyRotation(contentGrid);
            contentGrids.push_back(contentGrid);
        }
    }

    if (contentGrids.empty()) {
        Wh_Log(L"Failed to find content of toast view %s",
               toastView.Name().c_str());
        return;
    }

    std::optional<FlowDirection> toastViewFlowDirection;
    if (direction == AnimationDirection::fromLeft) {
        toastViewFlowDirection = FlowDirection::RightToLeft;
    } else if (direction == AnimationDirection::fromRight) {
        toastViewFlowDirection = FlowDirection::LeftToRight;
    }

    if (toastViewFlowDirection == systemFlowDirection) {
        toastViewFlowDirection.reset();
    }

    std::optional<FlowDirection> contentFlowDirection;
    if (toastViewFlowDirection) {
        contentFlowDirection = systemFlowDirection;
    }

    SetFlowDirection(toastView, toastViewFlowDirection);
    for (auto& contentGrid : contentGrids) {
        SetFlowDirection(contentGrid, contentFlowDirection);
    }
}

void UpdateToastStyle(HWND hwnd) {
    FrameworkElement toastCenterView = nullptr;
    FrameworkElement toastCenterGrid = nullptr;
    if (!FindToastCenterElements(&toastCenterView, &toastCenterGrid)) {
        Wh_Log(L"Failed to find toast center elements");
        return;
    }

    g_toastWindow = hwnd;
    const Settings settings = GetSettings();
    const Placement placement = EffectivePlacement(hwnd, settings);
    const auto direction = GetAnimationDirection(settings, placement);

    ApplyVerticalAlignment(toastCenterView, placement.vertical);
    RemoveLegacyRotation(toastCenterGrid);

    if (IsVerticalSlide(direction)) {
        HookToastDrag();
    }

    FlowDirection systemFlowDirection = toastCenterGrid.FlowDirection();

    EnumChildElements(toastCenterGrid, [&](FrameworkElement toastView) {
        if (IsToastViewName(toastView.Name())) {
            ApplyToastViewStyle(toastView, systemFlowDirection, direction);
        }

        return false;  // continue enumeration to find all toast views
    });
}

void UpdateToastStyleSafe(HWND hwnd) {
    try {
        UpdateToastStyle(hwnd);
    } catch (...) {
        HRESULT hr = winrt::to_hresult();
        Wh_Log(L"Error %08X", hr);
    }
}

// ICoreWindowInterop is declared in the Windows SDK's CoreWindow.h, which
// Windhawk's MinGW headers do not provide.
struct CoreWindowInterop : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE get_WindowHandle(HWND* hwnd) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_MessageHandled(boolean value) = 0;
};

HWND GetCurrentCoreWindowHandle() {
    constexpr IID kCoreWindowInteropIid = {
        0x45d64a29, 0xa63e, 0x4cb6,
        {0xb4, 0x98, 0x57, 0x81, 0xd2, 0x98, 0xcb, 0x4f}};

    auto coreWindow = winrt::Windows::UI::Core::CoreWindow::GetForCurrentThread();
    auto* coreWindowAbi = static_cast<IUnknown*>(winrt::get_abi(coreWindow));
    winrt::com_ptr<CoreWindowInterop> interop;
    HWND hwnd = nullptr;
    if (coreWindowAbi &&
        SUCCEEDED(coreWindowAbi->QueryInterface(
            kCoreWindowInteropIid, interop.put_void())) &&
        SUCCEEDED(interop->get_WindowHandle(&hwnd))) {
        return hwnd;
    }
    return nullptr;
}

using SetWindowPos_t = decltype(&SetWindowPos);
SetWindowPos_t SetWindowPos_Original;

struct ScreenRect {
    double left;
    double top;
    double right;
    double bottom;
};

struct ScreenOffset {
    double x;
    double y;
};

double DipToPixels(double dip, unsigned dpi) {
    return dip * dpi / 96.0;
}

double DistanceSquared(double x, double y, const ScreenRect& rect) {
    double dx = x - std::clamp(x, rect.left, rect.right);
    double dy = y - std::clamp(y, rect.top, rect.bottom);
    return dx * dx + dy * dy;
}

enum class AvoidanceDirection { horizontal, vertical };

std::optional<AvoidanceDirection> ChooseAvoidanceDirection(
    double cursorX,
    double cursorY,
    double threshold,
    const std::vector<ScreenRect>& bodies,
    ScreenOffset horizontalMove,
    ScreenOffset verticalMove) {
    auto distanceToStackSquared = [&](ScreenOffset move) {
        double distance = std::numeric_limits<double>::infinity();
        for (const ScreenRect& body : bodies) {
            distance = std::min(distance, DistanceSquared(
                cursorX - move.x, cursorY - move.y, body));
        }
        return distance;
    };

    const double current = distanceToStackSquared({0, 0});
    if (current > threshold * threshold) {
        return std::nullopt;
    }

    const double horizontal = distanceToStackSquared(horizontalMove);
    const double vertical = distanceToStackSquared(verticalMove);
    if (std::max(horizontal, vertical) <= current) {
        return std::nullopt;
    }
    return horizontal >= vertical ? AvoidanceDirection::horizontal
                                  : AvoidanceDirection::vertical;
}

struct TrackedToast {
    FrameworkElement view;
    winrt::event_token unloaded;
    ULONG_PTR appearanceId;
    bool confirmed;
};

struct MouseMonitor {
    const HWND hwnd;
    std::vector<TrackedToast> toasts;
    ULONG_PTR nextAppearanceId = 0;
    std::optional<POINT> lastMoveCursor;
    bool closed = false;

    // The UI thread sets these before startup and joins before changing them.
    HANDLE thread = nullptr;
    HANDLE stopEvent = nullptr;
    DPI_AWARENESS_CONTEXT dpiContext = nullptr;
    DWORD intervalMs = 0;
    WPARAM generation = 0;
    // Both 32-bit cursor coordinates fit in one atomic value on x86-64.
    std::atomic<LPARAM> cursorPosition = 0;
    std::atomic<bool> checkPending = false;

    explicit MouseMonitor(HWND hwnd) : hwnd(hwnd) {}
};

// Registry membership is synchronized for settings changes and unload. Each
// monitor's XAML objects and thread lifecycle belong to its window's UI thread.
std::mutex g_mouseMonitorsMutex;
std::unordered_map<HWND, std::shared_ptr<MouseMonitor>> g_mouseMonitors;
std::atomic<WPARAM> g_mouseMonitorGeneration;
UINT g_mouseCheckMessage;

std::shared_ptr<MouseMonitor> FindMouseMonitor(HWND hwnd) {
    std::lock_guard lock(g_mouseMonitorsMutex);
    auto it = g_mouseMonitors.find(hwnd);
    return it != g_mouseMonitors.end() ? it->second : nullptr;
}

std::vector<HWND> GetMonitoredWindows() {
    std::lock_guard lock(g_mouseMonitorsMutex);
    std::vector<HWND> windows;
    for (const auto& [hwnd, monitor] : g_mouseMonitors) {
        windows.push_back(hwnd);
    }
    return windows;
}

DWORD WINAPI MonitorMouse(void* parameter) {
    auto& monitor = *static_cast<MouseMonitor*>(parameter);
    if (monitor.dpiContext) {
        SetThreadDpiAwarenessContext(monitor.dpiContext);
    }

    do {
        POINT cursor;
        if (GetCursorPos(&cursor)) {
            monitor.cursorPosition = std::bit_cast<LPARAM>(cursor);
            if (!monitor.checkPending.exchange(true) &&
                !PostMessageW(monitor.hwnd, g_mouseCheckMessage,
                              monitor.generation, 0)) {
                monitor.checkPending = false;
            }
        }
    } while (WaitForSingleObject(monitor.stopEvent, monitor.intervalMs) ==
             WAIT_TIMEOUT);

    return 0;
}

void StartMouseMonitor(MouseMonitor& monitor, const Settings& settings) {
    if (monitor.thread || monitor.closed || monitor.toasts.empty() ||
        g_unloading || !IsCornerPlacement(settings)) {
        return;
    }

    monitor.stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!monitor.stopEvent) {
        Wh_Log(L"Mouse avoidance: creating stop event failed: %lu",
               GetLastError());
        return;
    }

    monitor.intervalMs = settings.mousePollIntervalMs;
    monitor.dpiContext = GetWindowDpiAwarenessContext(monitor.hwnd);
    monitor.generation = ++g_mouseMonitorGeneration;
    monitor.checkPending = false;
    monitor.thread = CreateThread(nullptr, 0, MonitorMouse, &monitor, 0, nullptr);
    if (!monitor.thread) {
        Wh_Log(L"Mouse avoidance: creating monitor thread failed: %lu",
               GetLastError());
        CloseHandle(monitor.stopEvent);
        monitor.stopEvent = nullptr;
    }
}

void StopMouseMonitor(MouseMonitor& monitor) {
    if (monitor.thread) {
        SetEvent(monitor.stopEvent);
        // The worker only posts messages, so it cannot wait on this UI thread.
        WaitForSingleObject(monitor.thread, INFINITE);
        CloseHandle(monitor.thread);
        CloseHandle(monitor.stopEvent);
        monitor.thread = nullptr;
        monitor.stopEvent = nullptr;
    }
}

using ToastIterator = std::vector<TrackedToast>::iterator;

ToastIterator FindTrackedToast(MouseMonitor& monitor,
                               const FrameworkElement& view) {
    return std::find_if(monitor.toasts.begin(), monitor.toasts.end(),
                        [&](const TrackedToast& toast) {
                            return toast.view == view;
                        });
}

void RemoveTrackedToast(MouseMonitor& monitor, ToastIterator it) {
    TrackedToast toast = std::move(*it);
    monitor.toasts.erase(it);
    if (toast.confirmed) {
        monitor.lastMoveCursor.reset();
    }
    if (monitor.toasts.empty()) {
        StopMouseMonitor(monitor);
    }
    toast.view.Unloaded(toast.unloaded);
}

ULONG_PTR TrackAppearingToast(MouseMonitor& monitor,
                             FrameworkElement view,
                             bool* added) {
    auto it = FindTrackedToast(monitor, view);
    if (it != monitor.toasts.end()) {
        return it->appearanceId;
    }

    auto id = ++monitor.nextAppearanceId;
    monitor.toasts.push_back({view, {}, id, false});
    try {
        monitor.toasts.back().unloaded = view.Unloaded(
            [hwnd = monitor.hwnd, id](const auto&, const auto&) {
                auto monitor = FindMouseMonitor(hwnd);
                if (monitor) {
                    auto it = std::ranges::find(monitor->toasts, id,
                                                &TrackedToast::appearanceId);
                    if (it != monitor->toasts.end()) {
                        RemoveTrackedToast(*monitor, it);
                    }
                }
            });
    } catch (...) {
        monitor.toasts.pop_back();
        throw;
    }
    *added = true;
    return id;
}

void GetToastBodyRects(const FrameworkElement& toastView,
                       POINT clientOrigin,
                       UINT dpi,
                       std::vector<ScreenRect>& bodies) {
    FrameworkElement mainGrid = FindChildByName(toastView, L"MainGrid");
    if (!mainGrid) {
        return;
    }

    // The reveal grids contain the rendered notification. The surrounding
    // toast layout and its CoreWindow can extend past the body.
    for (PCWSTR name : {L"RevealGrid", L"RevealGrid2"}) {
        auto body = FindChildByName(mainGrid, name);
        if (!body || body.Visibility() != Visibility::Visible) {
            continue;
        }
        const auto width = static_cast<float>(body.ActualWidth());
        const auto height = static_cast<float>(body.ActualHeight());
        if (width <= 0 || height <= 0) {
            continue;
        }

        auto bounds = body.TransformToVisual(nullptr).TransformBounds(
            {0, 0, width, height});
        if (bounds.Width > 0 && bounds.Height > 0) {
            const double left = clientOrigin.x + DipToPixels(bounds.X, dpi);
            const double top = clientOrigin.y + DipToPixels(bounds.Y, dpi);
            bodies.push_back({left, top, left + DipToPixels(bounds.Width, dpi),
                              top + DipToPixels(bounds.Height, dpi)});
        }
    }
}

double VerticalAlignmentShift(const FrameworkElement& view,
                              VerticalAlignment alignment) {
    auto parent = Media::VisualTreeHelper::GetParent(view).try_as<UIElement>();
    if (!parent || view.VerticalAlignment() == alignment) {
        return 0;
    }

    // The window keeps its size during a move, but switching edges also
    // realigns the stack inside its XAML layout slot.
    const auto slot = Controls::Primitives::LayoutInformation::GetLayoutSlot(view);
    const auto margin = view.Margin();
    const double top = slot.Y + margin.Top;
    const double bottom = slot.Y + slot.Height - margin.Bottom - view.ActualHeight();
    double destY = top;
    if (alignment == VerticalAlignment::Bottom) {
        destY = bottom;
    } else if (alignment != VerticalAlignment::Top) {
        destY = (top + bottom) / 2;
    }
    const auto current = view.TransformToVisual(parent).TransformPoint({0, 0});
    const auto transform = parent.TransformToVisual(nullptr);
    const auto origin = transform.TransformPoint(current);
    const auto destination =
        transform.TransformPoint({current.X, static_cast<float>(destY)});
    return destination.Y - origin.Y;
}

void AvoidMouse(MouseMonitor& monitor, POINT cursor) {
    const Settings settings = GetSettings();
    if (g_unloading || !IsCornerPlacement(settings)) {
        return;
    }

    if (monitor.lastMoveCursor) {
        if (cursor.x == monitor.lastMoveCursor->x &&
            cursor.y == monitor.lastMoveCursor->y) {
            // Layout and slide animations can still be settling after a move.
            return;
        }
        monitor.lastMoveCursor.reset();
    }

    HWND hwnd = monitor.hwnd;
    RECT rect;
    POINT origin{};
    UINT dpi = GetDpiForWindow(hwnd);
    if (!dpi || !GetWindowRect(hwnd, &rect) || IsRectEmpty(&rect) ||
        !ClientToScreen(hwnd, &origin)) {
        return;
    }

    HMONITOR display = MonitorFromRect(&rect, MONITOR_DEFAULTTONULL);
    RECT area;
    if (!display || display != MonitorFromPoint(cursor, MONITOR_DEFAULTTONULL) ||
        !GetMonitorWorkArea(display, &area)) {
        return;
    }

    FrameworkElement toastCenterView = nullptr;
    FrameworkElement toastCenterGrid = nullptr;
    if (!FindToastCenterElements(&toastCenterView, &toastCenterGrid)) {
        return;
    }

    std::vector<ScreenRect> bodies;
    for (const auto& toast : monitor.toasts) {
        if (toast.confirmed &&
            Media::VisualTreeHelper::GetParent(toast.view)
                    .try_as<FrameworkElement>() == toastCenterGrid) {
            GetToastBodyRects(toast.view, origin, dpi, bodies);
        }
    }
    if (bodies.empty()) {
        return;
    }

    const Placement current = EffectivePlacement(hwnd, settings);
    const Placement horizontal = {
        current.horizontal == HorizontalPlacement::right
            ? HorizontalPlacement::left : HorizontalPlacement::right,
        current.vertical};
    const Placement vertical = {
        current.horizontal,
        current.vertical == VerticalPlacement::bottom
            ? VerticalPlacement::top : VerticalPlacement::bottom};

    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    auto candidatePosition = [&](Placement placement) {
        return PositionInWorkArea(area, width, height, placement, settings, dpi,
                                  dpi);
    };
    const POINT horizontalPos = candidatePosition(horizontal);
    const POINT verticalPos = candidatePosition(vertical);
    const double verticalShift = VerticalAlignmentShift(
        toastCenterView, ToastVerticalAlignment(vertical.vertical));
    auto offset = [&](POINT pos) -> ScreenOffset {
        return {static_cast<double>(pos.x) - rect.left,
                static_cast<double>(pos.y) - rect.top};
    };
    ScreenOffset verticalMove = offset(verticalPos);
    verticalMove.y += DipToPixels(verticalShift, dpi);

    auto direction = ChooseAvoidanceDirection(
        cursor.x, cursor.y, DipToPixels(settings.mouseAvoidanceDistance, dpi),
        bodies, offset(horizontalPos), verticalMove);
    if (!direction || g_unloading || monitor.closed || monitor.toasts.empty()) {
        return;
    }

    const bool moveHorizontally = *direction == AvoidanceDirection::horizontal;
    const POINT dest = moveHorizontally ? horizontalPos : verticalPos;
    HANDLE previous = GetPropW(hwnd, kAvoidanceCornerProp);
    if (!SetPropW(hwnd, kAvoidanceCornerProp,
                  EncodeCorner(moveHorizontally ? horizontal : vertical))) {
        Wh_Log(L"Mouse avoidance: sharing corner failed: %lu", GetLastError());
        return;
    }

    // The placement hook blocks native move-only requests. Publish the corner
    // before moving so any concurrent Explorer placement uses it as well.
    if (!SetWindowPos_Original(hwnd, nullptr, dest.x, dest.y, 0, 0,
                               SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
                                   SWP_NOOWNERZORDER)) {
        Wh_Log(L"Mouse avoidance: moving window failed: %lu", GetLastError());
        if (!monitor.closed) {
            if (previous) {
                SetPropW(hwnd, kAvoidanceCornerProp, previous);
            } else {
                RemovePropW(hwnd, kAvoidanceCornerProp);
            }
        }
        return;
    }

    if (!monitor.closed) {
        monitor.lastMoveCursor = cursor;
        UpdateToastStyleSafe(hwnd);
    }
}

LRESULT CALLBACK MouseMonitorSubclassProc(HWND hwnd,
                                         UINT message,
                                         WPARAM wParam,
                                         LPARAM lParam,
                                         UINT_PTR subclassId,
                                         DWORD_PTR) {
    if (message == WM_NCDESTROY || message == g_mouseCheckMessage) {
        auto monitor = FindMouseMonitor(hwnd);
        if (monitor && (message == WM_NCDESTROY || (wParam == 0 && g_unloading))) {
            monitor->closed = true;
            StopMouseMonitor(*monitor);
            auto toasts = std::move(monitor->toasts);
            for (const auto& toast : toasts) {
                toast.view.Unloaded(toast.unloaded);
            }
            RemovePropW(hwnd, kAvoidanceCornerProp);
            RemoveWindowSubclass(hwnd, MouseMonitorSubclassProc, subclassId);
            std::lock_guard lock(g_mouseMonitorsMutex);
            g_mouseMonitors.erase(hwnd);
        } else if (monitor && monitor->thread && wParam == monitor->generation &&
                   monitor->checkPending && !g_unloading) {
            try {
                auto cursor = std::bit_cast<POINT>(monitor->cursorPosition.load());
                AvoidMouse(*monitor, cursor);
            } catch (...) {
                HRESULT hr = winrt::to_hresult();
                Wh_Log(L"Mouse avoidance: checking notification bodies failed: %08X",
                       hr);
            }
            if (wParam == monitor->generation) {
                monitor->checkPending = false;
            }
        }
        if (message == g_mouseCheckMessage) {
            return 0;
        }
    }

    return DefSubclassProc(hwnd, message, wParam, lParam);
}

std::shared_ptr<MouseMonitor> EnsureMouseMonitor(HWND hwnd) {
    std::lock_guard lock(g_mouseMonitorsMutex);
    if (g_unloading || !g_mouseCheckMessage) {
        return nullptr;
    }

    auto it = g_mouseMonitors.find(hwnd);
    if (it != g_mouseMonitors.end()) {
        return it->second;
    }

    auto monitor = std::make_shared<MouseMonitor>(hwnd);
    g_mouseMonitors.emplace(hwnd, monitor);
    if (!SetWindowSubclass(hwnd, MouseMonitorSubclassProc, 0, 0)) {
        Wh_Log(L"Mouse avoidance: subclassing the toast window failed");
        g_mouseMonitors.erase(hwnd);
        return nullptr;
    }
    return monitor;
}

using VisualStateManager_GoToState_t = int32_t(WINAPI*)(void* pThis,
                                                        void* control,
                                                        void* stateName,
                                                        bool useTransitions,
                                                        bool* succeeded);
VisualStateManager_GoToState_t VisualStateManager_GoToState_Original;
int32_t WINAPI VisualStateManager_GoToState_Hook(void* pThis,
                                                 void* control,
                                                 void* stateName,
                                                 bool useTransitions,
                                                 bool* succeeded) {
    const auto& state = *reinterpret_cast<const winrt::hstring*>(&stateName);
    const bool appearing = state == L"Appearing";
    std::shared_ptr<MouseMonitor> monitor;
    FrameworkElement toastView = nullptr;
    ULONG_PTR appearanceId = 0;
    bool added = false;
    if (control && IsSlideState(state)) {
        try {
            winrt::Windows::Foundation::IInspectable object{nullptr};
            winrt::copy_from_abi(object, control);
            toastView = object.try_as<FrameworkElement>();
            if (toastView && IsToastViewName(toastView.Name())) {
                auto toastCenterGrid =
                    Media::VisualTreeHelper::GetParent(toastView)
                        .try_as<FrameworkElement>();
                if (toastCenterGrid &&
                    toastCenterGrid.Name() == L"ToastCenterGrid") {
                    if (HWND hwnd = GetCurrentCoreWindowHandle()) {
                        const Settings settings = GetSettings();
                        g_toastWindow = hwnd;
                        if (appearing) {
                            monitor = EnsureMouseMonitor(hwnd);
                            if (monitor) {
                                appearanceId =
                                    TrackAppearingToast(*monitor, toastView, &added);
                                StartMouseMonitor(*monitor, settings);
                            }
                        } else if ((monitor = FindMouseMonitor(hwnd))) {
                            auto it = FindTrackedToast(*monitor, toastView);
                            if (it != monitor->toasts.end()) {
                                appearanceId = it->appearanceId;
                            }
                        }

                        // Transition storyboards are created just before they run.
                        if (useTransitions) {
                            auto direction = GetAnimationDirection(
                                settings, EffectivePlacement(hwnd, settings));
                            ApplyToastViewStyle(toastView,
                                                toastCenterGrid.FlowDirection(),
                                                direction);
                            if (IsVerticalSlide(direction)) {
                                HookToastDrag();
                            }
                        }
                    }
                }
            }
        } catch (...) {
            HRESULT hr = winrt::to_hresult();
            Wh_Log(L"Error %08X", hr);
        }
    }

    HRESULT result = VisualStateManager_GoToState_Original(
        pThis, control, stateName, useTransitions, succeeded);
    if (appearanceId && !monitor->closed) {
        auto it = FindTrackedToast(*monitor, toastView);
        // An Unloaded event or another transition may have run in the call.
        if (it != monitor->toasts.end() && it->appearanceId == appearanceId) {
            if (SUCCEEDED(result) && succeeded && *succeeded) {
                if (appearing) {
                    if (!it->confirmed) {
                        it->confirmed = true;
                        monitor->lastMoveCursor.reset();
                    }
                } else {
                    RemoveTrackedToast(*monitor, it);
                }
            } else if (added && !it->confirmed) {
                RemoveTrackedToast(*monitor, it);
            }
        }
    }
    return result;
}

// GoToState is a static method, hooked through the VisualStateManager
// activation factory. Its slot follows the 6 slots of IInspectable, see
// winrt/impl/Windows.UI.Xaml.0.h.
bool HookVisualStateManagerGoToState() {
    constexpr int kGoToStateSlot = 10;

    HMODULE module = LoadLibraryEx(L"Windows.UI.Xaml.dll", nullptr,
                                   LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module) {
        Wh_Log(L"Loading Windows.UI.Xaml.dll failed");
        return false;
    }

    using DllGetActivationFactory_t =
        HRESULT(WINAPI*)(void* activatableClassId, void** factory);
    auto pDllGetActivationFactory = (DllGetActivationFactory_t)GetProcAddress(
        module, "DllGetActivationFactory");
    if (!pDllGetActivationFactory) {
        Wh_Log(L"DllGetActivationFactory not found");
        return false;
    }

    winrt::hstring className{winrt::name_of<VisualStateManager>()};
    winrt::Windows::Foundation::IActivationFactory factory{nullptr};
    HRESULT hr = pDllGetActivationFactory(winrt::get_abi(className),
                                          winrt::put_abi(factory));
    if (FAILED(hr) || !factory) {
        Wh_Log(L"DllGetActivationFactory failed: %08X", hr);
        return false;
    }

    auto statics = factory.try_as<IVisualStateManagerStatics>();
    if (!statics) {
        Wh_Log(L"IVisualStateManagerStatics not supported");
        return false;
    }

    void** vtable = *reinterpret_cast<void***>(winrt::get_abi(statics));
    WindhawkUtils::SetFunctionHook(
        reinterpret_cast<VisualStateManager_GoToState_t>(
            vtable[kGoToStateSlot]),
        VisualStateManager_GoToState_Hook,
        &VisualStateManager_GoToState_Original);

    return true;
}

BOOL WINAPI SetWindowPos_Hook(HWND hWnd,
                              HWND hWndInsertAfter,
                              int X,
                              int Y,
                              int cx,
                              int cy,
                              UINT uFlags) {
    auto original = [=]() {
        return SetWindowPos_Original(hWnd, hWndInsertAfter, X, Y, cx, cy,
                                     uFlags);
    };

    if (!IsTargetCoreWindow(hWnd)) {
        return original();
    }

    Wh_Log(L"%08X %08X", (DWORD)(ULONG_PTR)hWnd, uFlags);

    RECT rc{};
    GetWindowRect(hWnd, &rc);

    // Skip if no size.
    if (uFlags & SWP_NOSIZE) {
        Wh_Log(L"Skipping");
        return SetWindowPos_Original(hWnd, hWndInsertAfter, X, Y, cx, cy,
                                     uFlags | SWP_NOMOVE);
    }

    if (uFlags & SWP_NOMOVE) {
        uFlags &= ~SWP_NOMOVE;
        X = rc.left;
        Y = rc.top;
    }

    AdjustCoreWindowPos(hWnd, &X, &Y, &cx, &cy);

    BOOL ret =
        SetWindowPos_Original(hWnd, hWndInsertAfter, X, Y, cx, cy, uFlags);

    if (g_target == Target::ShellExperienceHost &&
        GetWindowThreadProcessId(hWnd, nullptr) == GetCurrentThreadId()) {
        UpdateToastStyleSafe(hWnd);
    }

    return ret;
}

using RunFromWindowThreadProc_t = void(WINAPI*)(PVOID parameter);

bool RunFromWindowThread(HWND hWnd,
                         RunFromWindowThreadProc_t proc,
                         PVOID procParam) {
    static const UINT runFromWindowThreadRegisteredMsg =
        RegisterWindowMessage(L"Windhawk_RunFromWindowThread_" WH_MOD_ID);

    struct RUN_FROM_WINDOW_THREAD_PARAM {
        RunFromWindowThreadProc_t proc;
        PVOID procParam;
    };

    DWORD dwThreadId = GetWindowThreadProcessId(hWnd, nullptr);
    if (dwThreadId == 0) {
        return false;
    }

    if (dwThreadId == GetCurrentThreadId()) {
        proc(procParam);
        return true;
    }

    HHOOK hook = SetWindowsHookEx(
        WH_CALLWNDPROC,
        [](int nCode, WPARAM wParam, LPARAM lParam) -> LRESULT {
            if (nCode == HC_ACTION) {
                const CWPSTRUCT* cwp = (const CWPSTRUCT*)lParam;
                if (cwp->message == runFromWindowThreadRegisteredMsg) {
                    RUN_FROM_WINDOW_THREAD_PARAM* param =
                        (RUN_FROM_WINDOW_THREAD_PARAM*)cwp->lParam;
                    param->proc(param->procParam);
                }
            }

            return CallNextHookEx(nullptr, nCode, wParam, lParam);
        },
        nullptr, dwThreadId);
    if (!hook) {
        return false;
    }

    RUN_FROM_WINDOW_THREAD_PARAM param;
    param.proc = proc;
    param.procParam = procParam;
    SendMessage(hWnd, runFromWindowThreadRegisteredMsg, 0, (LPARAM)&param);

    UnhookWindowsHookEx(hook);

    return true;
}

namespace ShellExperienceHost {

void ApplySettings(bool resetPlacement,
                   std::vector<HWND> windows = GetMonitoredWindows()) {
    for (HWND hwnd : GetCoreWindows()) {
        if (std::find(windows.begin(), windows.end(), hwnd) == windows.end()) {
            windows.push_back(hwnd);
        }
    }

    for (HWND hwnd : windows) {
        struct ApplySettingsParams {
            HWND hwnd;
            bool resetPlacement;
        } params{hwnd, resetPlacement};

        RunFromWindowThread(
            hwnd,
            [](PVOID parameter) {
                const auto& [hwnd, resetPlacement] =
                    *static_cast<ApplySettingsParams*>(parameter);
                auto monitor = FindMouseMonitor(hwnd);
                if (monitor) {
                    StopMouseMonitor(*monitor);
                }

                if (resetPlacement) {
                    RemovePropW(hwnd, kAvoidanceCornerProp);
                    if (monitor) {
                        monitor->lastMoveCursor.reset();
                    }
                    RECT rc;
                    if (GetWindowRect(hwnd, &rc)) {
                        int x = rc.left;
                        int y = rc.top;
                        int cx = rc.right - rc.left;
                        int cy = rc.bottom - rc.top;
                        AdjustCoreWindowPos(hwnd, &x, &y, &cx, &cy);
                        SetWindowPos_Original(hwnd, nullptr, x, y, cx, cy,
                                              SWP_NOZORDER | SWP_NOACTIVATE);
                    }
                }

                UpdateToastStyleSafe(hwnd);
                if (monitor) {
                    StartMouseMonitor(*monitor, GetSettings());
                }
            },
            &params);
    }
}

}  // namespace ShellExperienceHost

bool HookTwinuiPcshellSymbols() {
    HMODULE module = LoadLibraryEx(L"twinui.pcshell.dll", nullptr,
                                   LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!module) {
        Wh_Log(L"Loading twinui.pcshell.dll failed");
        return false;
    }

    // twinui.pcshell.dll
    WindhawkUtils::SYMBOL_HOOK symbolHooks[] = {
        {
            {LR"(private: long __cdecl CToastCenterExperienceManager::PositionView(void))"},
            &CToastCenterExperienceManager_PositionView_Original,
            CToastCenterExperienceManager_PositionView_Hook,
        },
    };

    if (!HookSymbols(module, symbolHooks, ARRAYSIZE(symbolHooks))) {
        Wh_Log(L"HookSymbols failed");
        return false;
    }

    return true;
}

bool LoadSettings() {
    Settings settings{};
    settings.monitor = Wh_GetIntSetting(L"monitor");
    auto monitorInterfaceName =
        WindhawkUtils::StringSetting::make(L"monitorInterfaceName");
    settings.monitorInterfaceName = monitorInterfaceName.get();

    PCWSTR horizontalPlacement = Wh_GetStringSetting(L"horizontalPlacement");
    settings.horizontalPlacement = HorizontalPlacement::right;
    if (wcscmp(horizontalPlacement, L"left") == 0) {
        settings.horizontalPlacement = HorizontalPlacement::left;
    } else if (wcscmp(horizontalPlacement, L"center") == 0) {
        settings.horizontalPlacement = HorizontalPlacement::center;
    }
    Wh_FreeStringSetting(horizontalPlacement);

    settings.horizontalDistanceFromScreenEdge =
        Wh_GetIntSetting(L"horizontalDistanceFromScreenEdge");

    PCWSTR verticalPlacement = Wh_GetStringSetting(L"verticalPlacement");
    settings.verticalPlacement = VerticalPlacement::bottom;
    if (wcscmp(verticalPlacement, L"top") == 0) {
        settings.verticalPlacement = VerticalPlacement::top;
    } else if (wcscmp(verticalPlacement, L"center") == 0) {
        settings.verticalPlacement = VerticalPlacement::center;
    }
    Wh_FreeStringSetting(verticalPlacement);

    settings.verticalDistanceFromScreenEdge =
        Wh_GetIntSetting(L"verticalDistanceFromScreenEdge");

    settings.mouseAvoidanceDistance =
        std::max(0, Wh_GetIntSetting(L"mouseAvoidanceDistance"));
    const int interval = Wh_GetIntSetting(L"mousePollIntervalMs");
    settings.mousePollIntervalMs =
        interval > 0 ? static_cast<DWORD>(interval) : kDefaultMousePollIntervalMs;

    PCWSTR animationDirection = Wh_GetStringSetting(L"animationDirection");
    settings.animationDirection = AnimationDirection::automatic;
    if (wcscmp(animationDirection, L"fromLeft") == 0) {
        settings.animationDirection = AnimationDirection::fromLeft;
    } else if (wcscmp(animationDirection, L"fromRight") == 0) {
        settings.animationDirection = AnimationDirection::fromRight;
    } else if (wcscmp(animationDirection, L"fromTop") == 0) {
        settings.animationDirection = AnimationDirection::fromTop;
    } else if (wcscmp(animationDirection, L"fromBottom") == 0) {
        settings.animationDirection = AnimationDirection::fromBottom;
    }
    Wh_FreeStringSetting(animationDirection);

    std::lock_guard lock(g_settingsMutex);
    const bool placementChanged =
        settings.monitor != g_settings.monitor ||
        settings.monitorInterfaceName != g_settings.monitorInterfaceName ||
        settings.horizontalPlacement != g_settings.horizontalPlacement ||
        settings.horizontalDistanceFromScreenEdge !=
            g_settings.horizontalDistanceFromScreenEdge ||
        settings.verticalPlacement != g_settings.verticalPlacement ||
        settings.verticalDistanceFromScreenEdge !=
            g_settings.verticalDistanceFromScreenEdge;
    g_settings = std::move(settings);
    return placementChanged;
}

BOOL Wh_ModInit() {
    Wh_Log(L">");

    LoadSettings();

    g_target = Target::Explorer;

    WCHAR moduleFilePath[MAX_PATH];
    switch (
        GetModuleFileName(nullptr, moduleFilePath, ARRAYSIZE(moduleFilePath))) {
        case 0:
        case ARRAYSIZE(moduleFilePath):
            Wh_Log(L"GetModuleFileName failed");
            return FALSE;

        default:
            if (PCWSTR moduleFileName = wcsrchr(moduleFilePath, L'\\')) {
                moduleFileName++;
                if (_wcsicmp(moduleFileName, L"ShellExperienceHost.exe") == 0) {
                    g_target = Target::ShellExperienceHost;
                }
            } else {
                Wh_Log(L"GetModuleFileName returned an unsupported path");
                return FALSE;
            }
            break;
    }

    WindhawkUtils::SetFunctionHook(SetWindowPos, SetWindowPos_Hook,
                                   &SetWindowPos_Original);

    if (g_target == Target::ShellExperienceHost) {
        g_mouseCheckMessage = RegisterWindowMessageW(
            L"Windhawk_NotificationMouseCheck_" WH_MOD_ID);
        HookVisualStateManagerGoToState();
    }

    if (g_target == Target::Explorer) {
        if (!HookTwinuiPcshellSymbols()) {
            return FALSE;
        }

        WindhawkUtils::SetFunctionHook(MonitorFromPoint, MonitorFromPoint_Hook,
                                       &MonitorFromPoint_Original);
    }

    return TRUE;
}

void Wh_ModAfterInit() {
    Wh_Log(L">");

    if (g_target == Target::ShellExperienceHost) {
        ShellExperienceHost::ApplySettings(true);
    }
}

void Wh_ModBeforeUninit() {
    Wh_Log(L">");

    g_unloading = true;

    if (g_target == Target::ShellExperienceHost) {
        auto windows = GetMonitoredWindows();
        for (HWND hwnd : windows) {
            // A zero generation requests synchronous teardown during unload.
            SendMessageW(hwnd, g_mouseCheckMessage, 0, 0);
        }
        ShellExperienceHost::ApplySettings(true, std::move(windows));
    }
}

void Wh_ModUninit() {
    Wh_Log(L">");
}

void Wh_ModSettingsChanged() {
    Wh_Log(L">");

    const bool placementChanged = LoadSettings();

    if (g_target == Target::ShellExperienceHost) {
        ShellExperienceHost::ApplySettings(placementChanged);
    }
}
