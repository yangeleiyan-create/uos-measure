# UOS Desktop App

面向 UOS 25 的原生界面测量助手。当前开发验证版支持静态屏幕捕获、矩形尺寸、水平/垂直间距、矩形移动与边缘调整，以及复制数值。

开发方式：Mac 编写代码 → SSH / rsync 同步到 UOS → UOS 编译与运行 → 真机交互验证。

技术方向：Qt6、QML、DTK6，按需增加 C++ 业务后端；CMake 构建；最终提供可安装的 amd64 `.deb`。

## 当前内容

- `docs/requirements.md`：固定需求和交付标准。
- `docs/product-options.md`：选题比较与首选 MVP 范围。
- `docs/competitive-research.md`：UOS 本机与同类应用调查、差异化假设。
- `docs/clipboard-reuse-research.md`：高级剪贴板的 GitHub 参考项目与 UOS 技术验证。
- `docs/高级剪贴板转换助手-开发方案.md`：项目背景、需求、交互、前后端与验收方案。
- `docs/屏幕尺子-GitHub调研与开发方案.md`：屏幕尺子参考项目、首版交互、技术路线与验收方案。
- `docs/屏幕尺子-开发环境与SSH联调指南.md`：实机环境检查、安装前置条件、工具与联调步骤。
- `docs/DTK开发环境安装验证记录.md`：DTK 安装版本及最小 CMake/Qt/DTK 编译验证结果。
- `docs/development.md`：远程开发、验证与 GitHub 准备说明。
- `docs/skill-source.md`：UOS skill 来源与版本。
- `AGENTS.md`：后续 AI 开发需要遵守的项目约定。

## 实现与验证状态

支持矩形尺寸、水平／垂直间距、拖动和方向键微调、局部放大镜、保留多条标注、复制数值与标注截图；支持托盘入口、快捷键和设置。测量基于冻结的屏幕截图，不读取控件代码。屏幕像素与缩放换算值分开选择，换算值不等于控件源码尺寸。

业务 QML 负责输入和 DTK 展示，Capture 负责捕获与标注导出，AnnotationLayout 提供共享的标注排布，PreferenceStore 负责配置校验与持久化，DesktopShortcut / AppService 负责桌面集成。未增加独立服务、网络后端或多阶段状态机。

自动放大镜默认开启：停留约 250 毫秒出现，小幅移动保持，快速移动隐藏，拖动时持续显示，松开后收起；测量结果仅在端点及边线附近触发。设置中可以关闭，右键仍可选择持续显示。

主菜单直接使用 DTK 的菜单、分隔线和主题子菜单，补齐帮助与关于。关于复用 `D.AboutDialog`，版本来自 CMake；本地帮助随应用打包，离线可用。设置使用 `Settings.SettingsDialog` 和 `D.KeySequenceEdit`，录入时临时暂停全局快捷键，离开录入或关闭设置后恢复；不支持的组合与冲突保留原设置。

## 构建与自动测试

在具备 Qt6、Qt6 Test、DTK6、X11 和 libxcursor-dev 开发依赖的 UOS 上执行：

```sh
bash scripts/build.sh
bash scripts/validate.sh
./build/uos-measure
```

`build.sh` 先执行 UOS skill 静态审查，skill 的恢复方法见 `docs/skill-source.md`。`validate.sh` 构建独立的后端和交互测试程序，使用 offscreen 平台、关闭 X11 DISPLAY，并使用测试专属配置目录；不操作用户的桌面。正式程序拒绝旧的 `--self-test` 参数，以防旧自测影响真实快捷键、配置和剪贴板。

可选生成隔离截图：

```sh
MEASURE_TEST_ARTIFACTS="$PWD/build/visuals" ctest --test-dir build --output-on-failure
```

自动测试覆盖测量方向、空拖动、移动和角点微调、放大镜显隐、重复入口、托盘入口、失败恢复、125%／200% 像素换算、标注溢出、配置损坏、配置保存失败及开机启动回滚。offscreen 截图用于检查主题与布局，不能代替 X11 窗口管理器和多屏真机验收。真实焦点恢复、系统托盘、屏幕热插拔与缩放变化仍需要在真实桌面人工确认；安装包尚未交付。
