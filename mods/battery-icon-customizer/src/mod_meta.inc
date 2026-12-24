// ==WindhawkMod==
// @id              battery-icon-customizer
// @name            Taskbar Battery Icon Customizer
// @description     Restyle the Windows 11 taskbar battery icon with custom colors, percentage, styles and charging animations
// @version         1.0
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -lole32 -loleaut32 -lruntimeobject -lversion
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
Restyle the Windows 11 taskbar battery icon without coding.

Choose a look from Quick look (Apple iOS, classic, percentage only, or hidden)
and click Save settings; the taskbar updates immediately.

Extra options:
- Battery percentage next to the icon or inside it.
- Custom colors, fonts, icon size, spacing and vertical offset.
- Plug-in, unplug, charging and low-battery animations, with a preview on save.

Requires a Windows 11 build with the new colored battery icon (24H2 or later).
*/
// ==/WindhawkModReadme==
// ==WindhawkModSettings==
/*
- preset: windows
  $name: Quick look
  $name:zh-CN: 快速预设
  $description: "Pick a ready-made look in one click. Size and spacing options still apply."
  $description:zh-CN: "一键选择预设外观；大小与间距等选项仍生效。"
  $options:
  - windows: "Windows default"
  - windowsPercent: "Windows default + percentage"
  - apple: "Apple iOS - colored pill with the percentage inside"
  - appleMono: "Apple iOS - single-color pill"
  - classic: "Classic Windows 11 battery"
  - classicPercent: "Classic Windows 11 battery + percentage"
  - minimal: "Minimal - single color, percentage inside"
  - text: "Percentage only - just the number, no icon"
  - textPill: "Percentage only - number in a colored pill"
  $options:zh-CN:
  - windows: "Windows 默认"
  - windowsPercent: "Windows 默认 + 百分比"
  - apple: "Apple iOS - 彩色胶囊，数字在内"
  - appleMono: "Apple iOS - 单色胶囊"
  - classic: "经典 Windows 11 电池"
  - classicPercent: "经典 Windows 11 电池 + 百分比"
  - minimal: "极简 - 单色，数字在内"
  - text: "仅百分比 - 只显示数字，无图标"
  - textPill: "仅百分比 - 数字显示在彩色胶囊内"
- percentage:
  - position: none
    $name: Show battery percentage
    $name:zh-CN: 显示电池百分比
    $description: "Sets the display position; presets may override it."
    $description:zh-CN: "设置显示位置；快速预设可能覆盖此项。"
    $options:
    - none: "Off"
    - right: "Right of the icon"
    - left: "Left of the icon"
    - inside: "Inside the icon"
    $options:zh-CN:
    - none: "关闭"
    - right: "图标右侧"
    - left: "图标左侧"
    - inside: "图标内部"
  - fontSize: 12
    $name: "Text size - next to the icon"
    $name:zh-CN: 字号 - 图标旁
  - insideFontSize: 9
    $name: "Text size - inside the icon"
    $name:zh-CN: 字号 - 图标内
  - appleNumber: true
    $name: "Apple style - show the number inside the pill"
    $name:zh-CN: Apple 样式 - 在胶囊内显示数字
  - appleFontSize: 11
    $name: "Apple style - number size"
    $name:zh-CN: Apple 样式 - 数字大小
  - appleFont: ""
    $name: "Apple style - font"
    $name:zh-CN: Apple 样式 - 字体
    $description: "Font family name for the number inside the pill; empty uses the system font."
    $description:zh-CN: "胶囊内数字的字体字族名称；留空使用系统字体。"
  - bold: false
    $name: "Bold numbers"
    $name:zh-CN: 数字加粗
  - percentSign: true
    $name: "Show the % sign"
    $name:zh-CN: 显示 % 符号
    $description: "Only used when the percentage is next to the icon."
    $description:zh-CN: "仅在百分比显示在图标旁时生效。"
  - spacing: 3
    $name: "Space between icon and percentage (px)"
    $name:zh-CN: 图标与百分比间距（像素）
  $name: Battery percentage
  $name:zh-CN: 电池百分比
- textOnly:
  - fontSize: 13
    $name: "Text size"
    $name:zh-CN: 字号
  - weight: semibold
    $name: "Text weight"
    $name:zh-CN: 字重
    $options:
    - regular: "Regular"
    - semibold: "Semibold"
    - bold: "Bold"
    $options:zh-CN:
    - regular: "常规"
    - semibold: "半粗"
    - bold: "粗体"
  - font: Segoe UI Variable
    $name: "Font"
    $name:zh-CN: 字体
    $description: "Font family name, e.g. Microsoft YaHei UI."
    $description:zh-CN: "填写字体字族名称，例如 Microsoft YaHei UI。"
  - percentSign: true
    $name: "Show the % sign"
    $name:zh-CN: 显示 % 符号
  - chargingIcon: after
    $name: "Charging bolt"
    $name:zh-CN: 充电闪电
    $description: "Shown while the charger is plugged in."
    $description:zh-CN: "接通电源期间显示。"
    $options:
    - after: "After the number"
    - before: "Before the number"
    - none: "Don't show"
    $options:zh-CN:
    - after: "数字之后"
    - before: "数字之前"
    - none: "不显示"
  - background: none
    $name: "Background"
    $name:zh-CN: 背景
    $options:
    - none: "None - just the number"
    - pill: "Colored pill (number cut out)"
    - outline: "Outlined pill"
    $options:zh-CN:
    - none: "无 - 仅显示数字"
    - pill: "彩色胶囊（镂空数字）"
    - outline: "描边胶囊"
  - monochrome: false
    $name: "Monochrome number"
    $name:zh-CN: 单色数字
    $description: "Use the system text color for the number; the charging bolt keeps its status color."
    $description:zh-CN: "数字使用系统文字颜色；充电闪电仍保留状态色。"
  $name: Percentage-only style
  $name:zh-CN: 纯百分比样式
  $description: "Used when the icon is shown as a percentage only (Quick look \"Percentage only\"). Colors follow the system theme and charging state."
  $description:zh-CN: "仅在“快速预设”选择“仅百分比”时生效。颜色跟随系统主题与充电状态。"
- animations:
  - plugIn: bounce
    $name: "When the charger is plugged in"
    $name:zh-CN: 插入电源时
    $options:
    - none: "No animation"
    - bounce: "Bounce"
    - zoom: "Zoom in"
    - flash: "Flash"
    $options:zh-CN:
    - none: "无动画"
    - bounce: "弹跳"
    - zoom: "放大"
    - flash: "闪烁"
  - unplug: shake
    $name: "When the charger is unplugged"
    $name:zh-CN: 拔出电源时
    $options:
    - none: "No animation"
    - shake: "Shake"
    - drop: "Drop"
    - flash: "Flash"
    $options:zh-CN:
    - none: "无动画"
    - shake: "抖动"
    - drop: "掉落"
    - flash: "闪烁"
  - whileCharging: none
    $name: "While charging"
    $name:zh-CN: 充电过程中
    $options:
    - none: "No animation"
    - fillUp: "Filling up - the fill rises to full, then repeats"
    - breathing: "Breathing - the fill gently fades in and out"
    $options:zh-CN:
    - none: "无动画"
    - fillUp: "填充 - 电量逐渐充满后循环"
    - breathing: "呼吸 - 填充色渐隐渐现"
  - lowBattery: pulse
    $name: "When the battery is low"
    $name:zh-CN: 电量偏低时
    $description: "On battery, at or below 20%."
    $description:zh-CN: "使用电池且电量不高于 20% 时生效。"
    $options:
    - none: "No animation"
    - pulse: "Pulse"
    - blink: "Blink"
    $options:zh-CN:
    - none: "无动画"
    - pulse: "脉动"
    - blink: "闪烁"
  - speed: normal
    $name: "Animation speed"
    $name:zh-CN: 动画速度
    $options:
    - slow: "Slow"
    - normal: "Normal"
    - fast: "Fast"
    $options:zh-CN:
    - slow: "慢"
    - normal: "正常"
    - fast: "快"
  - preview: true
    $name: "Preview the charger animations when saving settings"
    $name:zh-CN: 保存设置时预览插拔动画
    $description: "Plays the plug-in and unplug animations once each time you click Save settings, so you can try them without unplugging."
    $description:zh-CN: "每次点击“保存设置”时各播放一次插入和拔出动画，便于预览。"
  $name: Animations
  $name:zh-CN: 动画
  $description: "These apply to every look, including Quick looks."
  $description:zh-CN: "适用于所有外观，包括快速预设。"
- size:
  - scale: 100
    $name: "Icon size (%)"
    $name:zh-CN: 图标大小（%）
    $description: "100 = normal size. Try 110-130 to make it bigger."
    $description:zh-CN: "100 为正常大小；可设为 110–130 放大。"
  - margin: 0
    $name: "Extra horizontal spacing (px)"
    $name:zh-CN: 水平间距（像素）
    $description: "Extra space on both sides; negative values bring icons closer together."
    $description:zh-CN: "图标左右两侧同时增加的间距；负值用于缩小间距。"
  - verticalOffset: 0
    $name: "Move up / down (px)"
    $name:zh-CN: 上下偏移（像素）
    $description: "Positive values move the icon down."
    $description:zh-CN: "正值向下移动。"
  $name: Size and spacing
  $name:zh-CN: 大小与间距
*/
// ==/WindhawkModSettings==
