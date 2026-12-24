////////////////////////////////////////////////////////////////////////////////
// Settings

enum class IconStyle { modern, classic, apple, text };
enum class TextChargingIcon { none, before, after };
enum class TextBackground { none, pill, outline };
enum class PlugAnimation { none, bounce, zoom, flash };
enum class UnplugAnimation { none, shake, drop, flash };
enum class ChargingAnimation { none, fillUp, breathing };
enum class LowAnimation { none, pulse, blink };
enum class ColorMode { windows, monochrome, custom };
enum class PercentPosition { none, right, left, inside };

struct ColorSpec {
    enum class Kind { Default, Text, Fill, Accent, Value };
    Kind kind = Kind::Default;
    winrt::Windows::UI::Color color{};
};

struct {
    IconStyle style;
    ColorMode colorMode;
    ColorSpec outline;
    ColorSpec normal;
    ColorSpec charging;
    ColorSpec pluggedIn;
    ColorSpec batterySaver;
    ColorSpec low;
    ColorSpec critical;
    ColorSpec chargingIndicator;
    int lowThreshold;
    int criticalThreshold;
    PercentPosition percentPosition;
    int percentFontSize;
    int insideFontSize;
    bool appleNumber;
    int appleFontSize;
    std::wstring appleFont;
    bool percentBold;
    bool percentSign;
    ColorSpec percentColor;
    int percentSpacing;
    int scale;
    int margin;
    int verticalOffset;
    int textFontSize;
    int textWeight;
    std::wstring textFont;
    bool textPercentSign;
    TextChargingIcon textChargingIcon;
    TextBackground textBackground;
    bool textMonochrome;
    PlugAnimation plugAnimation;
    UnplugAnimation unplugAnimation;
    ChargingAnimation chargingAnimation;
    LowAnimation lowAnimation;
    double animationSpeed;  // multiplier for animation durations
    bool animationPreview;
} g_settings;

std::atomic<bool> g_unloading;

std::wstring TrimLower(PCWSTR s) {
    std::wstring v = s ? s : L"";
    auto notSpace = [](wchar_t c) { return !iswspace(c); };
    v.erase(v.begin(), std::find_if(v.begin(), v.end(), notSpace));
    v.erase(std::find_if(v.rbegin(), v.rend(), notSpace).base(), v.end());
    std::transform(v.begin(), v.end(), v.begin(), towlower);
    return v;
}

bool ParseHexColor(std::wstring_view s, winrt::Windows::UI::Color& out) {
    if (s.size() < 2 || s[0] != L'#') {
        return false;
    }
    s.remove_prefix(1);

    uint8_t d[8];
    if (s.size() > 8) {
        return false;
    }
    for (size_t i = 0; i < s.size(); i++) {
        wchar_t c = s[i];
        if (c >= L'0' && c <= L'9') {
            d[i] = (uint8_t)(c - L'0');
        } else if (c >= L'a' && c <= L'f') {
            d[i] = (uint8_t)(c - L'a' + 10);
        } else {
            return false;
        }
    }

    uint8_t a = 255, r, g, b;
    switch (s.size()) {
        case 3:
            r = d[0] * 17, g = d[1] * 17, b = d[2] * 17;
            break;
        case 4:
            a = d[0] * 17, r = d[1] * 17, g = d[2] * 17, b = d[3] * 17;
            break;
        case 6:
            r = d[0] * 16 + d[1], g = d[2] * 16 + d[3], b = d[4] * 16 + d[5];
            break;
        case 8:
            a = d[0] * 16 + d[1], r = d[2] * 16 + d[3];
            g = d[4] * 16 + d[5], b = d[6] * 16 + d[7];
            break;
        default:
            return false;
    }

    out = winrt::Windows::UI::Color{a, r, g, b};
    return true;
}

