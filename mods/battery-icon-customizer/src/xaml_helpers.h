////////////////////////////////////////////////////////////////////////////////
// XAML tree helpers

FrameworkElement EnumChildElements(
    DependencyObject element,
    std::function<bool(FrameworkElement)> enumCallback) {
    int childrenCount = Media::VisualTreeHelper::GetChildrenCount(element);
    for (int i = 0; i < childrenCount; i++) {
        auto child = Media::VisualTreeHelper::GetChild(element, i)
                         .try_as<FrameworkElement>();
        if (child && enumCallback(child)) {
            return child;
        }
    }
    return nullptr;
}

FrameworkElement FindChildByName(FrameworkElement element, PCWSTR name) {
    return EnumChildElements(element, [name](FrameworkElement child) {
        return child.Name() == name;
    });
}

FrameworkElement FindChildByClassName(FrameworkElement element,
                                      PCWSTR className) {
    return EnumChildElements(element, [className](FrameworkElement child) {
        return winrt::get_class_name(child) == className;
    });
}

FrameworkElement FindDescendantByClassName(FrameworkElement element,
                                           PCWSTR className,
                                           int maxDepth) {
    if (maxDepth <= 0) {
        return nullptr;
    }
    FrameworkElement found = nullptr;
    EnumChildElements(element, [&](FrameworkElement child) {
        if (winrt::get_class_name(child) == className) {
            found = child;
        } else {
            found = FindDescendantByClassName(child, className, maxDepth - 1);
        }
        return !!found;
    });
    return found;
}

FrameworkElement FindDescendantByName(FrameworkElement element,
                                      PCWSTR name,
                                      int maxDepth) {
    if (maxDepth <= 0) {
        return nullptr;
    }
    FrameworkElement found = nullptr;
    EnumChildElements(element, [&](FrameworkElement child) {
        if (child.Name() == name) {
            found = child;
        } else {
            found = FindDescendantByName(child, name, maxDepth - 1);
        }
        return !!found;
    });
    return found;
}

