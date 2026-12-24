////////////////////////////////////////////////////////////////////////////////
// Mod entry points

BOOL Wh_ModInit() {
    Wh_Log(L">");
    LoadSettings();
    DebugLog(L"=== ModInit v1.2.0 debugLog=%d ===", g_settings.debugLog);

    HMODULE taskbarModule =
        LoadLibraryEx(L"taskbar.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!taskbarModule) {
        Wh_Log(L"Couldn't load taskbar.dll");
        DebugLog(L"taskbar.dll load FAILED");
        return FALSE;
    }

    if (!HookTaskbarSymbols(taskbarModule)) {
        DebugLog(L"ModInit FAILED at taskbar symbols");
        return FALSE;
    }

    return TRUE;
}

void Wh_ModUninit() {
    Wh_Log(L">");
    DebugLog(L"=== ModUninit ===");
}

void Wh_ModSettingsChanged() {
    Wh_Log(L">");
    LoadSettings();
}
