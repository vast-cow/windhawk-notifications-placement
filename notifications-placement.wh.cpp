// ==WindhawkMod==
// @id              notifications-placement-fork
// @name            Customize Windows notifications placement - Mouse avoidance
// @description     Move notifications away from the cursor and align display and dismissal animations with their position. Mouse polling runs only while notifications are displayed.
// @version         1.3
// @author          m417z
// @github          https://github.com/m417z
// @twitter         https://twitter.com/m417z
// @homepage        https://m417z.com/
// @include         explorer.exe
// @include         ShellExperienceHost.exe
// @architecture    x86-64
// @compilerOptions -lole32 -loleaut32 -lruntimeobject -lshcore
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

## Mouse avoidance (local modification)

While notifications are displayed, the mod checks the shortest straight-line
distance from the cursor to each notification window rectangle at the
**Mouse polling interval (ms)**.
The interval is in milliseconds and defaults to 300 ms. Values of 0 or less use
300 ms. Changes take effect when you save the settings. If the cursor is on the
same monitor and the distance is at or below **Mouse avoidance distance**,
the notification moves to an adjacent corner.

Each window chooses its first escape independently. It moves to the adjacent
corner farther from the cursor, with the horizontal neighbor winning an exact
tie. On later escapes, it skips the corner it just left. For example, after
moving from bottom-right to bottom-left, it next moves to top-left.

The setting defaults to 48 device-independent pixels (DIP) and scales with
the notification monitor's DPI. With a value of 0, including negative values
treated as 0, the cursor must be inside or on the edge of the rectangle.
The chosen corner is retained until another avoidance move or a settings
change. Selecting Center on either axis disables mouse avoidance. The monitor,
DPI and edge-distance settings remain in effect.

In Automatic mode, notifications on the left enter from and dismiss to the
left edge, and notifications on the right use the right edge. This applies as
soon as a notification moves to another corner. With centered horizontal
placement, bottom-aligned notifications use the bottom edge, and other vertical
placements use the top edge. Selecting an edge manually uses that edge
for both display and dismissal at any position.

Only Windows 10 64-bit and Windows 11 are supported.

