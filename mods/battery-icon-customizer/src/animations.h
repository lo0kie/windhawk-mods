////////////////////////////////////////////////////////////////////////////////
// Animations

namespace Anim = winrt::Windows::UI::Xaml::Media::Animation;

enum LoopKind { kLoopNone, kLoopBreathing, kLoopFillUp, kLoopLowPulse, kLoopLowBlink };

winrt::Windows::Foundation::TimeSpan ScaledMs(double ms) {
    return std::chrono::milliseconds((int64_t)(ms * g_settings.animationSpeed));
}

// Adds a key-framed animation of `property` on `target`. Frames are
// {milliseconds, value}; times are scaled by the animation speed setting.
void AddKeyFrames(Anim::Storyboard const& storyboard,
                  DependencyObject const& target,
                  PCWSTR property,
                  std::initializer_list<std::pair<double, double>> frames) {
    Anim::DoubleAnimationUsingKeyFrames animation;
    for (auto [ms, value] : frames) {
        Anim::SineEase ease;
        ease.EasingMode(Anim::EasingMode::EaseInOut);
        Anim::EasingDoubleKeyFrame frame;
        frame.KeyTime(Anim::KeyTimeHelper::FromTimeSpan(ScaledMs(ms)));
        frame.Value(value);
        frame.EasingFunction(ease);
        animation.KeyFrames().Append(frame);
    }
    Anim::Storyboard::SetTarget(animation, target);
    Anim::Storyboard::SetTargetProperty(animation, property);
    storyboard.Children().Append(animation);
}

void StopStoryboard(Anim::Storyboard& storyboard) {
    if (storyboard) {
        storyboard.Stop();
        storyboard = nullptr;
    }
}

// The one-shot animations move and scale the whole battery visual.
void EnsureFxTransform(BatteryIcon& icon, UIElement const& glyphGrid) {
    if (!icon.fxTransform) {
        icon.fxTransform = Media::CompositeTransform();
    }
    if (glyphGrid.RenderTransform() != icon.fxTransform) {
        OverrideProperty(icon, glyphGrid, UIElement::RenderTransformProperty(),
                         icon.fxTransform);
        OverrideProperty(icon, glyphGrid,
                         UIElement::RenderTransformOriginProperty(),
                         winrt::box_value(winrt::Windows::Foundation::Point{0.5f, 0.5f}));
    }
}

Anim::Storyboard BuildChargerAnimation(BatteryIcon& icon,
                                       UIElement const& glyphGrid,
                                       bool pluggedIn) {
    const auto& s = g_settings;
    auto t = icon.fxTransform;
    Anim::Storyboard sb;
    if (pluggedIn) {
        switch (s.plugAnimation) {
            case PlugAnimation::bounce:
                for (PCWSTR p : {L"ScaleX", L"ScaleY"}) {
                    AddKeyFrames(sb, t, p,
                                 {{0, 1}, {120, 1.3}, {260, 0.9}, {380, 1.07},
                                  {480, 1}});
                }
                break;
            case PlugAnimation::zoom:
                for (PCWSTR p : {L"ScaleX", L"ScaleY"}) {
                    AddKeyFrames(sb, t, p, {{0, 0.3}, {280, 1.12}, {420, 1}});
                }
                AddKeyFrames(sb, glyphGrid, L"Opacity", {{0, 0}, {200, 1}});
                break;
            case PlugAnimation::flash:
                AddKeyFrames(sb, glyphGrid, L"Opacity",
                             {{0, 1}, {120, 0.15}, {240, 1}, {360, 0.15}, {480, 1}});
                break;
            case PlugAnimation::none:
                return nullptr;
        }
    } else {
        switch (s.unplugAnimation) {
            case UnplugAnimation::shake:
                AddKeyFrames(sb, t, L"TranslateX",
                             {{0, 0}, {70, -5}, {140, 5}, {210, -4}, {280, 4},
                              {350, -2}, {420, 2}, {490, 0}});
                break;
            case UnplugAnimation::drop:
                AddKeyFrames(sb, t, L"TranslateY", {{0, 0}, {150, 4}, {320, 0}});
                AddKeyFrames(sb, t, L"ScaleY", {{0, 1}, {150, 0.8}, {320, 1}});
                break;
            case UnplugAnimation::flash:
                AddKeyFrames(sb, glyphGrid, L"Opacity",
                             {{0, 1}, {120, 0.15}, {240, 1}, {360, 0.15}, {480, 1}});
                break;
            case UnplugAnimation::none:
                return nullptr;
        }
    }
    sb.FillBehavior(Anim::FillBehavior::Stop);
    return sb;
}

