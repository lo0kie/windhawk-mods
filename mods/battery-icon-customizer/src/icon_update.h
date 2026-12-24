void UpdateBatteryIconUnsafe(BatteryIcon& icon,
                             FrameworkElement const& content,
                             Controls::TextBlock const& sysOutline,
                             Controls::TextBlock const& sysFill,
                             Controls::Grid const& glyphGrid,
                             Controls::StackPanel const& stackPanel) {
    const auto& s = g_settings;

    // Fonts are only set when the XAML elements are created. Reapply them on
    // every update so changing the font setting takes effect immediately.
    if (icon.hasAppleElements) {
        Media::FontFamily appleFont =
            s.appleFont.empty() ? icon.sysTextFont
                                : Media::FontFamily(winrt::hstring(s.appleFont));
        icon.appleText.FontFamily(appleFont);
        icon.appleTextTrack.FontFamily(appleFont);
    }
    if (icon.hasTextElements) {
        icon.textNumber.FontFamily(Media::FontFamily(winrt::hstring(s.textFont)));
    }

    std::wstring outlineText{sysOutline.Text()};
    std::wstring fillText{sysFill.Text()};
    BatteryState state = StateFromOutlineGlyph(outlineText);
    int percent = GetBatteryPercent();

    bool knownState = state != BatteryState::Unknown;
    bool classic = s.style == IconStyle::classic && knownState;
    bool apple = s.style == IconStyle::apple && knownState;
    bool textOnly = s.style == IconStyle::text && knownState && percent >= 0;
    bool inside = s.percentPosition == PercentPosition::inside &&
                  percent >= 0 && knownState && !apple && !textOnly;
    bool beside = (s.percentPosition == PercentPosition::left ||
                   s.percentPosition == PercentPosition::right) &&
                  percent >= 0 && !textOnly;
    bool charging = state == BatteryState::Charging ||
                    state == BatteryState::PluggedIn;

    double fontSize = icon.baseFontSize * s.scale / 100.0;

    // The system glyphs are hidden and take no space; the mod draws its own
    // copies on top so their colors and size can be changed freely.
    for (const auto& tb : {sysOutline, sysFill}) {
        OverrideProperty(icon, tb, UIElement::OpacityProperty(),
                         winrt::box_value(0.0));
        OverrideProperty(icon, tb, FrameworkElement::MaxWidthProperty(),
                         winrt::box_value(0.0));
        OverrideProperty(icon, tb, FrameworkElement::MaxHeightProperty(),
                         winrt::box_value(0.0));
    }

    // Colors. A null brush means "inherit the taskbar text color".
    bool sysFillHasLocalBrush =
        sysFill.ReadLocalValue(Controls::TextBlock::ForegroundProperty()) !=
        DependencyProperty::UnsetValue();
    Media::Brush windowsFillBrush =
        sysFillHasLocalBrush ? sysFill.Foreground() : nullptr;

    const ColorSpec* stateSpec = nullptr;
    switch (state) {
        case BatteryState::Charging:
            stateSpec = &s.charging;
            break;
        case BatteryState::PluggedIn:
            stateSpec = &s.pluggedIn;
            break;
        case BatteryState::Discharging:
        case BatteryState::Saver:
            if (percent >= 0 && s.critical.kind != ColorSpec::Kind::Default &&
                percent <= s.criticalThreshold) {
                stateSpec = &s.critical;
            } else if (percent >= 0 && s.low.kind != ColorSpec::Kind::Default &&
                       percent <= s.lowThreshold) {
                stateSpec = &s.low;
            } else {
                stateSpec = state == BatteryState::Saver ? &s.batterySaver
                                                          : &s.normal;
            }
            break;
        case BatteryState::Unknown:
            break;
    }

    Media::Brush fillBrush{nullptr};
    Media::Brush outlineBrush{nullptr};
    Media::Brush indicatorBrush{nullptr};
    Media::Brush classicBrush{nullptr};
    bool showIndicator = false;

    switch (s.colorMode) {
        case ColorMode::windows:
            fillBrush = windowsFillBrush;
            if (charging) {
                indicatorBrush =
                    windowsFillBrush
                        ? windowsFillBrush
                        : Media::SolidColorBrush(ColorFromArgb(0xFF30D158));
                showIndicator = true;
            }
            break;
        case ColorMode::monochrome:
            if (charging) {
                indicatorBrush =
                    Media::SolidColorBrush(ColorFromArgb(0xFF30D158));
                showIndicator = true;
            }
            break;
        case ColorMode::custom:
            fillBrush = stateSpec
                            ? ResolveColor(*stateSpec, windowsFillBrush, nullptr)
                            : windowsFillBrush;
            outlineBrush = ResolveColor(s.outline, nullptr, nullptr);
            classicBrush =
                stateSpec ? ResolveColor(*stateSpec, nullptr, nullptr) : nullptr;
            if (s.chargingIndicator.kind != ColorSpec::Kind::Default) {
                indicatorBrush =
                    ResolveColor(s.chargingIndicator, nullptr, fillBrush);
                showIndicator = true;
            } else if (charging) {
                indicatorBrush =
                    windowsFillBrush
                        ? windowsFillBrush
                        : Media::SolidColorBrush(ColorFromArgb(0xFF30D158));
                showIndicator = true;
            }
            break;
    }

    showIndicator = showIndicator && charging && !classic && !inside && !apple &&
                    !textOnly;

    // Modern outline.
    SetFontSizeIfChanged(icon.outline, fontSize);
    SetTextIfChanged(icon.outline,
                     inside ? winrt::hstring(std::wstring(1, kGlyphOutlineDischarging))
                            : winrt::hstring(outlineText));
    SetForeground(icon.outline, outlineBrush);
    SetVisible(icon.outline, !classic && !apple && !textOnly);

    // Charging bolt / plug, drawn over the outline and clipped to that area.
    if (showIndicator) {
        SetFontSizeIfChanged(icon.indicator, fontSize);
        SetTextIfChanged(icon.indicator, winrt::hstring(outlineText));
        SetForeground(icon.indicator, indicatorBrush);
        double w = fontSize * kModernAspect;
        Media::RectangleGeometry clip;
        clip.Rect(winrt::Windows::Foundation::Rect{
            (float)(w * kIndicatorLeft), 0.0f,
            (float)(w * (kIndicatorRight - kIndicatorLeft)),
            (float)(fontSize * kIndicatorBottom)});
        icon.indicator.Clip(clip);
    }
    SetVisible(icon.indicator, showIndicator);

    // Modern fill.
    SetFontSizeIfChanged(icon.fill, fontSize);
    SetTextIfChanged(icon.fill, winrt::hstring(fillText));
    SetForeground(icon.fill, fillBrush);
    SetVisible(icon.fill, !classic && !inside && !apple && !textOnly &&
                              sysFill.Visibility() == Visibility::Visible);

    // Apple style pill.
    if (apple) {
        UpdateAppleIcon(icon, content, state, percent,
                        LevelFromFillGlyph(fillText), fontSize);
    }
    SetVisible(icon.appleRoot, apple);

    // Percentage only.
    if (textOnly) {
        UpdateTextIcon(icon, content, state, percent);
    }
    SetVisible(icon.textRoot, textOnly);

    // Classic glyph.
    if (classic) {
        int level = percent >= 0 ? std::clamp((percent + 5) / 10, 0, 10)
                                 : LevelFromFillGlyph(fillText);
        wchar_t base = kClassicBattery0;
        if (charging) {
            base = kClassicCharging0;
        } else if (state == BatteryState::Saver) {
            base = kClassicSaver0;
        }
        if (inside) {
            base = kClassicBattery0;
            level = 0;
        }
        SetFontSizeIfChanged(icon.classic, fontSize);
        SetTextIfChanged(icon.classic,
                         winrt::hstring(std::wstring(1, (wchar_t)(base + level))));
        SetForeground(icon.classic, classicBrush);
    }
    SetVisible(icon.classic, classic);

    // Percentage inside the battery.
    auto fontWeight = winrt::Windows::UI::Text::FontWeight{
        (uint16_t)(s.percentBold ? 700 : 400)};
    if (inside) {
        double w = classic ? fontSize : fontSize * kModernAspect;
        double left = classic ? kClassicInteriorLeft : kModernInteriorLeft;
        double right = classic ? kClassicInteriorRight : kModernInteriorRight;
        icon.insideGrid.Width(w * (right - left));
        icon.insideGrid.Height(fontSize * (kInteriorBottom - kInteriorTop));
        icon.insideGrid.Margin(Thickness{w * left, fontSize * kInteriorTop, 0, 0});

        SetFontSizeIfChanged(icon.insideText, s.insideFontSize * s.scale / 100.0);
        icon.insideText.FontWeight(fontWeight);
        SetTextIfChanged(icon.insideText, winrt::to_hstring(percent));
        SetForeground(icon.insideText,
                      ResolveColor(s.percentColor,
                                   classic ? classicBrush : fillBrush,
                                   classic ? classicBrush : fillBrush));
    }
    SetVisible(icon.insideGrid, inside);

    // Percentage next to the battery.
    if (beside) {
        bool left = s.percentPosition == PercentPosition::left;
        auto children = stackPanel.Children();
        uint32_t percentIndex = 0, glyphIndex = 0;
        bool inPanel = children.IndexOf(icon.percent, percentIndex);
        bool glyphFound = children.IndexOf(glyphGrid, glyphIndex);
        bool placed = inPanel && glyphFound &&
                      (left ? percentIndex + 1 == glyphIndex
                            : percentIndex == glyphIndex + 1);
        if (!placed) {
            if (inPanel) {
                children.RemoveAt(percentIndex);
            }
            if (children.IndexOf(glyphGrid, glyphIndex)) {
                children.InsertAt(left ? glyphIndex : glyphIndex + 1,
                                  icon.percent);
            } else {
                children.Append(icon.percent);
            }
        }

        std::wstring text = std::to_wstring(percent);
        if (s.percentSign) {
            text += L'%';
        }
        SetFontSizeIfChanged(icon.percent,
                             s.percentFontSize * s.scale / 100.0);
        icon.percent.FontWeight(fontWeight);
        SetTextIfChanged(icon.percent, winrt::hstring(text));
        SetForeground(icon.percent,
                      ResolveColor(s.percentColor, nullptr,
                                   classic ? classicBrush : fillBrush));
        double spacing = s.percentSpacing;
        icon.percent.Margin(left ? Thickness{0, 0, spacing, 0}
                                 : Thickness{spacing, 0, 0, 0});
    }
    SetVisible(icon.percent, beside);

    // Windows' own percentage text: hide it while the mod shows one.
    if (auto sysText = icon.sysText.get()) {
        if (s.percentPosition != PercentPosition::none ||
            (apple && s.appleNumber) || textOnly) {
            OverrideProperty(icon, sysText, UIElement::OpacityProperty(),
                             winrt::box_value(0.0));
            OverrideProperty(icon, sysText, FrameworkElement::MaxWidthProperty(),
                             winrt::box_value(0.0));
            OverrideProperty(icon, sysText, FrameworkElement::MarginProperty(),
                             winrt::box_value(Thickness{}));
        } else {
            RestoreProperty(icon, sysText, UIElement::OpacityProperty());
            RestoreProperty(icon, sysText, FrameworkElement::MaxWidthProperty());
            RestoreProperty(icon, sysText, FrameworkElement::MarginProperty());
        }
    }

    // Spacing and vertical offset.
    if (s.margin) {
        Thickness margin{(double)s.margin, 0, (double)s.margin, 0};
        if (stackPanel.Margin() != margin) {
            OverrideProperty(icon, stackPanel, FrameworkElement::MarginProperty(),
                             winrt::box_value(margin));
        }
    } else {
        RestoreProperty(icon, stackPanel, FrameworkElement::MarginProperty());
    }

    if (s.verticalOffset) {
        auto current =
            stackPanel.ReadLocalValue(UIElement::RenderTransformProperty())
                .try_as<Media::TranslateTransform>();
        if (!current || current.Y() != s.verticalOffset) {
            Media::TranslateTransform transform;
            transform.Y(s.verticalOffset);
            OverrideProperty(icon, stackPanel, UIElement::RenderTransformProperty(),
                             transform);
        }
    } else {
        RestoreProperty(icon, stackPanel, UIElement::RenderTransformProperty());
    }

    UpdateAnimations(icon, state, percent, glyphGrid, stackPanel, classic,
                     apple, textOnly, inside);

    // Keep the percentage and low/critical colors up to date.
    if (NeedsPeriodicUpdate()) {
        if (!icon.timer) {
            BatteryIcon* iconPtr = &icon;
            icon.timer = DispatcherTimer();
            icon.timer.Interval(std::chrono::seconds(15));
            icon.timer.Tick([iconPtr](IInspectable const&, IInspectable const&) {
                UpdateBatteryIcon(*iconPtr);
            });
            icon.timer.Start();
        }
    } else if (icon.timer) {
        icon.timer.Stop();
        icon.timer = nullptr;
    }
}

