# 清忆 · 内存优化(Deepseek v4.1 Flash)

[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

一个原生 Windows 托盘内存优化工具。不是“清理数字”的假优化：

- 真正调用 Windows `EmptyWorkingSet`，把暂不活跃进程的物理内存页移出工作集
- 可调用 `NtSetSystemInformation` 清理系统待机列表（强效清理，需要管理员）
- 显示优化前后**真实可用内存变化**
- 智能模式跳过当前前台程序，避免正在用的游戏/软件卡顿
- 常驻系统托盘，托盘图标实时显示内存占用

![概览](preview-overview.png)

![设置](preview-settings.png)

## 下载

- 直接下载：[清忆.exe](清忆.exe)（Windows 10/11 64 位，免安装）
- 完整发布包：在仓库右侧 **Releases** 中下载 `清忆-内存优化-1.0.0.zip`
- 如果 SmartScreen 提示未知发布者：点「更多信息」→「仍要运行」

## 功能

- **一键优化**：智能整理后台进程工作集，释放物理内存
- **强效清理**：整理所有可访问进程（含前台）、清理待机列表和系统文件缓存；系统缓存部分需要管理员权限
- **智能模式**：只跳过当前前台程序，后台窗口也会整理
- **自动优化**：内存高于阈值时按间隔自动执行，默认 82% / 20 分钟
- **实时托盘**：托盘图标显示内存环，悬停显示百分比和可用内存
- **托盘菜单**：立即优化、强效清理、自动优化、开机启动、设置、退出
- **进程占用 TOP 5**：看清内存被谁占用
- **优化记录**：保存最近 20 次真实结果
- **开机自启**：通过当前用户注册表启动，无需管理员
- **关闭到托盘**：关闭窗口不退出，持续监控

## 两种力度

- **立即优化（智能）**：只跳过当前前台程序，整理 8 MB 以上的后台进程。适合日常使用。
- **强效清理**：整理所有可访问进程（包括前台），并清理待机列表、系统文件缓存。会弹窗确认，可能让当前程序短暂卡顿；待机和缓存部分需要管理员。

强效清理不会结束进程、不会杀程序，但会让被清理的程序在重新操作时从磁盘读回页面，所以不要频繁使用。

## 优化原理（重要）

Windows 的内存“优化”不是凭空增加内存，而是把暂时不活跃的物理页移到待机列表/页面文件，让活跃程序获得更多物理内存。被移出的页面不会丢失，程序需要时 Windows 会自动调回。

因此：

- 适合在启动大型游戏、剪辑软件、虚拟机之前点一下
- 不适合每秒清理，也不建议频繁强效清理（会损失文件缓存）
- 不会提升 CPU、显卡性能，也不会让 16 GB 变成 32 GB
- 显示的“可用内存 +X MB”是实际测量值，可能因系统同时分配内存而波动

## 快速开始

1. 双击 `清忆.exe`。
2. 如果 SmartScreen 提示“未知发布者”，点“更多信息” → “仍要运行”。
3. 点「立即优化」即可；关闭窗口会留在托盘运行。
4. 需要更狠的力度：右键 `清忆.exe` → **以管理员身份运行**，再点「强效清理」。
5. 需要开机启动：设置 → 打开「开机自动启动」→ 保存设置。

托盘图标：

- **左键单击**：打开主界面
- **右键单击**：立即优化 / 强效清理 / 自动优化 / 开机启动 / 设置 / 退出
- **悬停**：查看内存百分比和可用内存

## 设置说明

| 设置 | 说明 |
| --- | --- |
| 启用自动优化 | 达到阈值后自动整理 |
| 触发阈值 | 默认 82%，可调 50–95% |
| 检查间隔 | 默认 20 分钟，可调 5–120 分钟 |
| 智能模式 | 跳过当前前台程序，避免卡顿 |
| 自动优化时清理待机列表 | 需要管理员；默认关闭，避免缓存频繁丢失 |
| 开机自动启动 | 当前用户 HKCU 启动项，非管理员即可 |
| 启动时最小化到托盘 | 登录后不弹窗 |
| 关闭窗口时最小化到托盘 | 关闭不退出 |

## 配置文件

优先保存到：

```text
%APPDATA%\QingYi\settings.ini
%APPDATA%\QingYi\history.tsv
```

如果该目录不可写（例如受限账户），会自动回退到 exe 同目录的 `QingYiData\`。

开机启动注册表位置：

```text
HKCU\Software\Microsoft\Windows\CurrentVersion\Run
值名：QingYiMemClean
```

## 卸载

1. 托盘右键 → 退出清忆。
2. 删除 `清忆.exe`。
3. 删除 `%APPDATA%\QingYi`（或 exe 旁边的 `QingYiData`）。
4. 如果开过开机启动，先在设置里关闭，或删除上面的注册表值。

## 从源码构建

需要 Windows 10/11 x64、MinGW-w64（g++ 和 windres）。无第三方运行库，静态链接 C++ 运行时（仍依赖 Windows 自带的 UCRT/GDI+）。

```powershell
windres app.rc -O coff -o build/app.res

g++ -std=c++20 -O2 -municode -mwindows -static -static-libgcc -static-libstdc++ `
  -DUNICODE -D_UNICODE -Isrc `
  src/main.cpp src/ui.cpp src/memory.cpp src/settings.cpp src/tray.cpp src/util.cpp `
  build/app.res -o dist/清忆.exe `
  -lgdiplus -lpsapi -lcomctl32 -lshell32 -ladvapi32 -luser32 -lgdi32 -lole32 -luuid
```

## 项目结构

```text
QingYi/
├─ 清忆.exe                 免安装主程序
├─ 使用说明.txt             给普通用户
├─ LICENSE                  MIT 许可证
├─ preview-overview.png     界面截图
├─ preview-settings.png     设置截图
├─ app.rc                   图标/版本/清单资源
├─ app.manifest             DPI、权限清单
├─ assets/qingyi.ico        应用图标
└─ src/
   ├─ main.cpp              窗口、消息循环、单实例、入口
   ├─ ui.cpp                GDI+ 界面、仪表盘、设置、记录
   ├─ memory.cpp            内存统计、工作集整理、待机列表清理
   ├─ settings.cpp          INI 配置、历史、开机启动
   ├─ tray.cpp              托盘图标、菜单、气泡通知
   └─ util.cpp              格式化、缩放辅助
```

## 许可证

本项目采用 **MIT License**，详见 [LICENSE](LICENSE)。

你可以自由使用、修改、分发、商用，只需保留版权声明和许可证文本。
Copyright (c) 2026 cm1401

## 版本

1.0.0