// Plays the plug-in or unplug animation. `thenUnplug` chains the unplug
// animation after the plug-in one (used for the preview).
void PlayChargerAnimation(BatteryIcon& icon,
                          UIElement const& glyphGrid,
                          bool pluggedIn,
                          bool thenUnplug) {
    StopStoryboard(icon.oneShot);
    StopStoryboard(icon.oneShot2);
    EnsureFxTransform(icon, glyphGrid);

    if (auto sb = BuildChargerAnimation(icon, glyphGrid, pluggedIn)) {
        sb.Begin();
        icon.oneShot = sb;
    }
    if (thenUnplug) {
        if (auto sb = BuildChargerAnimation(icon, glyphGrid, false)) {
            sb.BeginTime(winrt::box_value(ScaledMs(900))
                             .as<winrt::Windows::Foundation::IReference<
                                 winrt::Windows::Foundation::TimeSpan>>());
            sb.Begin();
            icon.oneShot2 = sb;
        }
    }
}

void StopLoop(BatteryIcon& icon) {
    StopStoryboard(icon.loop);
    if (icon.fillUpTimer) {
        icon.fillUpTimer.Stop();
        icon.fillUpTimer = nullptr;
    }
    icon.loopKind = kLoopNone;
    icon.loopTarget = nullptr;
}

// Fill glyph of the modern style for a level (0-10) in a given state.
wchar_t ModernFillGlyph(BatteryState state, int level) {
    if (level <= 0) {
        return 0;
    }
    if (level >= 3 && state == BatteryState::Charging) {
        return (wchar_t)(L'\xF8DC' + (level - 3));  // U+F8DC-F8E3 charging (3-10)
    }
    if (level >= 3 && state == BatteryState::PluggedIn) {
        return (wchar_t)(L'\xF8E5' + (level - 3));  // U+F8E5-F8EC plugged in (3-10)
    }
    return (wchar_t)(L'\xF8D0' + level);  // U+F8D1-F8DA discharging (1-10)
}

// "Filling up": the fill rises from the current level to full, holds, and
// starts over.
void FillUpTick(BatteryIcon& icon) {
    if (icon.dead || g_unloading) {
        return;
    }
    auto sysOutline = icon.sysOutline.get();
    auto sysFill = icon.sysFill.get();
    if (!sysOutline || !sysFill) {
        return;
    }

    try {
        const auto& s = g_settings;
        BatteryState state =
            StateFromOutlineGlyph(std::wstring(sysOutline.Text()));
        int percent = GetBatteryPercent();
        int baseLevel = percent >= 0 ? std::clamp((percent + 5) / 10, 0, 10)
                                     : LevelFromFillGlyph(sysFill.Text());
        if (s.style == IconStyle::apple) {
            // Smooth rise, 4% per tick, then a short hold at full.
            double real = percent >= 0 ? percent / 100.0 : baseLevel / 10.0;
            int rise = (int)std::ceil((1.0 - real) / 0.04);
            int steps = std::max(rise + 1 + 3, 5);
            icon.fillUpStep = (icon.fillUpStep + 1) % steps;
            ApplyAppleLevel(icon, std::min(1.0, real + icon.fillUpStep * 0.04));
            icon.appleKey.clear();  // the next regular update restores it
            return;
        }

        int steps = std::max((10 - baseLevel) + 3, 4);  // rise, brief hold
        icon.fillUpStep = (icon.fillUpStep + 1) % steps;
        int level = std::min(10, baseLevel + icon.fillUpStep);

        if (s.style == IconStyle::classic) {
            icon.classic.Text(winrt::hstring(
                std::wstring(1, (wchar_t)(kClassicCharging0 + level))));
        } else {
            wchar_t glyph = ModernFillGlyph(state, level);
            icon.fill.Text(glyph ? winrt::hstring(std::wstring(1, glyph))
                                 : winrt::hstring());
        }
    } catch (winrt::hresult_error const& e) {
        Wh_Log(L"Fill-up animation failed: %08X", (unsigned)e.code());
    }
}

