bool IsModElementName(winrt::hstring const& name) {
    return std::wstring_view(name).starts_with(L"WhBattery");
}

void EnsureBatteryIcon(FrameworkElement batteryIconContent) {
    if (!g_batteryIcons) {
        return;
    }

    for (auto it = g_batteryIcons->begin(); it != g_batteryIcons->end();) {
        if (it->dead) {
            it = g_batteryIcons->erase(it);
            continue;
        }
        if (it->content.get() == batteryIconContent) {
            UpdateBatteryIcon(*it);
            return;
        }
        ++it;
    }

    // SystemTray.BatteryIconContent > Grid#ContainerGrid >
    // StackPanel#BatteryStackPanel > Grid#BatteryGlyphGrid > TextBlock x2
    FrameworkElement containerGrid =
        FindChildByName(batteryIconContent, L"ContainerGrid");
    if (!containerGrid) {
        Wh_Log(L"ContainerGrid not found");
        return;
    }

    FrameworkElement stackPanelElement =
        FindChildByName(containerGrid, L"BatteryStackPanel");
    if (!stackPanelElement) {
        stackPanelElement = FindChildByClassName(
            containerGrid, L"Windows.UI.Xaml.Controls.StackPanel");
    }
    auto stackPanel = stackPanelElement.try_as<Controls::StackPanel>();
    if (!stackPanel) {
        Wh_Log(L"Battery StackPanel not found");
        return;
    }

    FrameworkElement glyphGridElement =
        FindChildByName(stackPanel, L"BatteryGlyphGrid");
    if (!glyphGridElement) {
        glyphGridElement =
            FindChildByClassName(stackPanel, L"Windows.UI.Xaml.Controls.Grid");
    }
    auto glyphGrid = glyphGridElement.try_as<Controls::Grid>();
    if (!glyphGrid) {
        Wh_Log(L"Battery glyph Grid not found");
        return;
    }

    std::vector<Controls::TextBlock> systemTextBlocks;
    EnumChildElements(glyphGrid, [&](FrameworkElement child) {
        auto tb = child.try_as<Controls::TextBlock>();
        if (tb && !IsModElementName(tb.Name())) {
            systemTextBlocks.push_back(tb);
        }
        return false;
    });
    if (systemTextBlocks.size() != 2) {
        Wh_Log(L"Unexpected battery layout: %zu glyph layers",
               systemTextBlocks.size());
        return;
    }

    auto sysOutline = systemTextBlocks[0];
    auto sysFill = systemTextBlocks[1];
    auto sysText =
        FindChildByName(stackPanel, L"BatteryTextBlock").try_as<Controls::TextBlock>();

    Wh_Log(L"Attaching to battery icon");

    auto& icon = g_batteryIcons->emplace_back();
    icon.content = batteryIconContent;
    icon.stackPanel = stackPanel;
    icon.glyphGrid = glyphGrid;
    icon.sysOutline = sysOutline;
    icon.sysFill = sysFill;
    if (sysText) {
        icon.sysText = sysText;
    }
    icon.baseFontSize = sysOutline.FontSize() > 0 ? sysOutline.FontSize() : 16;

    try {
        icon.outline = CreateGlyphTextBlock(L"WhBatteryOutline", sysOutline);
        icon.indicator = CreateGlyphTextBlock(L"WhBatteryIndicator", sysOutline);
        icon.indicator.HorizontalAlignment(HorizontalAlignment::Center);
        icon.indicator.TextAlignment(TextAlignment::Left);
        icon.fill = CreateGlyphTextBlock(L"WhBatteryFill", sysFill);

        icon.classic = CreateTextBlock(L"WhBatteryClassic");
        icon.classic.FontFamily(Media::FontFamily(L"Segoe Fluent Icons"));
        icon.classic.HorizontalAlignment(HorizontalAlignment::Center);
        icon.classic.VerticalAlignment(VerticalAlignment::Center);
        icon.classic.TextAlignment(TextAlignment::Center);

        auto textFont = sysText ? sysText.FontFamily()
                                : Media::FontFamily(L"Segoe UI Variable Text");
        icon.sysTextFont = textFont;

        icon.insideGrid = Controls::Grid();
        icon.insideGrid.Name(L"WhBatteryInsideGrid");
        icon.insideGrid.IsHitTestVisible(false);
        icon.insideGrid.HorizontalAlignment(HorizontalAlignment::Left);
        icon.insideGrid.VerticalAlignment(VerticalAlignment::Top);
        icon.insideText = CreateTextBlock(L"WhBatteryInsideText");
        icon.insideText.FontFamily(textFont);
        icon.insideText.HorizontalAlignment(HorizontalAlignment::Center);
        icon.insideText.VerticalAlignment(VerticalAlignment::Center);
        icon.insideText.TextAlignment(TextAlignment::Center);
        icon.insideText.TextLineBounds(TextLineBounds::Tight);
        icon.insideGrid.Children().Append(icon.insideText);

        icon.percent = CreateTextBlock(L"WhBatteryPercent");
        icon.percent.FontFamily(textFont);
        icon.percent.VerticalAlignment(VerticalAlignment::Center);
        icon.percent.TextLineBounds(TextLineBounds::Tight);
        icon.percent.Visibility(Visibility::Collapsed);

        icon.appleRoot = Controls::StackPanel();
        icon.appleRoot.Name(L"WhBatteryApple");
        icon.appleRoot.IsHitTestVisible(false);
        icon.appleRoot.Orientation(Controls::Orientation::Horizontal);
        icon.appleRoot.HorizontalAlignment(HorizontalAlignment::Center);
        icon.appleRoot.VerticalAlignment(VerticalAlignment::Center);
        icon.appleRoot.Visibility(Visibility::Collapsed);
        icon.appleBody = Controls::Border();
        icon.appleBody.VerticalAlignment(VerticalAlignment::Center);
        // Two copies of the number, each clipped to one side of the fill
        // edge, give an exact "cut out" look.
        Controls::Grid appleTextGrid;
        icon.hasAppleElements = true;
        for (auto* tb : {&icon.appleText, &icon.appleTextTrack}) {
            *tb = CreateTextBlock(L"WhBatteryAppleText");
            tb->FontFamily(g_settings.appleFont.empty()
                               ? textFont
                               : Media::FontFamily(
                                     winrt::hstring(g_settings.appleFont)));
            tb->HorizontalAlignment(HorizontalAlignment::Stretch);
            tb->VerticalAlignment(VerticalAlignment::Center);
            tb->TextAlignment(TextAlignment::Center);
            tb->TextLineBounds(TextLineBounds::Tight);
            appleTextGrid.Children().Append(*tb);
        }
        icon.appleBody.Child(appleTextGrid);
        icon.appleNub = Controls::Border();
        icon.appleNub.VerticalAlignment(VerticalAlignment::Center);
        icon.appleBolt = Shapes::Polygon();
        icon.appleBolt.VerticalAlignment(VerticalAlignment::Center);
        icon.appleBolt.Visibility(Visibility::Collapsed);
        icon.appleRoot.Children().Append(icon.appleBody);
        icon.appleRoot.Children().Append(icon.appleNub);
        icon.appleRoot.Children().Append(icon.appleBolt);

        auto children = glyphGrid.Children();
        children.Append(icon.outline);
        children.Append(icon.fill);
        children.Append(icon.indicator);
        children.Append(icon.classic);
        children.Append(icon.insideGrid);
        children.Append(icon.appleRoot);

        icon.textRoot = Controls::StackPanel();
        icon.textRoot.Name(L"WhBatteryText");
        icon.textRoot.IsHitTestVisible(false);
        icon.textRoot.Orientation(Controls::Orientation::Horizontal);
        icon.textRoot.HorizontalAlignment(HorizontalAlignment::Center);
        icon.textRoot.VerticalAlignment(VerticalAlignment::Center);
        icon.textRoot.Visibility(Visibility::Collapsed);
        icon.textBoltBefore = Shapes::Polygon();
        icon.textBoltAfter = Shapes::Polygon();
        for (auto& bolt : {icon.textBoltBefore, icon.textBoltAfter}) {
            bolt.VerticalAlignment(VerticalAlignment::Center);
            bolt.Visibility(Visibility::Collapsed);
        }
        icon.textPill = Controls::Border();
        icon.textPill.VerticalAlignment(VerticalAlignment::Center);
        icon.hasTextElements = true;
        icon.textNumber = CreateTextBlock(L"WhBatteryTextNumber");
        icon.textNumber.VerticalAlignment(VerticalAlignment::Center);
        icon.textNumber.TextLineBounds(TextLineBounds::Tight);
        icon.textPill.Child(icon.textNumber);
        icon.textRoot.Children().Append(icon.textBoltBefore);
        icon.textRoot.Children().Append(icon.textPill);
        icon.textRoot.Children().Append(icon.textBoltAfter);
        children.Append(icon.textRoot);

        BatteryIcon* iconPtr = &icon;
        auto onChange = [iconPtr](DependencyObject const&,
                                  DependencyProperty const&) {
            UpdateBatteryIcon(*iconPtr);
        };
        icon.outlineTextToken = sysOutline.RegisterPropertyChangedCallback(
            Controls::TextBlock::TextProperty(), onChange);
        icon.fillTextToken = sysFill.RegisterPropertyChangedCallback(
            Controls::TextBlock::TextProperty(), onChange);
        icon.fillForegroundToken = sysFill.RegisterPropertyChangedCallback(
            Controls::TextBlock::ForegroundProperty(), onChange);
        icon.fillVisibilityToken = sysFill.RegisterPropertyChangedCallback(
            UIElement::VisibilityProperty(), onChange);
        // Light/dark taskbar switches change the text color.
        if (auto control = batteryIconContent.try_as<Controls::Control>()) {
            icon.contentForegroundToken = control.RegisterPropertyChangedCallback(
                Controls::Control::ForegroundProperty(), onChange);
        }
    } catch (winrt::hresult_error const& e) {
        Wh_Log(L"Attach failed: %08X %s", (unsigned)e.code(),
               e.message().c_str());
        DetachBatteryIcon(icon);
        return;
    }

    UpdateBatteryIcon(icon);
}

void ApplyToTrayFrame(FrameworkElement systemTrayFrameGrid) {
    auto batteryIconContent = FindDescendantByClassName(
        systemTrayFrameGrid, L"SystemTray.BatteryIconContent", 24);
    if (batteryIconContent) {
        EnsureBatteryIcon(batteryIconContent);
    } else {
        Wh_Log(L"No battery icon found in the tray");
    }
}

