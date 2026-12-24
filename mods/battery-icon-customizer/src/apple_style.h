////////////////////////////////////////////////////////////////////////////////
// Apple style

double Luminance(Color c) {
    return 0.2126 * c.R + 0.7152 * c.G + 0.0722 * c.B;
}

Color WithAlpha(Color c, uint8_t alpha) {
    return Color{(uint8_t)(c.A * alpha / 255), c.R, c.G, c.B};
}

Media::LinearGradientBrush MakeSplitBrush(Color left,
                                          Color right,
                                          double split,
                                          double absoluteWidth) {
    Media::LinearGradientBrush brush;
    if (absoluteWidth > 0) {
        brush.MappingMode(Media::BrushMappingMode::Absolute);
        brush.StartPoint({0, 0});
        brush.EndPoint({(float)absoluteWidth, 0});
    } else {
        brush.StartPoint({0, 0.5f});
        brush.EndPoint({1, 0.5f});
    }
    auto stops = brush.GradientStops();
    for (auto [color, offset] : {std::pair{left, 0.0}, std::pair{left, split},
                                 std::pair{right, split},
                                 std::pair{right, 1.0}}) {
        Media::GradientStop stop;
        stop.Color(color);
        stop.Offset(offset);
        stops.Append(stop);
    }
    return brush;
}

// Fill level of the Apple pill (0..1): the fill/track split and the matching
// clips of the two number layers.
void ApplyAppleLevel(BatteryIcon& icon, double level) {
    level = std::clamp(level, 0.0, 1.0);
    icon.appleBody.Background(MakeSplitBrush(icon.appleFill, icon.appleTrack,
                                             level, /*absoluteWidth=*/0));
    float width = (float)icon.appleWidth;
    float splitX = (float)(icon.appleWidth * level);
    for (bool overFill : {true, false}) {
        auto& tb = overFill ? icon.appleText : icon.appleTextTrack;
        Media::RectangleGeometry clip;
        clip.Rect(overFill ? winrt::Windows::Foundation::Rect{-50, -50,
                                                              splitX + 50, 200}
                           : winrt::Windows::Foundation::Rect{
                                 splitX, -50, width + 50 - splitX, 200});
        tb.Clip(clip);
    }
}

// Colors shared by the Apple and percentage-only styles.
struct StatusColors {
    Color text;  // taskbar text color
    Color fill;  // color for the current battery state
};

Color ResolveColorValue(const ColorSpec& spec, Color textColor, Color fallback) {
    switch (spec.kind) {
        case ColorSpec::Kind::Text:
            return textColor;
        case ColorSpec::Kind::Accent:
            return GetWindowsAccentColor(fallback);
        case ColorSpec::Kind::Value:
            return spec.color;
        default:
            return fallback;
    }
}

StatusColors GetStatusColors(FrameworkElement const& content,
                             BatteryState state,
                             int percent) {
    const auto& s = g_settings;

    // Taskbar text color: white on a dark taskbar, black on a light one.
    Color textColor = ColorFromArgb(0xFFFFFFFF);
    if (auto control = content.try_as<Controls::Control>()) {
        if (auto brush =
                control.Foreground().try_as<Media::SolidColorBrush>()) {
            textColor = brush.Color();
        }
    }
    bool darkTaskbar = Luminance(textColor) >= 128;

    // iOS system colors (dark / light variants).
    Color green = ColorFromArgb(darkTaskbar ? 0xFF30D158 : 0xFF34C759);
    Color yellow = ColorFromArgb(darkTaskbar ? 0xFFFFD60A : 0xFFFFCC00);
    Color red = ColorFromArgb(darkTaskbar ? 0xFFFF453A : 0xFFFF3B30);

    bool charging = state == BatteryState::Charging ||
                    state == BatteryState::PluggedIn;

    Color automatic = textColor;
    if (charging) {
        automatic = green;
    } else if (state == BatteryState::Saver) {
        automatic = yellow;
    } else if (percent >= 0 && percent <= s.lowThreshold) {
        automatic = red;
    }

    Color fillColor = automatic;
    if (s.colorMode == ColorMode::monochrome) {
        fillColor = textColor;
    } else if (s.colorMode == ColorMode::custom) {
        const ColorSpec* spec = &s.normal;
        if (state == BatteryState::Charging) {
            spec = &s.charging;
        } else if (state == BatteryState::PluggedIn) {
            spec = &s.pluggedIn;
        } else if (percent >= 0 &&
                   s.critical.kind != ColorSpec::Kind::Default &&
                   percent <= s.criticalThreshold) {
            spec = &s.critical;
        } else if (percent >= 0 && s.low.kind != ColorSpec::Kind::Default &&
                   percent <= s.lowThreshold) {
            spec = &s.low;
        } else if (state == BatteryState::Saver) {
            spec = &s.batterySaver;
        }
        fillColor = ResolveColorValue(*spec, textColor, automatic);
    }

    return StatusColors{textColor, fillColor};
}

// Dark text on a light background, light text on a dark one.
Color ContrastColor(Color background, Color fallback) {
    if (background.A < 128) {
        return fallback;
    }
    return Luminance(background) >= 150 ? ColorFromArgb(0xFF000000)
                                        : ColorFromArgb(0xFFFFFFFF);
}

