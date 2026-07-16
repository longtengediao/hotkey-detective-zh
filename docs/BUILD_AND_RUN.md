# 构建与打包运行指南

> 注意：Hotkey Detective 是 **Windows-only** 程序，请在 Windows 上完成构建和打包。以下步骤基于当前代码逻辑整理。

## 1. 环境准备

- Windows 10 / Windows 11
- Visual Studio 2022（勾选“使用 C++ 的桌面开发”工作负载）
- CMake 3.17 或更高版本

## 2. 构建项目

本项目使用 CMake 生成 Visual Studio 工程。需要分别构建 **x64** 和 **x86** 两个版本。

### 2.1 构建 x64 版本

打开 **x64 Native Tools Command Prompt for VS 2022**，执行：

```cmd
cd hotkey-detective
mkdir build-x64
cd build-x64
cmake -A x64 ..
cmake --build . --config Release
```

构建产物大致位于：

- `build-x64/detective/Release/Hotkey Detective.exe`
- `build-x64/hook/Release/hook64.dll`

### 2.2 构建 x86 版本

打开 **x86 Native Tools Command Prompt for VS 2022**，执行：

```cmd
cd hotkey-detective
mkdir build-x86
cd build-x86
cmake -A Win32 ..
cmake --build . --config Release
```

构建产物大致位于：

- `build-x86/detective/Release/Hotkey Detective.exe`
- `build-x86/hook/Release/hook32.dll`
- `build-x86/helper/Release/HkdHelper32.exe`

## 3. 打包目录结构

当前代码里 x64 主程序会在**自身所在目录**下查找 `x86\HkdHelper32.exe`：

```cpp
// detective/src/Core.cpp
const std::wstring helperPath = dir + L"\\x86\\HkdHelper32.exe";
```

因此建议的发布目录结构如下：

```text
HotkeyDetective/
├── x64/
│   ├── Hotkey Detective.exe
│   └── hook64.dll
│   └── x86/                      # 当前代码查找的是这个相对路径
│       ├── HkdHelper32.exe
│       └── hook32.dll
└── x86/
    ├── Hotkey Detective.exe
    ├── HkdHelper32.exe
    └── hook32.dll
```

### 如果你想改成 README 描述的同级 x64/x86 结构

把 `detective/src/Core.cpp` 第 177 行：

```cpp
const std::wstring helperPath = dir + L"\\x86\\HkdHelper32.exe";
```

改为：

```cpp
const std::wstring helperPath = dir + L"\\..\\x86\\HkdHelper32.exe";
```

这样目录结构就可以保持简洁：

```text
HotkeyDetective/
├── x64/
│   ├── Hotkey Detective.exe
│   └── hook64.dll
└── x86/
    ├── Hotkey Detective.exe
    ├── HkdHelper32.exe
    └── hook32.dll
```

## 4. 运行程序

1. 找到 `x64/Hotkey Detective.exe`（64 位系统优先使用这个版本）。
2. 右键 → **以管理员身份运行**。
3. 程序窗口出现后，按下你想要排查的全局热键。
4. 如果 x64 版本找不到对应热键，再尝试运行 `x86/Hotkey Detective.exe`。

> 必须以管理员身份运行，否则程序无法把钩子 DLL 注入到所有进程中。

## 5. 切换中文/英文

打开程序窗口后，点击标题栏右键的系统菜单，选择：

- **English** — 切换为英文界面
- **中文（简体）** — 切换为中文界面

语言选择会保存到注册表：

```text
HKEY_CURRENT_USER\Software\HotkeyDetective\Language
```

下次启动时会自动使用上次选择的语言。

## 6. 常见问题

### 删除/移动程序时提示文件被占用

程序关闭后，注入到其他进程中的 DLL 可能仍未释放。若无法删除文件，重启系统即可。

### 列表中没有任何结果

- 确认以管理员身份运行。
- 同时尝试 x64 和 x86 版本。
- 确认按下的热键是**全局热键**（即使程序在后台也能触发）。
