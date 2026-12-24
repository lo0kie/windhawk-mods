////////////////////////////////////////////////////////////////////////////////
// Battery state

// Glyphs of the "SysBatt Fluent Icons" font used by the new battery icon.
constexpr wchar_t kGlyphOutlineDischarging = L'\xF8D0';  // SysBatt outline, discharging
constexpr wchar_t kGlyphOutlineCharging = L'\xF8DB';     // SysBatt outline, charging
constexpr wchar_t kGlyphOutlinePluggedIn = L'\xF8E4';    // SysBatt outline, plugged in
constexpr wchar_t kGlyphOutlineSaver = L'\xF849';        // SysBatt outline, battery saver

// Classic glyphs from Segoe Fluent Icons (MobBattery0-10 and friends).
constexpr wchar_t kClassicBattery0 = L'\xEBA0';   // MobBattery0
constexpr wchar_t kClassicCharging0 = L'\xEBAB';  // MobBatteryCharging0
constexpr wchar_t kClassicSaver0 = L'\xEBB6';     // MobBatterySaver0

// Geometry of the glyphs, relative to the glyph box (advance x line height).
// Modern: 2560 x 2048 font units, classic: 2048 x 2048 font units.
constexpr double kModernAspect = 1.25;
constexpr double kModernInteriorLeft = 128.0 / 2560;
constexpr double kModernInteriorRight = 2304.0 / 2560;
constexpr double kClassicInteriorLeft = 128.0 / 2048;
constexpr double kClassicInteriorRight = 1664.0 / 2048;
constexpr double kInteriorTop = (2048.0 - 1536) / 2048;
constexpr double kInteriorBottom = (2048.0 - 512) / 2048;
// Region of the charging bolt / plug that sticks out of the top of the outline.
constexpr double kIndicatorLeft = 860.0 / 2560;
constexpr double kIndicatorRight = 1600.0 / 2560;
constexpr double kIndicatorBottom = (2048.0 - 880) / 2048;

enum class BatteryState { Unknown, Discharging, Charging, PluggedIn, Saver };

BatteryState StateFromOutlineGlyph(std::wstring_view text) {
    if (text.size() != 1) {
        return BatteryState::Unknown;
    }
    switch (text[0]) {
        case kGlyphOutlineDischarging:
            return BatteryState::Discharging;
        case kGlyphOutlineCharging:
            return BatteryState::Charging;
        case kGlyphOutlinePluggedIn:
            return BatteryState::PluggedIn;
        case kGlyphOutlineSaver:
            return BatteryState::Saver;
    }
    return BatteryState::Unknown;
}

// Fallback level (0-10) from the fill glyph, used if the percentage is unknown.
int LevelFromFillGlyph(std::wstring_view text) {
    if (text.size() != 1) {
        return 0;
    }
    wchar_t c = text[0];
    if (c >= L'\xF8D1' && c <= L'\xF8DA') {  // U+F8D1-F8DA discharging (1-10)
        return c - L'\xF8D0';
    }
    if (c >= L'\xF8DC' && c <= L'\xF8E3') {  // U+F8DC-F8E3 charging (3-10)
        return c - L'\xF8DC' + 3;
    }
    if (c >= L'\xF8E5' && c <= L'\xF8EC') {  // U+F8E5-F8EC plugged in (3-10)
        return c - L'\xF8E5' + 3;
    }
    if (c >= L'\xF84A' && c <= L'\xF851') {  // U+F84A-F851 saver (3-10)
        return c - L'\xF84A' + 3;
    }
    return 0;
}

int GetBatteryPercent() {
    SYSTEM_POWER_STATUS status;
    if (!GetSystemPowerStatus(&status) || status.BatteryLifePercent > 100) {
        return -1;
    }
    return status.BatteryLifePercent;
}