![Screenshot](https://i.imgur.com/4PxMvLg.png)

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
- mouseAvoidanceDistance: 48
  $name: Mouse avoidance distance
  $description: >-
    Maximum distance from the notification window in device-independent pixels
    (DIP) at which the notification moves away. Negative values are treated as 0.
- mousePollIntervalMs: 300
  $name: Mouse polling interval (ms)
  $description: >-
    Time between mouse avoidance checks in milliseconds while notifications
    are displayed. Values of 0 or less use the default of 300 ms.
- animationDirection: automatic
  $name: Notification display and dismissal animation direction
  $description: >-
    The edge notifications enter from and dismiss to. Automatic follows the
    current placement, including after mouse avoidance. Choosing an edge
    keeps that direction when the notification moves.
  $options:
  - automatic: Automatic
  - fromLeft: From left
  - fromRight: From right
  - fromTop: From top
  - fromBottom: From bottom
*/
// ==/WindhawkModSettings==

#include <windhawk_utils.h>

#undef GetCurrentTime

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Core.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Media.Animation.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/base.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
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

struct Settings {
    int monitor;
    std::wstring monitorInterfaceName;
    HorizontalPlacement horizontalPlacement;
    int horizontalDistanceFromScreenEdge;
    VerticalPlacement verticalPlacement;
    int verticalDistanceFromScreenEdge;
    int mouseAvoidanceDistance;
    AnimationDirection animationDirection;
};

Settings g_settings{};
std::mutex g_settingsMutex;

Settings GetSettings() {
    std::lock_guard<std::mutex> lock(g_settingsMutex);
    return g_settings;
}

// The same HWND is positioned by both explorer.exe and ShellExperienceHost.exe.
// Store the selected corner on the HWND itself, not in process-local state.
// Encode both corners of the last move in a small integer (1..16).
constexpr wchar_t kAvoidanceCornerProp[] =
    L"Windhawk.notifications-placement-fork.MouseAvoidanceCorner.v2";
constexpr DWORD kDefaultMousePollIntervalMs = 300;
HANDLE g_mouseStopEvent = nullptr;
HANDLE g_mouseThread = nullptr;

// Bit 0: right; bit 1: bottom. Flipping one bit selects an adjacent corner.
enum class Corner : unsigned {
    topLeft = 0,
    topRight = 1,
    bottomLeft = 2,
    bottomRight = 3,
};

struct Placement {
    HorizontalPlacement horizontal;
    VerticalPlacement vertical;
};

bool IsCornerPlacement(const Settings& settings) {
    return settings.horizontalPlacement != HorizontalPlacement::center &&
           settings.verticalPlacement != VerticalPlacement::center;
}

Corner ConfiguredCorner(const Settings& settings) {
    return static_cast<Corner>(
        (settings.horizontalPlacement == HorizontalPlacement::right ? 1u : 0u) |
        (settings.verticalPlacement == VerticalPlacement::bottom ? 2u : 0u));
}

struct EscapeMove {
    Corner from;
    Corner to;
};

HANDLE EncodeEscapeMove(Corner from, Corner to) {
    return reinterpret_cast<HANDLE>(1 + 4 * static_cast<ULONG_PTR>(from) +
                                    static_cast<ULONG_PTR>(to));
}

std::optional<EscapeMove> DecodeEscapeMove(HANDLE property) {
    ULONG_PTR value = reinterpret_cast<ULONG_PTR>(property);
    if (value < 1 || value > 16) {
        return std::nullopt;
    }
    --value;
    return EscapeMove{static_cast<Corner>(value / 4),
                      static_cast<Corner>(value % 4)};
}

Placement CornerPlacement(Corner corner) {
    unsigned bits = static_cast<unsigned>(corner);
    return {bits & 1u ? HorizontalPlacement::right : HorizontalPlacement::left,
            bits & 2u ? VerticalPlacement::bottom : VerticalPlacement::top};
}

Placement EffectivePlacement(HWND hwnd, const Settings& settings) {
    if (g_unloading) {
        return {HorizontalPlacement::right, VerticalPlacement::bottom};
    }
    if (!IsCornerPlacement(settings)) {
        return {settings.horizontalPlacement, settings.verticalPlacement};
    }
    auto move = DecodeEscapeMove(GetPropW(hwnd, kAvoidanceCornerProp));
    return CornerPlacement(move ? move->to : ConfiguredCorner(settings));
}

POINT CornerPoint(const RECT& area, Corner corner) {
    unsigned bits = static_cast<unsigned>(corner);
    return {bits & 1u ? area.right - 1 : area.left,
            bits & 2u ? area.bottom - 1 : area.top};
}

double CornerDistanceSquared(POINT cursor, const RECT& area, Corner corner) {
    POINT point = CornerPoint(area, corner);
    double dx = static_cast<double>(cursor.x) - point.x;
    double dy = static_cast<double>(cursor.y) - point.y;
    return dx * dx + dy * dy;
}

Corner ChooseAdjacentCorner(Corner current, POINT cursor, const RECT& area,
                            std::optional<Corner> cornerToAvoid) {
    unsigned bits = static_cast<unsigned>(current);
    Corner horizontal = static_cast<Corner>(bits ^ 1u);
    Corner vertical = static_cast<Corner>(bits ^ 2u);
    if (cornerToAvoid == horizontal) {
        return vertical;
    }
    if (cornerToAvoid == vertical) {
        return horizontal;
    }
    return CornerDistanceSquared(cursor, area, horizontal) >=
                   CornerDistanceSquared(cursor, area, vertical)
               ? horizontal
               : vertical;
}

enum class Target {
    Explorer,
    ShellExperienceHost,
};

Target g_target;

thread_local bool g_inCToastCenterExperienceManager_PositionView;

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

bool IsNotificationCoreWindow(HWND hWnd) {
    WCHAR szClassName[32];
    if (!hWnd || GetClassName(hWnd, szClassName, ARRAYSIZE(szClassName)) == 0 ||
        _wcsicmp(szClassName, L"Windows.UI.Core.CoreWindow") != 0) {
        return false;
    }

    DWORD processId = 0;
    if (!GetWindowThreadProcessId(hWnd, &processId)) {
        return false;
    }

    if (processId != GetCurrentProcessId() ||
        g_target != Target::ShellExperienceHost) {
        if (_wcsicmp(GetProcessFileName(processId).c_str(),
                     L"ShellExperienceHost.exe") != 0) {
            return false;
        }
    }

    return true;
}

enum class NotificationTitle {
    empty,
    nonTarget,
    target,
};

PCWSTR NotificationTitleReason(NotificationTitle title) {
    switch (title) {
        case NotificationTitle::empty:
            return L"title empty or unavailable";
        case NotificationTitle::nonTarget:
            return L"title is not a target";
        case NotificationTitle::target:
            return L"visible target title";
    }
    return L"unknown title match";
}

NotificationTitle MatchNotificationTitle(HWND hwnd, bool logRejection = false) {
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
    NotificationTitle title = NotificationTitle::empty;
    if (GetWindowText(hwnd, szWindowText, ARRAYSIZE(szWindowText)) != 0) {
        title = newNotificationStrings.contains(szWindowText)
                    ? NotificationTitle::target
                    : NotificationTitle::nonTarget;
    }
    if (logRejection && title != NotificationTitle::target) {
        Wh_Log(L"CoreWindow hwnd=%p ignored (%s), window text: %s", hwnd,
               NotificationTitleReason(title), szWindowText);
    }
    return title;
}

bool IsTargetCoreWindow(HWND hwnd, bool* candidate = nullptr) {
    const bool isCandidate = IsNotificationCoreWindow(hwnd);
    if (candidate) {
        *candidate = isCandidate;
    }
    return isCandidate &&
           MatchNotificationTitle(hwnd, true) == NotificationTitle::target;
}

std::vector<HWND> GetCoreWindows(std::unordered_set<HWND>* candidates = nullptr) {
    struct ENUM_WINDOWS_PARAM {
        std::vector<HWND>* hWnds;
        std::unordered_set<HWND>* candidates;
    };

    std::vector<HWND> hWnds;
    ENUM_WINDOWS_PARAM param = {&hWnds, candidates};
    EnumWindows(
        [](HWND hWnd, LPARAM lParam) -> BOOL {
            ENUM_WINDOWS_PARAM& param = *(ENUM_WINDOWS_PARAM*)lParam;

            DWORD pid = 0;
            if (GetWindowThreadProcessId(hWnd, &pid) &&
                pid == GetCurrentProcessId()) {
                bool candidate = false;
                if (IsTargetCoreWindow(hWnd, &candidate)) {
                    param.hWnds->push_back(hWnd);
                }
                if (candidate && param.candidates) {
                    param.candidates->insert(hWnd);
                }
            }

            return TRUE;
        },
        (LPARAM)&param);

    return hWnds;
}

void AdjustCoreWindowPos(HWND hwnd, int* x, int* y, int* cx, int* cy) {
    const Settings settings = GetSettings();
    const Placement placement = EffectivePlacement(hwnd, settings);
    Wh_Log(L"Placement before hwnd=%p pid=%lu: %dx%d %dx%d", hwnd,
           GetCurrentProcessId(), *x, *y, *cx, *cy);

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
        Wh_Log(L"Placement hwnd=%p: source monitor work area unavailable", hwnd);
        return;
    }

    HMONITOR destMonitor = nullptr;

    if (!g_unloading) {
        if (!settings.monitorInterfaceName.empty()) {
            destMonitor = GetMonitorByInterfaceNameSubstr(
                settings.monitorInterfaceName.c_str());
        } else if (settings.monitor == 0) {
            POINT pt;
            GetCursorPos(&pt);
            destMonitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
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
    int horizontalDistanceFromScreenEdge = 0;
    int verticalDistanceFromScreenEdge = 0;

    Wh_Log(L"Placement hwnd=%p: monitor %p -> %p", hwnd, srcMonitor,
           destMonitor);

    if (destMonitor != srcMonitor) {
        UINT destMonitorDpiX = 96;
        UINT destMonitorDpiY = 96;
        GetDpiForMonitor(destMonitor, MDT_DEFAULT, &destMonitorDpiX,
                         &destMonitorDpiY);

        if (!GetMonitorWorkArea(destMonitor, &destMonitorWorkArea)) {
            Wh_Log(L"Placement hwnd=%p: destination monitor work area unavailable",
                   hwnd);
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

        if (!g_unloading) {
            horizontalDistanceFromScreenEdge =
                MulDiv(settings.horizontalDistanceFromScreenEdge,
                       destMonitorDpiX, 96);
            verticalDistanceFromScreenEdge = MulDiv(
                settings.verticalDistanceFromScreenEdge, destMonitorDpiY, 96);
        }
    } else {
        CopyRect(&destMonitorWorkArea, &srcMonitorWorkArea);

        if (!g_unloading) {
            horizontalDistanceFromScreenEdge =
                MulDiv(settings.horizontalDistanceFromScreenEdge,
                       srcMonitorDpiX, 96);
            verticalDistanceFromScreenEdge = MulDiv(
                settings.verticalDistanceFromScreenEdge, srcMonitorDpiY, 96);
        }
    }

    switch (placement.horizontal) {
        case HorizontalPlacement::right:
            *x = destMonitorWorkArea.right - *cx -
                 horizontalDistanceFromScreenEdge;
            break;

        case HorizontalPlacement::left:
            *x = destMonitorWorkArea.left + horizontalDistanceFromScreenEdge;
            break;

        case HorizontalPlacement::center:
            *x = destMonitorWorkArea.left +
                 (destMonitorWorkArea.right - destMonitorWorkArea.left - *cx) /
                     2 +
                 horizontalDistanceFromScreenEdge;
            break;
    }

    switch (placement.vertical) {
        case VerticalPlacement::bottom:
            *y = destMonitorWorkArea.bottom - *cy -
                 verticalDistanceFromScreenEdge;
            break;

        case VerticalPlacement::top:
            *y = destMonitorWorkArea.top + verticalDistanceFromScreenEdge;
            break;

        case VerticalPlacement::center:
            *y = destMonitorWorkArea.top +
                 (destMonitorWorkArea.bottom - destMonitorWorkArea.top - *cy) /
                     2 +
                 verticalDistanceFromScreenEdge;
            break;
    }

    Wh_Log(L"Placement after hwnd=%p pid=%lu: %dx%d %dx%d", hwnd,
           GetCurrentProcessId(), *x, *y, *cx, *cy);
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
        const Settings settings = GetSettings();
        HMONITOR monitor = nullptr;

        if (!settings.monitorInterfaceName.empty()) {
            monitor = GetMonitorByInterfaceNameSubstr(
                settings.monitorInterfaceName.c_str());
        } else if (settings.monitor == 0) {
            POINT cursorPt;
            GetCursorPos(&cursorPt);
            monitor =
                MonitorFromPoint_Original(cursorPt, MONITOR_DEFAULTTONEAREST);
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
std::optional<AnimationDirection> GetAnimationDirection(
    const Settings& settings, Placement placement) {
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

bool IsVerticalSlide(std::optional<AnimationDirection> direction) {
    return direction == AnimationDirection::fromTop ||
           direction == AnimationDirection::fromBottom;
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
void ApplyVerticalAlignment(FrameworkElement toastCenterView,
                            VerticalPlacement placement) {
    static thread_local winrt::weak_ref<FrameworkElement> previousView;
    static thread_local VerticalAlignment originalAlignment;
    if (previousView.get() != toastCenterView) {
        originalAlignment = toastCenterView.VerticalAlignment();
        previousView = winrt::make_weak(toastCenterView);
    }

    VerticalAlignment alignment = originalAlignment;
    if (!g_unloading) {
        switch (placement) {
            case VerticalPlacement::bottom:
                break;

            case VerticalPlacement::top:
                alignment = VerticalAlignment::Top;
                break;

            case VerticalPlacement::center:
                alignment = VerticalAlignment::Center;
                break;
        }
    }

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

thread_local HWND g_toastWindow;
std::atomic<bool> g_toastDragHookAttempted;
std::atomic<bool> g_toastDragHooksReady;

bool IsVerticalDragOnToastThread(bool* fromTop) {
    if (!g_toastWindow || !g_toastDragHooksReady || g_unloading ||
        GetWindowThreadProcessId(g_toastWindow, nullptr) != GetCurrentThreadId()) {
        return false;
    }

    const Settings settings = GetSettings();
    const Placement placement = EffectivePlacement(g_toastWindow, settings);
    const auto direction = GetAnimationDirection(settings, placement);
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

    if (g_unloading || g_toastDragHookAttempted.exchange(true)) {
        return;
    }

    Media::Animation::Storyboard storyboard;
    Input::ManipulationDeltaRoutedEventArgs deltaArgs;

    void** storyboardVtable =
        *reinterpret_cast<void***>(winrt::get_abi(storyboard));
    void** deltaArgsVtable =
        *reinterpret_cast<void***>(winrt::get_abi(deltaArgs));

    if (WindhawkUtils::SetFunctionHook(
            reinterpret_cast<Storyboard_Begin_t>(
                storyboardVtable[kStoryboardBeginSlot]),
            Storyboard_Begin_Hook, &Storyboard_Begin_Original) &&
        WindhawkUtils::SetFunctionHook(
            reinterpret_cast<ManipulationDeltaRoutedEventArgs_get_Cumulative_t>(
                deltaArgsVtable[kManipulationDeltaArgsCumulativeSlot]),
            ManipulationDeltaRoutedEventArgs_get_Cumulative_Hook,
            &ManipulationDeltaRoutedEventArgs_get_Cumulative_Original) &&
        Wh_ApplyHookOperations()) {
        g_toastDragHooksReady = true;
    } else {
        Wh_Log(L"Failed to install toast drag hooks");
    }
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

    ApplySlideAxis(mainGrid, IsVerticalSlide(direction),
                   direction == AnimationDirection::fromTop ? -1 : 1);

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

    const Settings settings = GetSettings();
    const Placement placement = EffectivePlacement(hwnd, settings);
    const auto direction = GetAnimationDirection(settings, placement);
    g_toastWindow = hwnd;

    ApplyVerticalAlignment(toastCenterView, placement.vertical);
    RemoveLegacyRotation(toastCenterGrid);

    FlowDirection systemFlowDirection = toastCenterGrid.FlowDirection();

    EnumChildElements(toastCenterGrid, [&](FrameworkElement toastView) {
        if (IsToastViewName(toastView.Name())) {
            ApplyToastViewStyle(toastView, systemFlowDirection, direction);
        }

        return false;  // continue enumeration to find all toast views
    });

    if (IsVerticalSlide(direction)) {
        HookToastDrag();
    }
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

    using winrt::Windows::UI::Core::CoreWindow;
    auto coreWindow = CoreWindow::GetForCurrentThread();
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
    // A toast's transitions are created when it's first shown, right before
    // they start, so the toast's style is also applied here.
    const auto& state = *reinterpret_cast<const winrt::hstring*>(&stateName);
    if (useTransitions && control && IsSlideState(state)) {
        try {
            winrt::Windows::Foundation::IInspectable object{nullptr};
            winrt::copy_from_abi(object, control);
            auto toastView = object.try_as<FrameworkElement>();
            if (toastView && IsToastViewName(toastView.Name())) {
                auto toastCenterGrid =
                    Media::VisualTreeHelper::GetParent(toastView)
                        .try_as<FrameworkElement>();
                if (toastCenterGrid &&
                    toastCenterGrid.Name() == L"ToastCenterGrid") {
                    if (HWND hwnd = GetCurrentCoreWindowHandle()) {
                        const Settings settings = GetSettings();
                        const auto placement = EffectivePlacement(hwnd, settings);
                        const auto direction =
                            GetAnimationDirection(settings, placement);
                        ApplyToastViewStyle(
                            toastView, toastCenterGrid.FlowDirection(), direction);
                        g_toastWindow = hwnd;
                        if (IsVerticalSlide(direction)) {
                            HookToastDrag();
                        }
                    }
                }
            }
        } catch (...) {
            HRESULT hr = winrt::to_hresult();
            Wh_Log(L"Error %08X", hr);
        }
    }

    return VisualStateManager_GoToState_Original(pThis, control, stateName,
                                                 useTransitions, succeeded);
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
    if (!WindhawkUtils::SetFunctionHook(
            reinterpret_cast<VisualStateManager_GoToState_t>(
                vtable[kGoToStateSlot]),
            VisualStateManager_GoToState_Hook,
            &VisualStateManager_GoToState_Original)) {
        Wh_Log(L"Failed to hook VisualStateManager::GoToState");
        return false;
    }
    return true;
}

using SetWindowPos_t = decltype(&SetWindowPos);
SetWindowPos_t SetWindowPos_Original;
BOOL WINAPI SetWindowPos_Hook(HWND hWnd,
                              HWND hWndInsertAfter,
                              int X,
                              int Y,
                              int cx,
                              int cy,
                              UINT uFlags) {
    auto original = [&]() {
        return SetWindowPos_Original(hWnd, hWndInsertAfter, X, Y, cx, cy,
                                     uFlags);
    };

    if (!IsTargetCoreWindow(hWnd)) {
        return original();
    }

    Wh_Log(L"Placement request hwnd=%p flags=%08X", hWnd, uFlags);

    if (uFlags & SWP_NOSIZE) {
        Wh_Log(L"Placement hwnd=%p skipped: no size", hWnd);
        uFlags |= SWP_NOMOVE;
    } else {
        if (uFlags & SWP_NOMOVE) {
            RECT rc{};
            GetWindowRect(hWnd, &rc);
            uFlags &= ~SWP_NOMOVE;
            X = rc.left;
            Y = rc.top;
        }
        AdjustCoreWindowPos(hWnd, &X, &Y, &cx, &cy);
    }

    BOOL ret = original();
    // A placement call without a size can precede the next toast's reveal.
    if (ret && g_target == Target::ShellExperienceHost &&
        GetWindowThreadProcessId(hWnd, nullptr) == GetCurrentThreadId()) {
        UpdateToastStyleSafe(hWnd);
    }

    return ret;
}

namespace ShellExperienceHost {

constexpr ULONGLONG kAvoidanceLogIntervalMs = 60'000;

struct AvoidanceSkip {
    std::wstring_view reason;
    ULONGLONG lastLog;
    unsigned checks;
};

// The window action reports on the owning UI thread. The monitor removes
// the state after its synchronous window action returns.
std::mutex g_avoidanceLogMutex;
std::unordered_map<HWND, AvoidanceSkip> g_avoidanceSkips;

unsigned CountAvoidanceSkip(HWND hwnd, std::wstring_view reason) {
    std::lock_guard<std::mutex> lock(g_avoidanceLogMutex);
    const ULONGLONG now = GetTickCount64();
    auto& skip = g_avoidanceSkips[hwnd];
    if (skip.reason != reason) {
        skip = {reason, now, 0};
        return 1;
    }
    ++skip.checks;
    if (now - skip.lastLog < kAvoidanceLogIntervalMs) {
        return 0;
    }
    const unsigned checks = skip.checks;
    skip = {reason, now, 0};
    return checks;
}

void ForgetAvoidanceSkip(HWND hwnd) {
    std::lock_guard<std::mutex> lock(g_avoidanceLogMutex);
    g_avoidanceSkips.erase(hwnd);
}

struct AvoidanceDistance {
    double squared;
    double threshold;
};

bool LogAvoidanceSkip(HWND hwnd,
                      PCWSTR reason,
                      std::optional<AvoidanceDistance> distance = std::nullopt) {
    if (const unsigned checks = CountAvoidanceSkip(hwnd, reason)) {
        if (distance) {
            Wh_Log(L"Mouse avoidance hwnd=%p skipped: %s, distance=%.2f px, "
                   L"threshold=%.2f px, checks=%u",
                   hwnd, reason, std::sqrt(distance->squared),
                   distance->threshold, checks);
        } else {
            Wh_Log(L"Mouse avoidance hwnd=%p skipped: %s, checks=%u", hwnd,
                   reason, checks);
        }
    }
    return false;
}

PCWSTR CornerName(Corner corner) {
    constexpr PCWSTR names[] = {L"top-left", L"top-right", L"bottom-left",
                                L"bottom-right"};
    return names[static_cast<unsigned>(corner)];
}

bool TryAvoidMouse(HWND hwnd) {
    const Settings settings = GetSettings();
    if (g_unloading) {
        return LogAvoidanceSkip(hwnd, L"mod disabling");
    }
    if (!IsWindowVisible(hwnd)) {
        return LogAvoidanceSkip(hwnd, L"hidden");
    }
    if (!IsCornerPlacement(settings)) {
        return LogAvoidanceSkip(hwnd, L"placement is not a corner");
    }

    POINT cursor{};
    RECT rc{};
    if (!GetCursorPos(&cursor)) {
        return LogAvoidanceSkip(hwnd, L"coordinate retrieval failure (GetCursorPos)");
    }
    if (!GetWindowRect(hwnd, &rc)) {
        return LogAvoidanceSkip(hwnd, L"coordinate retrieval failure (GetWindowRect)");
    }
    if (IsRectEmpty(&rc)) {
        return LogAvoidanceSkip(hwnd, L"empty window rectangle");
    }
    HMONITOR monitor = MonitorFromRect(&rc, MONITOR_DEFAULTTONULL);
    if (!monitor) {
        return LogAvoidanceSkip(hwnd, L"window is off-screen");
    }
    if (monitor != MonitorFromPoint(cursor, MONITOR_DEFAULTTONULL)) {
        return LogAvoidanceSkip(hwnd, L"different monitor");
    }

    UINT dpiX = 96, dpiY = 96;
    GetDpiForMonitor(monitor, MDT_DEFAULT, &dpiX, &dpiY);
    double threshold = settings.mouseAvoidanceDistance * (dpiX / 96.0);
    double dx = static_cast<double>(cursor.x) -
                std::clamp(cursor.x, rc.left, rc.right);
    double dy = static_cast<double>(cursor.y) -
                std::clamp(cursor.y, rc.top, rc.bottom);
    const AvoidanceDistance distance{dx * dx + dy * dy, threshold};
    if (distance.squared > threshold * threshold) {
        return LogAvoidanceSkip(hwnd, L"distance exceeded", distance);
    }

    RECT area{};
    if (!GetMonitorWorkArea(monitor, &area) || IsRectEmpty(&area)) {
        return LogAvoidanceSkip(hwnd, L"monitor work area unavailable", distance);
    }

    HANDLE oldCorner = GetPropW(hwnd, kAvoidanceCornerProp);
    auto lastMove = DecodeEscapeMove(oldCorner);
    Corner current = lastMove ? lastMove->to : ConfiguredCorner(settings);
    auto cornerToAvoid = lastMove ? std::optional{lastMove->from} : std::nullopt;
    Corner next = ChooseAdjacentCorner(current, cursor, area, cornerToAvoid);
    Placement placement = CornerPlacement(next);
    int marginX = MulDiv(settings.horizontalDistanceFromScreenEdge, dpiX, 96);
    int marginY = MulDiv(settings.verticalDistanceFromScreenEdge, dpiY, 96);
    int width = rc.right - rc.left;
    int height = rc.bottom - rc.top;
    int x = placement.horizontal == HorizontalPlacement::right
                ? area.right - width - marginX : area.left + marginX;
    int y = placement.vertical == VerticalPlacement::bottom
                ? area.bottom - height - marginY : area.top + marginY;

    if (x == rc.left && y == rc.top) {
        return LogAvoidanceSkip(hwnd, L"same destination", distance);
    }

    auto logMove = [&](PCWSTR result, unsigned checks, DWORD error) {
        Wh_Log(L"Mouse avoidance hwnd=%p %s, corner %s -> %s, "
               L"position (%ld,%ld) -> (%d,%d), distance=%.2f px, "
               L"threshold=%.2f px, checks=%u, error=%lu",
               hwnd, result, CornerName(current), CornerName(next), rc.left,
               rc.top, x, y, std::sqrt(distance.squared), distance.threshold,
               checks, error);
    };
    auto logMoveFailure = [&](PCWSTR reason, DWORD error) {
        if (const unsigned checks = CountAvoidanceSkip(hwnd, reason)) {
            logMove(reason, checks, error);
        }
    };

    // Publish the corner first, so even a concurrent Windows placement request
    // uses the new corner. SetProp is shared by both hooked processes.
    HANDLE newCorner = EncodeEscapeMove(current, next);
    if (!SetPropW(hwnd, kAvoidanceCornerProp, newCorner)) {
        logMoveFailure(L"move failed (SetPropW)", GetLastError());
        return false;
    }

    // Do not call the hook here: its no-size branch intentionally blocks moves.
    if (!SetWindowPos_Original(hwnd, nullptr, x, y, 0, 0,
                               SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE |
                               SWP_NOOWNERZORDER)) {
        const DWORD error = GetLastError();
        if (oldCorner) {
            SetPropW(hwnd, kAvoidanceCornerProp, oldCorner);
        } else {
            RemovePropW(hwnd, kAvoidanceCornerProp);
        }
        logMoveFailure(L"move failed (SetWindowPos)", error);
        return false;
    }

    ForgetAvoidanceSkip(hwnd);
    logMove(L"move succeeded", 1, ERROR_SUCCESS);
    return true;
}

void AvoidMouseAndUpdateAnimation(HWND hwnd) {
    // Keep the cursor, window and work area in the same coordinate space.
    auto oldDpiContext = SetThreadDpiAwarenessContext(
        DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bool moved = TryAvoidMouse(hwnd);
    if (oldDpiContext) {
        SetThreadDpiAwarenessContext(oldDpiContext);
    }
    if (moved) {
        UpdateToastStyleSafe(hwnd);
    }
}

void ApplySettingsToWindow(HWND hwnd) {
    // Return to the configured starting corner and clear the shared escape
    // history. During unload, AdjustCoreWindowPos uses the Windows defaults.
    RemovePropW(hwnd, kAvoidanceCornerProp);
    RECT rc{};
    if (GetWindowRect(hwnd, &rc)) {
        int x = rc.left;
        int y = rc.top;
        int cx = rc.right - rc.left;
        int cy = rc.bottom - rc.top;
        AdjustCoreWindowPos(hwnd, &x, &y, &cx, &cy);
        SetWindowPos_Original(hwnd, nullptr, x, y, cx, cy,
                              SWP_NOZORDER | SWP_NOACTIVATE);
    }
    UpdateToastStyleSafe(hwnd);
}

enum class WindowAction : WPARAM {
    avoidMouse,
    applySettings,
};

UINT g_windowActionMessage;

void HandleWindowAction(HWND hwnd, WindowAction action) {
    switch (action) {
        case WindowAction::avoidMouse:
            AvoidMouseAndUpdateAnimation(hwnd);
            break;
        case WindowAction::applySettings:
            ApplySettingsToWindow(hwnd);
            break;
    }
}

LRESULT CALLBACK WindowActionHook(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION) {
        const auto* message = reinterpret_cast<const CWPSTRUCT*>(lParam);
        if (message->message == g_windowActionMessage) {
            HandleWindowAction(message->hwnd,
                               static_cast<WindowAction>(message->wParam));
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

void RunWindowAction(HWND hwnd, WindowAction action) {
    DWORD processId = 0;
    DWORD threadId = GetWindowThreadProcessId(hwnd, &processId);
    if (!threadId || processId != GetCurrentProcessId()) {
        if (action == WindowAction::avoidMouse) {
            LogAvoidanceSkip(hwnd, L"dispatch target unavailable or in another process");
        }
        return;
    }
    if (threadId == GetCurrentThreadId()) {
        HandleWindowAction(hwnd, action);
        return;
    }

    // The hook handles the registered message on the owning UI thread.
    // Synchronous delivery keeps the move and style update in the same callback
    // and leaves no work queued after settings changes or unload.
    HHOOK hook =
        SetWindowsHookExW(WH_CALLWNDPROC, WindowActionHook, nullptr, threadId);
    if (!hook) {
        if (action == WindowAction::avoidMouse) {
            LogAvoidanceSkip(hwnd, L"dispatch hook registration failed");
        } else {
            Wh_Log(L"Failed to dispatch window action for %p", hwnd);
        }
        return;
    }
    SendMessageW(hwnd, g_windowActionMessage, static_cast<WPARAM>(action), 0);
    UnhookWindowsHookEx(hook);
}

struct MouseWindowEvent {
    HWND hwnd;
    DWORD type;
};

thread_local std::vector<MouseWindowEvent> g_mouseWindowEvents;

void CALLBACK MouseWindowEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd,
                                  LONG objectId, LONG childId, DWORD, DWORD) {
    if (hwnd && objectId == OBJID_WINDOW && childId == CHILDID_SELF) {
        g_mouseWindowEvents.push_back({hwnd, event});
    }
}

PCWSTR MouseWindowEventName(DWORD type) {
    switch (type) {
        case EVENT_OBJECT_SHOW:
            return L"show";
        case EVENT_OBJECT_HIDE:
            return L"hide";
        case EVENT_OBJECT_DESTROY:
            return L"destroy";
        case EVENT_OBJECT_NAMECHANGE:
            return L"title change";
    }
    return L"unknown";
}

DWORD WINAPI MouseMonitorThread(void* stopEventParam) {
    HANDLE stopEvent = static_cast<HANDLE>(stopEventParam);
    const int configuredIntervalMs = Wh_GetIntSetting(L"mousePollIntervalMs");
    const DWORD pollIntervalMs = configuredIntervalMs > 0
                                     ? static_cast<DWORD>(configuredIntervalMs)
                                     : kDefaultMousePollIntervalMs;

    const DWORD processId = GetCurrentProcessId();
    const DWORD threadId = GetCurrentThreadId();
    Wh_Log(L"Mouse monitoring started process=ShellExperienceHost.exe pid=%lu "
           L"thread=%lu poll=%lu ms",
           processId, threadId, pollIntervalMs);
    auto logEnd = [&](PCWSTR reason, size_t monitored) {
        Wh_Log(L"Mouse monitoring ended process=ShellExperienceHost.exe pid=%lu "
               L"thread=%lu reason=%s monitored=%zu",
               processId, threadId, reason, monitored);
    };

    HWINEVENTHOOK visibilityHook = SetWinEventHook(
        EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, nullptr, MouseWindowEventProc,
        processId, 0, WINEVENT_OUTOFCONTEXT);
    if (!visibilityHook) {
        const DWORD error = GetLastError();
        Wh_Log(L"Mouse monitoring visibility event hook failed error=%lu", error);
        logEnd(L"visibility event hook registration failed", 0);
        return 0;
    }
    Wh_Log(L"Mouse monitoring visibility event hook registered hook=%p",
           visibilityHook);
    HWINEVENTHOOK nameHook = SetWinEventHook(
        EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, nullptr,
        MouseWindowEventProc, processId, 0, WINEVENT_OUTOFCONTEXT);
    if (!nameHook) {
        const DWORD error = GetLastError();
        Wh_Log(L"Mouse monitoring title change event hook failed error=%lu", error);
        UnhookWinEvent(visibilityHook);
        logEnd(L"title change event hook registration failed", 0);
        return 0;
    }
    Wh_Log(L"Mouse monitoring title change event hook registered hook=%p",
           nameHook);

    // Retain candidates even if their title or visibility excludes them from
    // polling, so a later destroy can be identified after the HWND is gone.
    std::unordered_set<HWND> candidates;
    std::unordered_set<HWND> visibleTargets;
    for (HWND hwnd : GetCoreWindows(&candidates)) {
        const bool visible = IsWindowVisible(hwnd);
        if (visible) {
            visibleTargets.insert(hwnd);
        }
        Wh_Log(L"Notification initial enumeration hwnd=%p %s monitored=%zu",
               hwnd, visible ? L"detected (visible target title)"
                             : L"ignored (hidden target title)",
               visibleTargets.size());
    }
    Wh_Log(L"Mouse monitoring initial enumeration finished candidates=%zu monitored=%zu",
           candidates.size(), visibleTargets.size());

    ULONGLONG nextPoll = 0;
    bool loggedIdleWait = false;
    PCWSTR endReason = L"mod disabling";
    auto getWaitEndReason = [](PCWSTR waitName, DWORD result) -> PCWSTR {
        if (result == WAIT_OBJECT_0) {
            return g_unloading ? L"mod disabling" : L"configuration changed";
        }
        const DWORD error = result == WAIT_FAILED ? GetLastError() : 0;
        Wh_Log(L"Mouse monitoring %s wait ended result=%lu error=%lu",
               waitName, result, error);
        return L"wait failed";
    };
    std::vector<MouseWindowEvent> events;
    while (!g_unloading) {
        DWORD stopResult = WaitForSingleObject(stopEvent, 0);
        if (stopResult != WAIT_TIMEOUT) {
            endReason = getWaitEndReason(L"stop event", stopResult);
            break;
        }
        // Check the first visible target immediately and preserve the deadline
        // across events while any targets remain visible.
        if (visibleTargets.empty()) {
            nextPoll = 0;
        }

        // Window queries and actions can deliver more events on this thread.
        // Process a snapshot so callbacks can append safely.
        events.swap(g_mouseWindowEvents);
        for (const auto& [hwnd, type] : events) {
            const bool canAdd = type != EVENT_OBJECT_HIDE &&
                                type != EVENT_OBJECT_DESTROY;
            const bool visible = canAdd && IsWindowVisible(hwnd);
            const bool known = candidates.contains(hwnd);
            const bool candidate = (!canAdd && known) ||
                                   (GetAncestor(hwnd, GA_ROOT) == hwnd &&
                                    IsNotificationCoreWindow(hwnd));
            if (!candidate && !known) {
                continue;
            }
            if (type == EVENT_OBJECT_DESTROY) {
                candidates.erase(hwnd);
            } else {
                candidates.insert(hwnd);
            }

            bool shouldMonitor = false;
            PCWSTR reason;
            if (!canAdd || !visible) {
                reason = type == EVENT_OBJECT_DESTROY ? L"window destroyed"
                                                       : L"window hidden";
            } else if (!candidate) {
                reason = L"no longer a top-level notification candidate";
            } else {
                const auto title = MatchNotificationTitle(hwnd);
                shouldMonitor = title == NotificationTitle::target;
                reason = NotificationTitleReason(title);
            }

            PCWSTR decision = L"ignored";
            if (shouldMonitor) {
                if (visibleTargets.insert(hwnd).second) {
                    loggedIdleWait = false;
                    decision = L"detected";
                } else {
                    decision = L"kept";
                }
            } else if (visibleTargets.erase(hwnd)) {
                ForgetAvoidanceSkip(hwnd);
                decision = L"removed";
                if (visibleTargets.empty()) {
                    // The next event in this batch may show a new notification.
                    nextPoll = 0;
                }
            }
            Wh_Log(L"Notification event=%s hwnd=%p %s (%s) monitored=%zu",
                   MouseWindowEventName(type), hwnd, decision, reason,
                   visibleTargets.size());
        }
        events.clear();

        if (!visibleTargets.empty() && GetTickCount64() >= nextPoll) {
            for (auto it = visibleTargets.begin(); it != visibleTargets.end();) {
                if (WaitForSingleObject(stopEvent, 0) == WAIT_OBJECT_0) {
                    break;
                }
                if (IsWindowVisible(*it)) {
                    RunWindowAction(*it, WindowAction::avoidMouse);
                    ++it;
                } else {
                    HWND hwnd = *it;
                    it = visibleTargets.erase(it);
                    ForgetAvoidanceSkip(hwnd);
                    Wh_Log(L"Notification event=poll hwnd=%p removed (window hidden) "
                           L"monitored=%zu",
                           hwnd, visibleTargets.size());
                }
            }
            nextPoll = GetTickCount64() + pollIntervalMs;
        }

        if (!g_mouseWindowEvents.empty()) {
            continue;
        }

        DWORD timeout = INFINITE;
        if (!visibleTargets.empty()) {
            const ULONGLONG now = GetTickCount64();
            timeout = now < nextPoll ? static_cast<DWORD>(nextPoll - now) : 0;
        } else if (!loggedIdleWait) {
            Wh_Log(L"Mouse monitoring monitored=0, entering indefinite wait");
            loggedIdleWait = true;
        }
        DWORD result = MsgWaitForMultipleObjectsEx(
            1, &stopEvent, timeout, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (result == WAIT_OBJECT_0 + 1) {
            MSG msg{};
            if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {
                    endReason = L"WM_QUIT";
                    break;
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        } else if (result != WAIT_TIMEOUT) {
            endReason = getWaitEndReason(L"message", result);
            break;
        }
    }

    UnhookWinEvent(nameHook);
    UnhookWinEvent(visibilityHook);
    {
        std::lock_guard<std::mutex> lock(g_avoidanceLogMutex);
        g_avoidanceSkips.clear();
    }
    logEnd(endReason, visibleTargets.size());
    return 0;
}

void StartMouseMonitor() {
    if (g_mouseThread || g_unloading || !IsCornerPlacement(GetSettings())) {
        return;
    }
    g_mouseStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_mouseStopEvent) {
        Wh_Log(L"Mouse avoidance: failed to create stop event");
        return;
    }
    g_mouseThread =
        CreateThread(nullptr, 0, MouseMonitorThread, g_mouseStopEvent, 0, nullptr);
    if (!g_mouseThread) {
        Wh_Log(L"Mouse avoidance: failed to create monitoring thread");
        CloseHandle(g_mouseStopEvent);
        g_mouseStopEvent = nullptr;
    }
}

void StopMouseMonitor() {
    if (g_mouseThread) {
        SetEvent(g_mouseStopEvent);
        // The monitor may already be sending a message to this thread.
        while (MsgWaitForMultipleObjects(1, &g_mouseThread, FALSE, INFINITE,
                                         QS_SENDMESSAGE) == WAIT_OBJECT_0 + 1) {
            MSG msg{};
            PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
        }
        CloseHandle(g_mouseThread);
        g_mouseThread = nullptr;
    }
    if (g_mouseStopEvent) {
        CloseHandle(g_mouseStopEvent);
        g_mouseStopEvent = nullptr;
    }
}

void ApplySettings() {
    for (HWND hCoreWnd : GetCoreWindows()) {
        Wh_Log(L"Applying settings to notification hwnd=%p", hCoreWnd);
        RunWindowAction(hCoreWnd, WindowAction::applySettings);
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

void LoadSettings() {
    Settings settings{};
    settings.monitor = Wh_GetIntSetting(L"monitor");
    PCWSTR monitorName = Wh_GetStringSetting(L"monitorInterfaceName");
    settings.monitorInterfaceName = monitorName ? monitorName : L"";
    Wh_FreeStringSetting(monitorName);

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
        std::max<int>(0, Wh_GetIntSetting(L"mouseAvoidanceDistance"));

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

    std::lock_guard<std::mutex> lock(g_settingsMutex);
    g_settings = settings;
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

    if (g_target == Target::ShellExperienceHost) {
        ShellExperienceHost::g_windowActionMessage = RegisterWindowMessageW(
            L"Windhawk.notifications-placement-fork.WindowAction");
        if (!ShellExperienceHost::g_windowActionMessage) {
            Wh_Log(L"Failed to register notification window action message");
            return FALSE;
        }
    }

    WindhawkUtils::SetFunctionHook(SetWindowPos, SetWindowPos_Hook,
                                   &SetWindowPos_Original);

    if (g_target == Target::ShellExperienceHost) {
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
        ShellExperienceHost::ApplySettings();
        ShellExperienceHost::StartMouseMonitor();
    }
}

void Wh_ModBeforeUninit() {
    Wh_Log(L">");

    g_unloading = true;

    if (g_target == Target::ShellExperienceHost) {
        ShellExperienceHost::StopMouseMonitor();
        ShellExperienceHost::ApplySettings();
    }
}

void Wh_ModUninit() {
    Wh_Log(L">");
}

void Wh_ModSettingsChanged() {
    Wh_Log(L">");

    if (g_target == Target::ShellExperienceHost) {
        ShellExperienceHost::StopMouseMonitor();
    }
    LoadSettings();

    if (g_target == Target::ShellExperienceHost) {
        ShellExperienceHost::ApplySettings();
        ShellExperienceHost::StartMouseMonitor();
    }
}
