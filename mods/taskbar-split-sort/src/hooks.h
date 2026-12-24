////////////////////////////////////////////////////////////////////////////////
// Hooks

namespace {

bool HookTaskbarSymbols(HMODULE module) {
    WindhawkUtils::SYMBOL_HOOK symbolHooks[] = {
        {
            {LR"(protected: virtual __int64 __cdecl CTaskBand::v_WndProc(struct HWND__ *,unsigned int,unsigned __int64,__int64))"},
            &CTaskBand_v_WndProc_Original,
            CTaskBand_v_WndProc_Hook,
        },
        {
            {LR"(protected: void __cdecl CTaskBand::_HandleItemResolved(struct RESOLVEDWINDOW *,struct ITaskListUI *,struct ITaskGroup *,struct ITaskItem *))"},
            &CTaskBand__HandleItemResolved_Original,
            CTaskBand__HandleItemResolved_Hook,
        },
        {
            {
                LR"(protected: void __cdecl CTaskBand::_UpdateItemIcon(struct ITaskGroup *,struct ITaskItem *,class std::vector<struct TaskbarIcon::IconMetrics,class std::allocator<struct TaskbarIcon::IconMetrics> > const *))",
                LR"(protected: void __cdecl CTaskBand::_UpdateItemIcon(struct ITaskGroup *,struct ITaskItem *,class std::vector<struct TaskbarIcon::Variant,class std::allocator<struct TaskbarIcon::Variant> > const *))",
                LR"(protected: void __cdecl CTaskBand::_UpdateItemIcon(struct ITaskGroup *,struct ITaskItem *))",
            },
            &CTaskBand__UpdateItemIcon_Original,
            CTaskBand__UpdateItemIcon_Hook,
        },
        {
            {LR"(public: virtual unsigned short const * __cdecl CTaskGroup::GetAppID(void))"},
            &CTaskGroup_GetAppID_Original,
            CTaskGroup_GetAppID_Hook,
        },
    };

    if (!HookSymbols(module, symbolHooks, ARRAYSIZE(symbolHooks))) {
        Wh_Log(L"HookSymbols(taskbar.dll) failed");
        DebugLog(L"HookSymbols(taskbar.dll) FAILED");
        return false;
    }

    bool ok = InstallCompareStringOrdinalHook();
    DebugLog(L"HookSymbols(taskbar.dll)=1 CompareStringOrdinal=%d", ok);
    return ok;
}

}  // namespace
