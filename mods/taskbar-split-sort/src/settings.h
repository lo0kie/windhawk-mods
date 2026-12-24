////////////////////////////////////////////////////////////////////////////////
// Settings

namespace {

void LoadSettings() {
    g_settings = Settings{};
    g_settings.ungroupWindows = Wh_GetIntSetting(L"ungroupWindows") != 0;
    g_settings.debugLog = Wh_GetIntSetting(L"debugLog") != 0;

    for (int i = 0;; i++) {
        PCWSTR program = Wh_GetStringSetting(L"excludedPrograms[%d]", i);
        bool hasProgram = *program;
        if (hasProgram) {
            std::wstring entry = ToUpperCopy(program);
            if (entry != L"NONE") {
                g_settings.excludedPrograms.insert(std::move(entry));
            }
        }
        Wh_FreeStringSetting(program);
        if (!hasProgram) {
            break;
        }
    }
}

bool IsProgramExcluded(PCWSTR appIdUpper, PCWSTR processPathUpper) {
    if (g_settings.excludedPrograms.empty()) {
        return false;
    }

    if (g_settings.excludedPrograms.contains(appIdUpper)) {
        return true;
    }

    if (processPathUpper && *processPathUpper) {
        if (g_settings.excludedPrograms.contains(processPathUpper)) {
            return true;
        }
        PCWSTR fileName = wcsrchr(processPathUpper, L'\\');
        if (fileName && fileName[1] &&
            g_settings.excludedPrograms.contains(fileName + 1)) {
            return true;
        }
    }

    return false;
}

}  // namespace
