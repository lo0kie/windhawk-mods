// ==WindhawkMod==
// @id              taskbar-split-sort
// @name            Taskbar Window Split & Sort
// @description     Show each window of the same app as a separate taskbar button; sorting uses native left-drag
// @version         1.2.0
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -lcomctl32 -lole32 -loleaut32 -lruntimeobject -lshlwapi -lshell32 -lversion
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# 任务栏窗口拆分与自由排序

同应用的多个窗口各占一个独立任务栏按钮，排序完全由 Windows 原生左键拖动完成。
挂钩 CTaskBand::v_WndProc (0x44A)、_HandleItemResolved、_UpdateItemIcon、
CTaskGroup::GetAppID 与 CompareStringOrdinal，按窗口句柄追加唯一 AppID 后缀；
不拦截指针事件，也不修改 TaskbarGlomLevel。

启用后需重新打开已运行的窗口（或重启 explorer.exe）；仅支持 Windows 11 x64。
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- ungroupWindows: true
  $name: 拆分同应用窗口
  $description: >-
    为每个运行中的窗口分配唯一 AppID 后缀，使同应用的多个窗口在任务栏中各占
    一个按钮，不再折叠在一起。排序由系统原生左键拖动完成。
- excludedPrograms: [none]
  $name: 排除的程序
  $description: >-
    保持默认分组行为的程序名、完整路径或 AppID，每项一个，例如 notepad.exe。
    保留 none 表示不排除任何程序。
- debugLog: false
  $name: 写入调试日志
  $description: >-
    开启后把窗口拆分事件写入 %TEMP%\taskbar-split-sort.log，用于排查问题。
    平时请保持关闭。
*/
// ==/WindhawkModSettings==