ColorSpec ParseColorSpec(PCWSTR raw, PCWSTR settingName) {
    struct NamedColor {
        PCWSTR name;
        uint32_t argb;
    };
    static const NamedColor kNamedColors[] = {
        {L"white", 0xFFFFFFFF},  {L"black", 0xFF000000},
        {L"gray", 0xFF9E9E9E},
        {L"red", 0xFFFF4545},    {L"orange", 0xFFFF9F1A},
        {L"yellow", 0xFFFFD60A}, {L"green", 0xFF4CD964},
        {L"blue", 0xFF3B9CFF},
        {L"cyan", 0xFF32D7E6},   {L"purple", 0xFFB38CFF},
        {L"pink", 0xFFFF6FAE},
    };

    ColorSpec spec;
    std::wstring v = TrimLower(raw);

    if (v.empty() || v == L"default" || v == L"auto") {
        return spec;
    }

    if (v == L"text") {
        spec.kind = ColorSpec::Kind::Text;
        return spec;
    }

    if (v == L"fill") {
        spec.kind = ColorSpec::Kind::Fill;
        return spec;
    }

    if (v == L"accent") {
        spec.kind = ColorSpec::Kind::Accent;
        return spec;
    }

    for (const auto& named : kNamedColors) {
        if (v == named.name) {
            spec.kind = ColorSpec::Kind::Value;
            spec.color = winrt::Windows::UI::Color{
                (uint8_t)(named.argb >> 24), (uint8_t)(named.argb >> 16),
                (uint8_t)(named.argb >> 8), (uint8_t)named.argb};
            return spec;
        }
    }

    if (ParseHexColor(v, spec.color)) {
        spec.kind = ColorSpec::Kind::Value;
        return spec;
    }

    Wh_Log(L"Invalid color for %s: %s", settingName, raw);
    return spec;
}

// Reads a color dropdown. "custom" means: use the matching entry of the
// "Exact colors" section (customColors.<key>).
[[maybe_unused]] ColorSpec GetColorSetting(PCWSTR name, PCWSTR customKey) {
    auto value = WindhawkUtils::StringSetting::make(name);
    ColorSpec spec;
    if (TrimLower(value.get()) == L"custom") {
        std::wstring customName = std::wstring(L"customColors.") + customKey;
        auto customValue =
            WindhawkUtils::StringSetting::make(customName.c_str());
        spec = ParseColorSpec(customValue.get(), customName.c_str());
    } else {
        spec = ParseColorSpec(value.get(), name);
    }
    return spec;
}

// Ready-made looks from the "Quick look" dropdown. They override the style,
// color mode and percentage options; size and spacing still apply.
void ApplyPreset(PCWSTR preset) {
    auto& s = g_settings;
    auto set = [&](IconStyle style, ColorMode mode, PercentPosition position) {
        s.style = style;
        s.colorMode = mode;
        s.percentPosition = position;
        s.percentColor = ColorSpec{};
        s.appleNumber = true;
    };

    if (wcscmp(preset, L"windows") == 0) {
        set(IconStyle::modern, ColorMode::windows, PercentPosition::none);
    } else if (wcscmp(preset, L"windowsPercent") == 0) {
        set(IconStyle::modern, ColorMode::windows, PercentPosition::right);
    } else if (wcscmp(preset, L"apple") == 0) {
        set(IconStyle::apple, ColorMode::windows, PercentPosition::none);
    } else if (wcscmp(preset, L"appleMono") == 0) {
        set(IconStyle::apple, ColorMode::monochrome, PercentPosition::none);
    } else if (wcscmp(preset, L"classic") == 0) {
        set(IconStyle::classic, ColorMode::windows, PercentPosition::none);
    } else if (wcscmp(preset, L"classicPercent") == 0) {
        set(IconStyle::classic, ColorMode::windows, PercentPosition::right);
    } else if (wcscmp(preset, L"minimal") == 0) {
        set(IconStyle::modern, ColorMode::monochrome, PercentPosition::inside);
    } else if (wcscmp(preset, L"text") == 0) {
        set(IconStyle::text, ColorMode::windows, PercentPosition::none);
    } else if (wcscmp(preset, L"textPill") == 0) {
        set(IconStyle::text, ColorMode::windows, PercentPosition::none);
        s.textBackground = TextBackground::pill;
    }
}