// A filled lightning bolt polygon.
void SetBoltShape(Shapes::Polygon const& bolt, double height) {
    static const float kBolt[][2] = {
        {0.58f, 0.00f}, {0.06f, 0.58f}, {0.44f, 0.58f}, {0.30f, 1.00f},
        {0.94f, 0.36f}, {0.56f, 0.36f}, {0.86f, 0.00f},
    };
    double width = height * 0.62;
    Media::PointCollection points;
    for (const auto& p : kBolt) {
        points.Append({(float)(p[0] * width), (float)(p[1] * height)});
    }
    bolt.Points(points);
    bolt.Width(width);
    bolt.Height(height);
}

void UpdateAppleIcon(BatteryIcon& icon,
                     FrameworkElement const& content,
                     BatteryState state,
                     int percent,
                     int levelFallback,
                     double fontSize) {
    const auto& s = g_settings;

    StatusColors colors = GetStatusColors(content, state, percent);
    Color textColor = colors.text;
    Color fillColor = colors.fill;

    bool charging = state == BatteryState::Charging ||
                    state == BatteryState::PluggedIn;

    auto resolve = [&](const ColorSpec& spec, Color fallback) {
        return ResolveColorValue(spec, textColor, fallback);
    };

    // Empty part of the pill and the nub: translucent text color.
    Color trackColor = WithAlpha(textColor, 90);
    if (s.colorMode == ColorMode::custom &&
        s.outline.kind != ColorSpec::Kind::Default) {
        trackColor = resolve(s.outline, trackColor);
    }
    Color nubColor = WithAlpha(textColor, 110);

    // The number is "cut out": dark on a light fill, light on a dark fill,
    // and in the text color over the empty part.
    Color onFill = Luminance(fillColor) >= 150 ? ColorFromArgb(0xFF000000)
                                               : ColorFromArgb(0xFFFFFFFF);
    if (fillColor.A < 128) {
        onFill = textColor;
    }
    Color onTrack = ContrastColor(trackColor, textColor);
    if (s.percentColor.kind == ColorSpec::Kind::Value ||
        s.percentColor.kind == ColorSpec::Kind::Text ||
        s.percentColor.kind == ColorSpec::Kind::Accent) {
        onFill = onTrack = resolve(s.percentColor, textColor);
    }

    Color boltColor = textColor;
    if (charging) {
        bool darkTaskbar = Luminance(textColor) >= 128;
        boltColor = ColorFromArgb(darkTaskbar ? 0xFF30D158 : 0xFF34C759);
    }
    if (s.colorMode == ColorMode::custom &&
        s.chargingIndicator.kind != ColorSpec::Kind::Default) {
        boltColor = resolve(s.chargingIndicator, boltColor);
    }

    double level = percent >= 0 ? percent / 100.0 : levelFallback / 10.0;
    bool showNumber = percent >= 0 &&
                      (s.appleNumber ||
                       s.percentPosition == PercentPosition::inside);

    double height = std::round(fontSize * 0.75);
    double width = std::round(fontSize * 1.625);
    double radius = height * 0.36;
    double nubWidth = std::max(1.5, std::round(fontSize * 0.11 * 2) / 2);
    double nubHeight = std::round(height * 0.42);
    double gap = std::max(1.0, std::round(fontSize * 0.07));
    double boltHeight = std::round(fontSize * 0.6);

    wchar_t key[256];
    swprintf(key, ARRAYSIZE(key),
             L"%08X|%08X|%08X|%08X|%08X|%08X|%.3f|%.2f|%d|%d|%d|%d",
             ColorToArgb(fillColor), ColorToArgb(trackColor),
             ColorToArgb(nubColor), ColorToArgb(onFill), ColorToArgb(onTrack),
             ColorToArgb(boltColor), level, fontSize, showNumber ? percent : -1,
             charging, s.appleFontSize, s.percentBold);
    if (icon.appleKey == key) {
        return;
    }
    icon.appleKey = key;

    icon.appleBody.Width(width);
    icon.appleBody.Height(height);
    icon.appleBody.CornerRadius(CornerRadius{radius, radius, radius, radius});
    icon.appleFill = fillColor;
    icon.appleTrack = trackColor;
    icon.appleWidth = width;

    for (bool overFill : {true, false}) {
        auto& tb = overFill ? icon.appleText : icon.appleTextTrack;
        SetVisible(tb, showNumber);
        if (!showNumber) {
            continue;
        }
        SetTextIfChanged(tb, winrt::to_hstring(percent));
        SetFontSizeIfChanged(tb, s.appleFontSize * s.scale / 100.0);
        // Semibold by default, like iOS; "Bold numbers" goes heavier.
        tb.FontWeight(winrt::Windows::UI::Text::FontWeight{
            (uint16_t)(s.percentBold ? 800 : 600)});
        tb.Foreground(Media::SolidColorBrush(overFill ? onFill : onTrack));
    }
    ApplyAppleLevel(icon, level);

    icon.appleNub.Width(nubWidth);
    icon.appleNub.Height(nubHeight);
    icon.appleNub.Margin(Thickness{gap * 0.75, 0, 0, 0});
    icon.appleNub.CornerRadius(
        CornerRadius{0, nubWidth, nubWidth, 0});
    icon.appleNub.Background(Media::SolidColorBrush(nubColor));

    SetVisible(icon.appleBolt, charging);
    if (charging) {
        SetBoltShape(icon.appleBolt, boltHeight);
        icon.appleBolt.Margin(Thickness{gap * 1.5, 0, 0, 0});
        icon.appleBolt.Fill(Media::SolidColorBrush(boltColor));
    }
}