void UpdateBatteryIcon(BatteryIcon& icon) {
    if (icon.dead || g_unloading) {
        return;
    }

    auto sysOutline = icon.sysOutline.get();
    auto sysFill = icon.sysFill.get();
    auto glyphGrid = icon.glyphGrid.get();
    auto stackPanel = icon.stackPanel.get();
    auto content = icon.content.get();
    if (!sysOutline || !sysFill || !glyphGrid || !stackPanel || !content) {
        Wh_Log(L"Battery icon is gone");
        DetachBatteryIcon(icon);
        return;
    }

    try {
        UpdateBatteryIconUnsafe(icon, content, sysOutline, sysFill, glyphGrid,
                                stackPanel);
    } catch (winrt::hresult_error const& e) {
        Wh_Log(L"Update failed: %08X %s", (unsigned)e.code(),
               e.message().c_str());
    }
}

void DetachBatteryIcon(BatteryIcon& icon) {
    if (icon.dead) {
        return;
    }
    icon.dead = true;

    try {
        if (icon.timer) {
            icon.timer.Stop();
            icon.timer = nullptr;
        }
        StopStoryboard(icon.oneShot);
        StopStoryboard(icon.oneShot2);
        StopLoop(icon);

        if (auto tb = icon.sysOutline.get()) {
            tb.UnregisterPropertyChangedCallback(
                Controls::TextBlock::TextProperty(), icon.outlineTextToken);
        }
        if (auto tb = icon.sysFill.get()) {
            tb.UnregisterPropertyChangedCallback(
                Controls::TextBlock::TextProperty(), icon.fillTextToken);
            tb.UnregisterPropertyChangedCallback(
                Controls::TextBlock::ForegroundProperty(),
                icon.fillForegroundToken);
            tb.UnregisterPropertyChangedCallback(UIElement::VisibilityProperty(),
                                                 icon.fillVisibilityToken);
        }
        if (icon.contentForegroundToken) {
            if (auto control =
                    icon.content.get().try_as<Controls::Control>()) {
                control.UnregisterPropertyChangedCallback(
                    Controls::Control::ForegroundProperty(),
                    icon.contentForegroundToken);
            }
        }

        auto removeFrom = [](Controls::Panel const& panel,
                             UIElement const& element) {
            if (!panel || !element) {
                return;
            }
            uint32_t index;
            if (panel.Children().IndexOf(element, index)) {
                panel.Children().RemoveAt(index);
            }
        };

        if (auto glyphGrid = icon.glyphGrid.get()) {
            removeFrom(glyphGrid, icon.outline);
            removeFrom(glyphGrid, icon.indicator);
            removeFrom(glyphGrid, icon.fill);
            removeFrom(glyphGrid, icon.classic);
            removeFrom(glyphGrid, icon.insideGrid);
            removeFrom(glyphGrid, icon.appleRoot);
            removeFrom(glyphGrid, icon.textRoot);
        }
        if (auto stackPanel = icon.stackPanel.get()) {
            removeFrom(stackPanel, icon.percent);
        }

        for (const auto& saved : icon.saved) {
            RestoreSavedProperty(saved);
        }
        icon.saved.clear();
    } catch (winrt::hresult_error const& e) {
        Wh_Log(L"Detach failed: %08X %s", (unsigned)e.code(),
               e.message().c_str());
    }
}

Controls::TextBlock CreateTextBlock(PCWSTR name) {
    Controls::TextBlock tb;
    tb.Name(name);
    tb.IsHitTestVisible(false);
    Automation::AutomationProperties::SetAccessibilityView(
        tb, Automation::Peers::AccessibilityView::Raw);
    return tb;
}

Controls::TextBlock CreateGlyphTextBlock(PCWSTR name,
                                         Controls::TextBlock const& model) {
    auto tb = CreateTextBlock(name);
    tb.FontFamily(model.FontFamily());
    tb.FontSize(model.FontSize());
    tb.HorizontalAlignment(model.HorizontalAlignment());
    tb.VerticalAlignment(model.VerticalAlignment());
    tb.TextAlignment(model.TextAlignment());
    return tb;
}

