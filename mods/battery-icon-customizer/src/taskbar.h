////////////////////////////////////////////////////////////////////////////////
// Taskbar plumbing

std::atomic<bool> g_systemTrayModuleHooked;

using FrameworkElementLoadedEventRevoker = winrt::impl::event_revoker<
    IFrameworkElement,
    &winrt::impl::abi<IFrameworkElement>::type::remove_Loaded>;

[[clang::no_destroy]] std::optional<
    std::list<FrameworkElementLoadedEventRevoker>> g_autoRevokerList{
    std::in_place};

HWND FindCurrentProcessTaskbarWnd() {
    HWND hTaskbarWnd = nullptr;

    EnumWindows(
        [](HWND hWnd, LPARAM lParam) -> BOOL {
            DWORD dwProcessId;
            WCHAR className[32];
            if (GetWindowThreadProcessId(hWnd, &dwProcessId) &&
                dwProcessId == GetCurrentProcessId() &&
                GetClassName(hWnd, className, ARRAYSIZE(className)) &&
                _wcsicmp(className, L"Shell_TrayWnd") == 0) {
                *reinterpret_cast<HWND*>(lParam) = hWnd;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&hTaskbarWnd));

    return hTaskbarWnd;
}

void* g_CTaskBand_ITaskListWndSite_vftable;

using CTaskBand_GetTaskbarHost_t = void*(WINAPI*)(void* pThis, void** result);
CTaskBand_GetTaskbarHost_t CTaskBand_GetTaskbarHost_Original;

void* TaskbarHost_FrameHeight_Original;

using std__Ref_count_base__Decref_t = void(WINAPI*)(void* pThis);
std__Ref_count_base__Decref_t std__Ref_count_base__Decref_Original;

XamlRoot GetTaskbarXamlRoot(HWND hTaskbarWnd) {
    HWND hTaskSwWnd = (HWND)GetProp(hTaskbarWnd, L"TaskbandHWND");
    if (!hTaskSwWnd) {
        return nullptr;
    }

    void* taskBand = (void*)GetWindowLongPtr(hTaskSwWnd, 0);
    void* taskBandForTaskListWndSite = taskBand;
    for (int i = 0; *(void**)taskBandForTaskListWndSite !=
                    g_CTaskBand_ITaskListWndSite_vftable;
         i++) {
        if (i == 20) {
            return nullptr;
        }

        taskBandForTaskListWndSite = (void**)taskBandForTaskListWndSite + 1;
    }

    void* taskbarHostSharedPtr[2]{};
    CTaskBand_GetTaskbarHost_Original(taskBandForTaskListWndSite,
                                      taskbarHostSharedPtr);
    if (!taskbarHostSharedPtr[0] && !taskbarHostSharedPtr[1]) {
        return nullptr;
    }

    size_t taskbarElementIUnknownOffset = 0x10;

#if defined(_M_X64)
    {
        // 48:83EC 28 | sub rsp,28
        // 48:83C1 48 | add rcx,48
        const BYTE* b = (const BYTE*)TaskbarHost_FrameHeight_Original;
        if (b[0] == 0x48 && b[1] == 0x83 && b[2] == 0xEC && b[4] == 0x48 &&
            b[5] == 0x83 && b[6] == 0xC1 && b[7] <= 0x7F) {
            taskbarElementIUnknownOffset = b[7];
        } else {
            Wh_Log(L"Unsupported TaskbarHost::FrameHeight");
        }
    }
#elif defined(_M_ARM64)
    {
        // 7f2303d5 pacibsp
        // fd7bbfa9 stp     fp, lr, [sp, #-0x10]!
        // fd030091 mov     fp, sp
        // 080c41f8 ldr     x8, [x0, #0x10]!
        const DWORD* p = (const DWORD*)TaskbarHost_FrameHeight_Original;
        if (p[0] == 0xD503237F && (p[1] & 0xFFC07FFF) == 0xA9807BFD &&
            p[2] == 0x910003FD && (p[3] & 0xFFF00FE0) == 0xF8400C00) {
            taskbarElementIUnknownOffset = (p[3] >> 12) & 0xFF;
        } else {
            Wh_Log(L"Unsupported TaskbarHost::FrameHeight");
        }
    }
#else
#error "Unsupported architecture"
#endif

    auto* taskbarElementIUnknown =
        *(IUnknown**)((BYTE*)taskbarHostSharedPtr[0] +
                      taskbarElementIUnknownOffset);

    FrameworkElement taskbarElement = nullptr;
    taskbarElementIUnknown->QueryInterface(winrt::guid_of<FrameworkElement>(),
                                           winrt::put_abi(taskbarElement));

    auto result = taskbarElement ? taskbarElement.XamlRoot() : nullptr;

    std__Ref_count_base__Decref_Original(taskbarHostSharedPtr[1]);

    return result;
}

using RunFromWindowThreadProc_t = void(WINAPI*)(void* parameter);

bool RunFromWindowThread(HWND hWnd,
                         RunFromWindowThreadProc_t proc,
                         void* procParam) {
    static const UINT runFromWindowThreadRegisteredMsg =
        RegisterWindowMessage(L"Windhawk_RunFromWindowThread_" WH_MOD_ID);

    struct RUN_FROM_WINDOW_THREAD_PARAM {
        RunFromWindowThreadProc_t proc;
        void* procParam;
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

// Runs on the taskbar thread.
void ApplySettingsFromTaskbarThread(HWND hTaskbarWnd, bool reloadSettings) {
    if (g_autoRevokerList) {
        g_autoRevokerList->clear();
    }

    if (!g_batteryIcons) {
        return;
    }

    if (reloadSettings) {
        LoadSettings();
    }

    for (auto& icon : *g_batteryIcons) {
        if (g_unloading) {
            DetachBatteryIcon(icon);
        } else {
            if (reloadSettings && !icon.dead) {
                // Restart looping animations with the new settings.
                StopLoop(icon);
            }
            UpdateBatteryIcon(icon);
            if (reloadSettings && !icon.dead && g_settings.animationPreview) {
                if (auto glyphGrid = icon.glyphGrid.get()) {
                    try {
                        PlayChargerAnimation(icon, glyphGrid, true, true);
                    } catch (winrt::hresult_error const& e) {
                        Wh_Log(L"Preview failed: %08X", (unsigned)e.code());
                    }
                }
            }
        }
    }
    std::erase_if(*g_batteryIcons, [](const BatteryIcon& icon) { return icon.dead; });

    if (g_unloading) {
        g_batteryIcons.reset();  // Runs ~list() on the taskbar thread.
        g_autoRevokerList.reset();
        return;
    }

    auto xamlRoot = GetTaskbarXamlRoot(hTaskbarWnd);
    if (!xamlRoot) {
        Wh_Log(L"Getting XamlRoot failed");
        return;
    }

    FrameworkElement rootElement = xamlRoot.Content().try_as<FrameworkElement>();
    if (!rootElement) {
        Wh_Log(L"XAML root content unavailable");
        return;
    }

    // Windows 11 26H2 (build 26300) no longer has SystemTrayFrameGrid as a
    // direct child of SystemTrayFrame. Search descendants instead of assuming
    // the old two-level path, and fall back to scanning the whole XAML root.
    FrameworkElement frameGrid = nullptr;
    FrameworkElement frame =
        FindDescendantByClassName(rootElement, L"SystemTray.SystemTrayFrame", 20);
    if (frame) {
        frameGrid = FindDescendantByName(frame, L"SystemTrayFrameGrid", 20);
    }
    if (!frameGrid) {
        frameGrid = FindDescendantByName(rootElement, L"SystemTrayFrameGrid", 20);
    }
    if (!frameGrid) {
        Wh_Log(L"SystemTrayFrameGrid not found; scanning XAML root children");
        int childCount = Media::VisualTreeHelper::GetChildrenCount(rootElement);
        for (int i = 0; i < childCount && i < 8; i++) {
            auto child = Media::VisualTreeHelper::GetChild(rootElement, i)
                             .try_as<FrameworkElement>();
            if (child) {
                Wh_Log(L"root child %d: %s", i, child.Name().c_str());
            }
        }
        ApplyToTrayFrame(rootElement);
        return;
    }
    ApplyToTrayFrame(frameGrid);
}

void ApplySettings(bool reloadSettings) {
    HWND hTaskbarWnd = FindCurrentProcessTaskbarWnd();
    if (!hTaskbarWnd) {
        Wh_Log(L"No taskbar found");
        return;
    }

    struct Param {
        HWND hTaskbarWnd;
        bool reloadSettings;
    } param{hTaskbarWnd, reloadSettings};

    RunFromWindowThread(
        hTaskbarWnd,
        [](void* pParam) {
            auto& param = *(Param*)pParam;
            try {
                ApplySettingsFromTaskbarThread(param.hTaskbarWnd,
                                               param.reloadSettings);
            } catch (winrt::hresult_error const& e) {
                Wh_Log(L"Apply failed: %08X %s", (unsigned)e.code(),
                       e.message().c_str());
            }
        },
        &param);
}