void StartLoop(BatteryIcon& icon, int kind, UIElement const& target) {
    icon.loopKind = kind;
    icon.loopTarget = target;

    if (kind == kLoopFillUp) {
        BatteryIcon* iconPtr = &icon;
        icon.fillUpStep = 0;
        icon.fillUpTimer = DispatcherTimer();
        icon.fillUpTimer.Interval(
            ScaledMs(g_settings.style == IconStyle::apple ? 80 : 220));
        icon.fillUpTimer.Tick([iconPtr](IInspectable const&, IInspectable const&) {
            FillUpTick(*iconPtr);
        });
        icon.fillUpTimer.Start();
        return;
    }

    Anim::Storyboard sb;
    switch (kind) {
        case kLoopBreathing:
            AddKeyFrames(sb, target, L"Opacity", {{0, 1}, {1100, 0.35}});
            sb.AutoReverse(true);
            break;
        case kLoopLowPulse:
            AddKeyFrames(sb, target, L"Opacity", {{0, 1}, {800, 0.3}});
            sb.AutoReverse(true);
            break;
        case kLoopLowBlink:
            AddKeyFrames(sb, target, L"Opacity",
                         {{0, 1}, {380, 1}, {420, 0.1}, {760, 0.1}, {800, 1}});
            break;
    }
    sb.RepeatBehavior(Anim::RepeatBehaviorHelper::Forever());
    sb.Begin();
    icon.loop = sb;
}

void UpdateAnimations(BatteryIcon& icon,
                      BatteryState state,
                      int percent,
                      UIElement const& glyphGrid,
                      UIElement const& stackPanel,
                      bool classic,
                      bool apple,
                      bool textOnly,
                      bool inside) {
    const auto& s = g_settings;
    bool known = state != BatteryState::Unknown;
    bool connected = state == BatteryState::Charging ||
                     state == BatteryState::PluggedIn;

    // One-shot animation when the charger is plugged in or unplugged.
    if (known) {
        if (icon.hasLastState) {
            bool wasConnected = icon.lastState == BatteryState::Charging ||
                                icon.lastState == BatteryState::PluggedIn;
            if (connected != wasConnected) {
                PlayChargerAnimation(icon, glyphGrid, connected, false);
            }
        }
        icon.lastState = state;
        icon.hasLastState = true;
    }

    // Looping animation while charging or when the battery is low.
    int kind = kLoopNone;
    UIElement target{nullptr};
    if (known && connected &&
        s.chargingAnimation != ChargingAnimation::none) {
        bool fillUp = s.chargingAnimation == ChargingAnimation::fillUp &&
                      !textOnly && !inside;
        kind = fillUp ? kLoopFillUp : kLoopBreathing;
        if (textOnly) {
            target = icon.textRoot;
        } else if (apple) {
            target = icon.appleBody;
        } else if (classic) {
            target = icon.classic;
        } else if (inside) {
            target = icon.insideText;
        } else {
            target = icon.fill;
        }
    } else if (known && !connected && percent >= 0 &&
               percent <= s.lowThreshold &&
               s.lowAnimation != LowAnimation::none) {
        kind = s.lowAnimation == LowAnimation::blink ? kLoopLowBlink
                                                     : kLoopLowPulse;
        target = stackPanel;
    }

    if (kind != icon.loopKind || target != icon.loopTarget) {
        StopLoop(icon);
        if (kind != kLoopNone) {
            StartLoop(icon, kind, target);
        }
    }
}

