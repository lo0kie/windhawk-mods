////////////////////////////////////////////////////////////////////////////////
// Per battery icon state

struct SavedProperty {
    winrt::weak_ref<DependencyObject> object;
    DependencyProperty property{nullptr};
    IInspectable value{nullptr};
};

struct BatteryIcon {
    winrt::weak_ref<FrameworkElement> content;
    winrt::weak_ref<Controls::StackPanel> stackPanel;
    winrt::weak_ref<Controls::Grid> glyphGrid;
    winrt::weak_ref<Controls::TextBlock> sysOutline;
    winrt::weak_ref<Controls::TextBlock> sysFill;
    winrt::weak_ref<Controls::TextBlock> sysText;

    // Elements added by the mod.
    Controls::TextBlock outline{nullptr};
    Controls::TextBlock indicator{nullptr};
    Controls::TextBlock fill{nullptr};
    Controls::TextBlock classic{nullptr};
    Controls::Grid insideGrid{nullptr};
    Controls::TextBlock insideText{nullptr};
    Controls::TextBlock percent{nullptr};

    // Apple style: [pill with the number] [nub] [bolt].
    Controls::StackPanel appleRoot{nullptr};
    Controls::Border appleBody{nullptr};
    Controls::TextBlock appleText{nullptr};       // over the filled part
    Controls::TextBlock appleTextTrack{nullptr};  // over the empty part
    Controls::Border appleNub{nullptr};
    Shapes::Polygon appleBolt{nullptr};
    std::wstring appleKey;

    // Percentage-only style: [bolt] [pill with the number] [bolt].
    Controls::StackPanel textRoot{nullptr};
    Shapes::Polygon textBoltBefore{nullptr};
    Controls::Border textPill{nullptr};
    Controls::TextBlock textNumber{nullptr};
    Shapes::Polygon textBoltAfter{nullptr};
    std::wstring textKey;

    Media::FontFamily sysTextFont{nullptr};
    bool hasAppleElements = false;
    bool hasTextElements = false;

    // Animations.
    Media::CompositeTransform fxTransform{nullptr};
    Media::Animation::Storyboard oneShot{nullptr};
    Media::Animation::Storyboard oneShot2{nullptr};
    Media::Animation::Storyboard loop{nullptr};
    UIElement loopTarget{nullptr};
    int loopKind = 0;
    DispatcherTimer fillUpTimer{nullptr};
    int fillUpStep = 0;
    bool hasLastState = false;
    BatteryState lastState = BatteryState::Unknown;
    // Last Apple-style colors, reused by the "filling up" animation.
    winrt::Windows::UI::Color appleFill{}, appleTrack{};
    double appleWidth = 0;

    int64_t contentForegroundToken = 0;
    int64_t outlineTextToken = 0;
    int64_t fillTextToken = 0;
    int64_t fillForegroundToken = 0;
    int64_t fillVisibilityToken = 0;
    DispatcherTimer timer{nullptr};

    double baseFontSize = 16;
    std::vector<SavedProperty> saved;
    bool dead = false;
};

// Holds strong XAML refs: must not be released by the automatic destructor at
// process exit. Released with `g_batteryIcons.reset()` on the taskbar thread.
[[clang::no_destroy]] std::optional<std::list<BatteryIcon>> g_batteryIcons{
    std::in_place};

void RestoreSavedProperty(const SavedProperty& saved) {
    auto object = saved.object.get();
    if (!object) {
        return;
    }
    if (saved.value == DependencyProperty::UnsetValue()) {
        object.ClearValue(saved.property);
    } else {
        object.SetValue(saved.property, saved.value);
    }
}

// Sets a property on a system element, remembering its original local value
// so it can be restored when the mod is disabled.
void OverrideProperty(BatteryIcon& icon,
                      DependencyObject const& object,
                      DependencyProperty const& property,
                      IInspectable const& value) {
    bool alreadySaved = std::any_of(
        icon.saved.begin(), icon.saved.end(), [&](const SavedProperty& s) {
            return s.property == property && s.object.get() == object;
        });
    if (!alreadySaved) {
        icon.saved.push_back(SavedProperty{
            winrt::make_weak(object), property, object.ReadLocalValue(property)});
    }
    object.SetValue(property, value);
}

