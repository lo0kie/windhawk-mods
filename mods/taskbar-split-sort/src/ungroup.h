////////////////////////////////////////////////////////////////////////////////
// Ungroup helpers and hooks

namespace {

constexpr size_t kAppIdSuffixLen = 13;

bool AddAppIdSuffix(WCHAR appId[MAX_PATH], WCHAR type, DWORD id) {
    size_t len = wcslen(appId);
    if (len + kAppIdSuffixLen >= MAX_PATH) {
        return false;
    }
    swprintf(appId + len, MAX_PATH - len, L"~Wh~%c%08X", type, id);
    return true;
}

PCWSTR FindAppIdSuffix(PCWSTR appId) {
    if (!appId) {
        return nullptr;
    }

    size_t len = wcslen(appId);
    if (len <= kAppIdSuffixLen || appId[len - 13] != L'~' ||
        appId[len - 12] != L'W' || appId[len - 11] != L'h' ||
        appId[len - 10] != L'~') {
        return nullptr;
    }

    for (size_t i = len - 8; i < len; i++) {
        wchar_t ch = appId[i];
        if ((ch < L'0' || ch > L'9') && (ch < L'A' || ch > L'F')) {
            return nullptr;
        }
    }

    return appId + len - kAppIdSuffixLen;
}

bool RemoveAppIdSuffix(WCHAR stripped[MAX_PATH], PCWSTR appId) {
    PCWSTR suffix = FindAppIdSuffix(appId);
    if (!suffix) {
        return false;
    }
    wcsncpy_s(stripped, MAX_PATH, appId, suffix - appId);
    return true;
}

struct SuffixCompareScope {
    DWORD prevThreadId;
    bool prevEnabled;

    SuffixCompareScope()
        : prevThreadId(g_suffixCompareThreadId.load()),
          prevEnabled(g_suffixCompareEnabled) {
        g_suffixCompareThreadId = GetCurrentThreadId();
        g_suffixCompareEnabled = true;
    }

