////////////////////////////////////////////////////////////////////////////////
// Percentage-only style

void UpdateTextIcon(BatteryIcon& icon,
                    FrameworkElement const& content,
                    BatteryState state,
                    int percent) {
    const auto& s = g_settings;

    StatusColors colors = GetStatusColors(content, state, percent);
    // 单色模式下数字用系统文字色，闪电仍按下方的充电状态色绘制。
    Color numberColor = s.textMonochrome ? colors.text : colors.fill;
    if (!s.textMonochrome &&
        (s.percentColor.kind == ColorSpec::Kind::Value ||
        s.percentColor.kind == ColorSpec::Kind::Text ||
        s.percentColor.kind == ColorSpec::Kind::Accent)) {
        numberColor =
            ResolveColorValue(s.percentColor, colors.text, numberColor);
    }

    bool charging = state == BatteryState::Charging ||
                    state == BatteryState::PluggedIn;
    Color boltColor = numberColor;
    if (charging) {
        bool darkTaskbar = Luminance(colors.text) >= 128;
        boltColor = ColorFromArgb(darkTaskbar ? 0xFF30D158 : 0xFF34C759);
    }
    if (s.colorMode == ColorMode::custom &&
        s.chargingIndicator.kind != ColorSpec::Kind::Default) {
        boltColor =
            ResolveColorValue(s.chargingIndicator, colors.text, boltColor);
    }

    bool pill = s.textBackground == TextBackground::pill;
    bool outlined = s.textBackground == TextBackground::outline;
    bool showBolt = charging && s.textChargingIcon != TextChargingIcon::none;
    double fontSize = s.textFontSize * s.scale / 100.0;

    std::wstring text = std::to_wstring(percent);
    if (s.textPercentSign) {
        text += L'%';
    }

    wchar_t key[512];
    swprintf(key, ARRAYSIZE(key), L"%s|%08X|%08X|%08X|%.2f|%d|%s|%d|%d|%d",
             text.c_str(), ColorToArgb(numberColor), ColorToArgb(boltColor),
             ColorToArgb(colors.text), fontSize, s.textWeight,
             s.textFont.c_str(), (int)s.textBackground,
             (int)s.textChargingIcon, showBolt);
    if (icon.textKey == key) {
        return;
    }
    icon.textKey = key;

    // The number. On a filled pill it is "cut out" in a contrasting color.
    SetTextIfChanged(icon.textNumber, winrt::hstring(text));
    SetFontSizeIfChanged(icon.textNumber, fontSize);
    icon.textNumber.FontWeight(
        winrt::Windows::UI::Text::FontWeight{(uint16_t)s.textWeight});
    icon.textNumber.FontFamily(Media::FontFamily(winrt::hstring(s.textFont)));
    icon.textNumber.Foreground(Media::SolidColorBrush(
        pill ? ContrastColor(numberColor, colors.text) : numberColor));

    // Optional pill / outlined pill behind the number.
    double padH = (pill || outlined) ? std::round(fontSize * 0.4) : 0;
    double padV = (pill || outlined) ? std::round(fontSize * 0.2) : 0;
    // Rounded corners also clip the content, so only round a visible pill.
    double radius = (pill || outlined) ? std::round(fontSize * 0.56) : 0;
    double border = outlined ? std::max(1.0, std::round(fontSize * 0.1)) : 0;
    icon.textPill.Padding(Thickness{padH, padV, padH, padV});
    icon.textPill.CornerRadius(CornerRadius{radius, radius, radius, radius});
    icon.textPill.BorderThickness(Thickness{border, border, border, border});
    if (pill) {
        icon.textPill.Background(Media::SolidColorBrush(numberColor));
    } else {
        icon.textPill.ClearValue(Controls::Border::BackgroundProperty());
    }
    if (outlined) {
        icon.textPill.BorderBrush(Media::SolidColorBrush(numberColor));
    } else {
        icon.textPill.ClearValue(Controls::Border::BorderBrushProperty());
    }

    // Charging bolt before or after the number.
    double gap = std::max(1.0, std::round(fontSize * 0.2));
    for (bool before : {true, false}) {
        auto& bolt = before ? icon.textBoltBefore : icon.textBoltAfter;
        bool visible =
            showBolt && s.textChargingIcon == (before ? TextChargingIcon::before
                                                      : TextChargingIcon::after);
        SetVisible(bolt, visible);
        if (visible) {
            SetBoltShape(bolt, std::round(fontSize * 0.8));
            bolt.Fill(Media::SolidColorBrush(boltColor));
            bolt.Margin(before ? Thickness{0, 0, gap, 0}
                               : Thickness{gap, 0, 0, 0});
        }
    }
}

