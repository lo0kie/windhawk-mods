////////////////////////////////////////////////////////////////////////////////
// Preamble

#include <windhawk_utils.h>

#include <initguid.h>

#include <propkey.h>
#include <propsys.h>
#include <shlobj.h>
#include <shlwapi.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

#undef GetCurrentTime

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Input.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Media.h>

using namespace winrt::Windows::UI::Xaml;

struct RESOLVEDWINDOW {
    HWND hButtonWnd;
    WCHAR szPathStr[MAX_PATH];
    WCHAR szAppIdStr[MAX_PATH];
    ITEMIDLIST* pAppItemIdList;
    HWND hThumbInsertBeforeWnd;
    HWND hThumbParentWnd;
    BOOL bSetPinnableAndLaunchable;
    BOOL bSetThumbFlag;
};

struct Settings {
    bool ungroupWindows = true;
    bool debugLog = false;
    std::unordered_set<std::wstring> excludedPrograms;
};

Settings g_settings;
std::atomic<DWORD> g_suffixCompareThreadId{0};
bool g_suffixCompareEnabled = false;
bool g_inUpdateItemIcon = false;

namespace {

void ToUpperInPlace(std::wstring& text) {
    for (wchar_t& ch : text) {
        if (ch >= L'a' && ch <= L'z') {
            ch -= L'a' - L'A';
        }
    }
}

std::wstring ToUpperCopy(PCWSTR text) {
    std::wstring result = text ? text : L"";
    ToUpperInPlace(result);
    return result;
}

void DebugLog(PCWSTR format, ...) {
    if (!g_settings.debugLog) {
        return;
    }

    WCHAR path[MAX_PATH];
    UINT dirLen = GetTempPathW(ARRAYSIZE(path), path);
    if (!dirLen || dirLen >= ARRAYSIZE(path)) {
        return;
    }
    wcscat_s(path, L"taskbar-split-sort.log");

    HANDLE hFile = CreateFileW(path, FILE_APPEND_DATA, FILE_SHARE_READ,
                               nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                               nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return;
    }

    WCHAR line[1024];
    va_list args;
    va_start(args, format);
    int len = _vsnwprintf_s(line, ARRAYSIZE(line), _TRUNCATE, format, args);
    va_end(args);
    if (len > 0 && len + 1 < static_cast<int>(ARRAYSIZE(line))) {
        line[len] = L'\n';
        DWORD written = 0;
        WriteFile(hFile, line, (len + 1) * sizeof(WCHAR), &written, nullptr);
    }
    CloseHandle(hFile);
}

}  // namespace