    ~SuffixCompareScope() {
        g_suffixCompareThreadId = prevThreadId;
        g_suffixCompareEnabled = prevEnabled;
    }
};

using CompareStringOrdinal_t = decltype(&CompareStringOrdinal);
CompareStringOrdinal_t CompareStringOrdinal_Original;

int WINAPI CompareStringOrdinal_Hook(LPCWCH lpString1,
                                     int cchCount1,
                                     LPCWCH lpString2,
                                     int cchCount2,
                                     BOOL bIgnoreCase) {
    if (g_suffixCompareThreadId == GetCurrentThreadId() &&
        cchCount1 == -1 && cchCount2 == -1) {
        if (PCWSTR suffix1 = FindAppIdSuffix(lpString1)) {
            cchCount1 = static_cast<int>(suffix1 - lpString1);
        }
        if (PCWSTR suffix2 = FindAppIdSuffix(lpString2)) {
            cchCount2 = static_cast<int>(suffix2 - lpString2);
        }
    }

    return CompareStringOrdinal_Original(lpString1, cchCount1, lpString2,
                                         cchCount2, bIgnoreCase);
}

using CTaskBand_v_WndProc_t = LRESULT(WINAPI*)(void* pThis,
                                               HWND hWnd,
                                               UINT msg,
                                               WPARAM wParam,
                                               LPARAM lParam);
CTaskBand_v_WndProc_t CTaskBand_v_WndProc_Original;

LRESULT WINAPI CTaskBand_v_WndProc_Hook(void* pThis,
                                        HWND hWnd,
                                        UINT msg,
                                        WPARAM wParam,
                                        LPARAM lParam) {
    if (msg == 0x44A) {
        SuffixCompareScope scope;
        return CTaskBand_v_WndProc_Original(pThis, hWnd, msg, wParam, lParam);
    }

    return CTaskBand_v_WndProc_Original(pThis, hWnd, msg, wParam, lParam);
}

using CTaskBand__HandleItemResolved_t =
    void(WINAPI*)(PVOID pThis,
                  RESOLVEDWINDOW* resolvedWindow,
                  PVOID taskListUI,
                  PVOID taskGroup,
                  PVOID taskItem);
CTaskBand__HandleItemResolved_t CTaskBand__HandleItemResolved_Original;

void WINAPI CTaskBand__HandleItemResolved_Hook(PVOID pThis,
                                               RESOLVEDWINDOW* resolvedWindow,
                                               PVOID taskListUI,
                                               PVOID taskGroup,
                                               PVOID taskItem) {
    g_suffixCompareThreadId = 0;
    g_suffixCompareEnabled = false;

    if (g_settings.ungroupWindows && resolvedWindow &&
        resolvedWindow->hButtonWnd) {
        WCHAR processPath[MAX_PATH] = {};
        std::wstring processPathUpper;
        DWORD processId = 0;
        if (GetWindowThreadProcessId(resolvedWindow->hButtonWnd, &processId)) {
            HANDLE hProcess =
                OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
            if (hProcess) {
                DWORD size = ARRAYSIZE(processPath);
                if (QueryFullProcessImageNameW(hProcess, 0, processPath,
                                               &size)) {
                    processPathUpper = ToUpperCopy(processPath);
                }
                CloseHandle(hProcess);
            }
        }

        std::wstring appIdUpper = ToUpperCopy(resolvedWindow->szAppIdStr);
        DebugLog(L"Resolved hwnd=%p appId=%s path=%s",
                 resolvedWindow->hButtonWnd, resolvedWindow->szAppIdStr,
                 processPathUpper.c_str());
        if (!IsProgramExcluded(
                appIdUpper.c_str(),
                processPathUpper.empty() ? nullptr : processPathUpper.c_str())) {
            if (resolvedWindow->pAppItemIdList) {
                ILFree(resolvedWindow->pAppItemIdList);
                resolvedWindow->pAppItemIdList = nullptr;
            }
            DWORD windowId =
                static_cast<DWORD>(reinterpret_cast<UINT_PTR>(
                    resolvedWindow->hButtonWnd));
            if (AddAppIdSuffix(resolvedWindow->szAppIdStr, L'w', windowId)) {
                Wh_Log(L"Ungroup AppId: %s", resolvedWindow->szAppIdStr);
                DebugLog(L"Ungrouped AppId: %s", resolvedWindow->szAppIdStr);
            } else {
                DebugLog(L"AppId too long: %s", resolvedWindow->szAppIdStr);
            }
        } else {
            DebugLog(L"Excluded: %s", resolvedWindow->szAppIdStr);
        }
    }

    CTaskBand__HandleItemResolved_Original(pThis, resolvedWindow, taskListUI,
                                           taskGroup, taskItem);
}

using CTaskBand__UpdateItemIcon_t = void(WINAPI*)(PVOID pThis,
                                                  PVOID taskGroup,
                                                  PVOID taskItem,
                                                  PVOID iconVariants);
CTaskBand__UpdateItemIcon_t CTaskBand__UpdateItemIcon_Original;

void WINAPI CTaskBand__UpdateItemIcon_Hook(PVOID pThis,
                                           PVOID taskGroup,
                                           PVOID taskItem,
                                           PVOID iconVariants) {
    g_inUpdateItemIcon = true;
    {
        SuffixCompareScope scope;
        CTaskBand__UpdateItemIcon_Original(pThis, taskGroup, taskItem,
                                           iconVariants);
    }
    g_inUpdateItemIcon = false;
}

using CTaskGroup_GetAppID_t = PCWSTR(WINAPI*)(PVOID pThis);
CTaskGroup_GetAppID_t CTaskGroup_GetAppID_Original;

PCWSTR WINAPI CTaskGroup_GetAppID_Hook(PVOID pThis) {
    if (g_inUpdateItemIcon) {
        PCWSTR appId = CTaskGroup_GetAppID_Original(pThis);
        static thread_local WCHAR stripped[MAX_PATH];
        if (RemoveAppIdSuffix(stripped, appId)) {
            return stripped;
        }
        return appId;
    }

    return CTaskGroup_GetAppID_Original(pThis);
}

bool InstallCompareStringOrdinalHook() {
    HMODULE kernelBase = GetModuleHandleW(L"kernelbase.dll");
    if (!kernelBase) {
        Wh_Log(L"kernelbase.dll not found");
        return false;
    }

    auto ptr = reinterpret_cast<CompareStringOrdinal_t>(
        GetProcAddress(kernelBase, "CompareStringOrdinal"));
    if (!ptr) {
        Wh_Log(L"CompareStringOrdinal not found");
        return false;
    }

    return WindhawkUtils::SetFunctionHook(ptr, CompareStringOrdinal_Hook,
                                          &CompareStringOrdinal_Original);
}

}  // namespace