void LoadSettings() {
    // Style and colors come only from the selected preset.
    g_settings.style = IconStyle::modern;
    g_settings.colorMode = ColorMode::windows;
    g_settings.outline = ColorSpec{};
    g_settings.normal = ColorSpec{};
    g_settings.charging = ColorSpec{};
    g_settings.pluggedIn = ColorSpec{};
    g_settings.batterySaver = ColorSpec{};
    g_settings.low = ColorSpec{};
    g_settings.critical = ColorSpec{};
    g_settings.chargingIndicator = ColorSpec{};
    g_settings.lowThreshold = 20;
    g_settings.criticalThreshold = 10;

    auto position = WindhawkUtils::StringSetting::make(L"percentage.position");
    g_settings.percentPosition = PercentPosition::none;
    if (wcscmp(position, L"right") == 0) {
        g_settings.percentPosition = PercentPosition::right;
    } else if (wcscmp(position, L"left") == 0) {
        g_settings.percentPosition = PercentPosition::left;
    } else if (wcscmp(position, L"inside") == 0) {
        g_settings.percentPosition = PercentPosition::inside;
    }

    g_settings.percentFontSize =
        std::clamp(Wh_GetIntSetting(L"percentage.fontSize"), 4, 40);
    g_settings.insideFontSize =
        std::clamp(Wh_GetIntSetting(L"percentage.insideFontSize"), 4, 40);
    g_settings.appleNumber = Wh_GetIntSetting(L"percentage.appleNumber");
    g_settings.appleFontSize =
        std::clamp(Wh_GetIntSetting(L"percentage.appleFontSize"), 4, 40);
    {
        auto appleFont = WindhawkUtils::StringSetting::make(L"percentage.appleFont");
        PCWSTR appleFontName = appleFont;
        g_settings.appleFont = appleFontName ? appleFontName : L"";
    }
    g_settings.percentBold = Wh_GetIntSetting(L"percentage.bold");
    g_settings.percentSign = Wh_GetIntSetting(L"percentage.percentSign");
    g_settings.percentColor = ColorSpec{};
    g_settings.percentSpacing = Wh_GetIntSetting(L"percentage.spacing");

    g_settings.scale = std::clamp(Wh_GetIntSetting(L"size.scale"), 25, 400);
    g_settings.margin = Wh_GetIntSetting(L"size.margin");
    if (g_settings.margin == 0) {
        // 旧版左右间距分开设置，合并后取平均值以保留原有对齐。
        int oldLeft = Wh_GetIntSetting(L"size.marginLeft");
        int oldRight = Wh_GetIntSetting(L"size.marginRight");
        if (oldLeft || oldRight) {
            g_settings.margin = (oldLeft + oldRight) / 2;
        }
    }
    g_settings.verticalOffset = Wh_GetIntSetting(L"size.verticalOffset");

    int textFontSize = Wh_GetIntSetting(L"textOnly.fontSize");
    g_settings.textFontSize =
        textFontSize > 0 ? std::clamp(textFontSize, 4, 48) : 13;
    auto weight = WindhawkUtils::StringSetting::make(L"textOnly.weight");
    g_settings.textWeight = 600;
    if (wcscmp(weight, L"regular") == 0) {
        g_settings.textWeight = 400;
    } else if (wcscmp(weight, L"bold") == 0) {
        g_settings.textWeight = 700;
    }
    auto font = WindhawkUtils::StringSetting::make(L"textOnly.font");
    PCWSTR fontName = font;
    if (!fontName || !*fontName || wcscmp(fontName, L"default") == 0) {
        g_settings.textFont = L"Segoe UI Variable";
    } else if (wcscmp(fontName, L"custom") == 0) {
        // Legacy setting: "Custom" plus a separate font family text box.
        auto legacyFont = WindhawkUtils::StringSetting::make(L"textOnly.customFont");
        PCWSTR legacyName = legacyFont;
        g_settings.textFont = legacyName && *legacyName ? legacyName : L"Segoe UI Variable";
    } else if (wcscmp(fontName, L"segoe") == 0) {
        g_settings.textFont = L"Segoe UI";
    } else if (wcscmp(fontName, L"bahnschrift") == 0) {
        g_settings.textFont = L"Bahnschrift";
    } else if (wcscmp(fontName, L"cascadia") == 0) {
        g_settings.textFont = L"Cascadia Code";
    } else if (wcscmp(fontName, L"consolas") == 0) {
        g_settings.textFont = L"Consolas";
    } else {
        g_settings.textFont = fontName;
    }
    g_settings.textPercentSign = Wh_GetIntSetting(L"textOnly.percentSign");
    auto chargingIcon = WindhawkUtils::StringSetting::make(L"textOnly.chargingIcon");
    g_settings.textChargingIcon = TextChargingIcon::after;
    if (wcscmp(chargingIcon, L"before") == 0) {
        g_settings.textChargingIcon = TextChargingIcon::before;
    } else if (wcscmp(chargingIcon, L"none") == 0) {
        g_settings.textChargingIcon = TextChargingIcon::none;
    }
    auto background = WindhawkUtils::StringSetting::make(L"textOnly.background");
    g_settings.textBackground = TextBackground::none;
    if (wcscmp(background, L"pill") == 0) {
        g_settings.textBackground = TextBackground::pill;
    } else if (wcscmp(background, L"outline") == 0) {
        g_settings.textBackground = TextBackground::outline;
    }
    g_settings.textMonochrome = Wh_GetIntSetting(L"textOnly.monochrome") != 0;

    // Returns the index of the chosen option, or `fallback` if missing.
    auto readChoice = [](PCWSTR name, std::initializer_list<PCWSTR> options,
                         int fallback) {
        auto value = WindhawkUtils::StringSetting::make(name);
        int result = fallback;
        int index = 0;
        for (PCWSTR option : options) {
            if (wcscmp(value, option) == 0) {
                result = index;
                break;
            }
            index++;
        }
        return result;
    };
    g_settings.plugAnimation = (PlugAnimation)readChoice(
        L"animations.plugIn", {L"none", L"bounce", L"zoom", L"flash"}, 1);
    g_settings.unplugAnimation = (UnplugAnimation)readChoice(
        L"animations.unplug", {L"none", L"shake", L"drop", L"flash"}, 1);
    g_settings.chargingAnimation = (ChargingAnimation)readChoice(
        L"animations.whileCharging", {L"none", L"fillUp", L"breathing"}, 0);
    g_settings.lowAnimation = (LowAnimation)readChoice(
        L"animations.lowBattery", {L"none", L"pulse", L"blink"}, 1);
    int speed = readChoice(L"animations.speed",
                           {L"slow", L"normal", L"fast"}, 1);
    g_settings.animationSpeed = speed == 0 ? 1.6 : speed == 2 ? 0.6 : 1.0;
    g_settings.animationPreview = Wh_GetIntSetting(L"animations.preview");

    auto presetSetting = WindhawkUtils::StringSetting::make(L"preset");
    std::wstring effectivePreset =
        presetSetting.get() ? presetSetting.get() : L"windows";
    if (effectivePreset == L"custom") {
        // Migrate old configs: the former "custom" preset used the now removed
        // icon style setting, so map its value to the closest preset.
        auto legacyStyle = WindhawkUtils::StringSetting::make(L"style");
        PCWSTR legacy = legacyStyle.get();
        if (legacy && wcscmp(legacy, L"text") == 0) {
            effectivePreset = L"text";
        } else if (legacy && wcscmp(legacy, L"apple") == 0) {
            effectivePreset = L"apple";
        } else if (legacy && wcscmp(legacy, L"classic") == 0) {
            effectivePreset = L"classic";
        } else {
            effectivePreset = L"windows";
        }
    }
    ApplyPreset(effectivePreset.c_str());
}

