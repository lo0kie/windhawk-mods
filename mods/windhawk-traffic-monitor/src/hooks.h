// ---------------------------------------------------------------------------
// Windhawk tool mod hooks
// ---------------------------------------------------------------------------

// WhTool_* callbacks are defined below.
BOOL WhTool_ModInit();
void WhTool_ModUninit();
void WhTool_ModSettingsChanged();

namespace {
bool g_isToolModProcessLauncher;
HANDLE g_toolModProcessMutex;

void WINAPI EntryPoint_Hook() {
    Wh_Log(L">");
    ExitThread(0);
}

}  // namespace