void RestoreProperty(BatteryIcon& icon,
                     DependencyObject const& object,
                     DependencyProperty const& property) {
    for (auto it = icon.saved.begin(); it != icon.saved.end(); ++it) {
        if (it->property == property && it->object.get() == object) {
            RestoreSavedProperty(*it);
            icon.saved.erase(it);
            return;
        }
    }
}

void SetForeground(Controls::TextBlock const& textBlock,
                   Media::Brush const& brush) {
    auto current = textBlock.ReadLocalValue(Controls::TextBlock::ForegroundProperty())
                       .try_as<Media::Brush>();
    if (!brush) {
        if (current) {
            textBlock.ClearValue(Controls::TextBlock::ForegroundProperty());
        }
        return;
    }
    if (current == brush) {
        return;
    }
    auto currentSolid = current.try_as<Media::SolidColorBrush>();
    auto newSolid = brush.try_as<Media::SolidColorBrush>();
    if (currentSolid && newSolid && currentSolid.Color() == newSolid.Color() &&
        currentSolid.Opacity() == newSolid.Opacity()) {
        return;
    }
    textBlock.Foreground(brush);
}

void SetTextIfChanged(Controls::TextBlock const& textBlock,
                      winrt::hstring const& text) {
    if (textBlock.Text() != text) {
        textBlock.Text(text);
    }
}

void SetFontSizeIfChanged(Controls::TextBlock const& textBlock, double size) {
    if (textBlock.FontSize() != size) {
        textBlock.FontSize(size);
    }
}

void SetVisible(UIElement const& element, bool visible) {
    auto value = visible ? Visibility::Visible : Visibility::Collapsed;
    if (element.Visibility() != value) {
        element.Visibility(value);
    }
}

using Color = winrt::Windows::UI::Color;

inline Color ColorFromArgb(uint32_t argb) {
    return Color{(uint8_t)(argb >> 24), (uint8_t)(argb >> 16),
                 (uint8_t)(argb >> 8), (uint8_t)argb};
}

inline uint32_t ColorToArgb(Color c) {
    return (uint32_t)((c.A << 24) | (c.R << 16) | (c.G << 8) | c.B);
}

inline Color GetWindowsAccentColor(Color fallback = ColorFromArgb(0xFF0078D7)) {
    try {
        return winrt::Windows::UI::ViewManagement::UISettings().GetColorValue(
            winrt::Windows::UI::ViewManagement::UIColorType::Accent);
    } catch (...) {
        return fallback;
    }
}

// Resolves a color setting. nullptr means "inherit the taskbar text color".
Media::Brush ResolveColor(const ColorSpec& spec,
                          Media::Brush const& defaultBrush,
                          Media::Brush const& fillBrush) {
    switch (spec.kind) {
        case ColorSpec::Kind::Default:
            return defaultBrush;
        case ColorSpec::Kind::Text:
            return nullptr;
        case ColorSpec::Kind::Fill:
            return fillBrush;
        case ColorSpec::Kind::Accent:
            return Media::SolidColorBrush(GetWindowsAccentColor());
        case ColorSpec::Kind::Value:
            return Media::SolidColorBrush(spec.color);
    }
    return defaultBrush;
}

bool NeedsPeriodicUpdate() {
    const auto& s = g_settings;
    auto isAccent = [](const ColorSpec& spec) {
        return spec.kind == ColorSpec::Kind::Accent;
    };
    return s.style != IconStyle::modern ||
           s.lowAnimation != LowAnimation::none ||
           s.percentPosition != PercentPosition::none ||
           isAccent(s.percentColor) ||
           (s.colorMode == ColorMode::custom &&
            (isAccent(s.normal) || isAccent(s.charging) ||
             isAccent(s.pluggedIn) || isAccent(s.batterySaver) ||
             isAccent(s.low) || isAccent(s.critical) ||
             isAccent(s.outline) || isAccent(s.chargingIndicator) ||
             s.low.kind != ColorSpec::Kind::Default ||
             s.critical.kind != ColorSpec::Kind::Default));
}

void DetachBatteryIcon(BatteryIcon& icon);
void UpdateBatteryIcon(BatteryIcon& icon);

