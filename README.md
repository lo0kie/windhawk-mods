# windhawk-mods

单一仓库承载多个独立 Windhawk mod。每个 mod 位于 `mods/<id>/`，采用模块化多头文件源码：

- `mods/<id>/module.json`：清单，包含 `id`、`name`、`upstream`、`entry`、`artifact`。
- `mods/<id>/src/mod.wh.cpp`：入口清单，仅由 `#include "..."` 组成；`src/` 下其余 `.h`、`.inc` 为拆分后的真实源码。
- `dist/<id>.wh.cpp`：由脚本递归合并 `src/` 生成的单文件 Windhawk 产物（位于根目录），供 Windhawk 编辑器使用，不提交到 Git。

## Mods

| ID | Version | Upstream |
| --- | --- | --- |
| `battery-icon-customizer` | 1.0 | https://github.com/LoneFaizaan/battery-icon-customizer |
| `windhawk-traffic-monitor` | 1.1.1 | https://github.com/lo0kie/windhawk-traffic-monitor |
| `taskbar-split-sort` | 1.2.0 | 本仓库原创，拆分思路基于 m417z 的 `taskbar-grouping`（GPLv3） |

上游致谢与许可证声明见 [NOTICE.md](NOTICE.md)。

## 使用

1. 安装 [Windhawk](https://windhawk.net/)（1.5 及以上）。
2. 打开 Windhawk → **Mods** → 右上角 `⋯` → **创建新 Mod**，输入表格中的 ID。
3. 清空编辑器模板，粘贴 `dist/<id>.wh.cpp` 的全部内容。
4. 点击 **编译 Mod**，通过后再点击 **安装**；在 Mods 列表中可调整设置或禁用/启用。

## 命令

```sh
python scripts/monorepo.py list          # 列出各 mod 的 id、版本、名称
python scripts/monorepo.py check         # 校验 module.json、Windhawk 元数据块、设置块及已有产物
python scripts/monorepo.py build [id]    # 合并 src/ 头文件生成根目录 dist/<id>.wh.cpp
python scripts/monorepo.py clean         # 删除根目录 dist/
```

`dist/` 为根目录构建产物，由 `.gitignore` 忽略；公共合并与元数据解析函数集中在 `scripts/common.py`。
