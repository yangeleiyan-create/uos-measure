# 界面测量助手 · UOS Measure

面向 UOS 25 桌面的原生界面测量与截图标注工具，方便设计、开发和测试人员核对界面尺寸、间距并反馈视觉问题。

**当前发布为源码开发预览版。尚未提供可直接安装的 `.deb`，下载源码后需要在 UOS 上编译。**

[下载版本](https://github.com/yangeleiyan-create/uos-measure/releases) · [使用帮助](docs/help.html) · [反馈问题](https://github.com/yangeleiyan-create/uos-measure/issues)

## 功能

- 快速框选测量宽高，调整边缘、控制点或使用方向键微调，复制测量数值。
- 在同一张截图上切换快速测量与连续标注，保留已有内容和撤销记录。
- 添加多处尺寸、文字、箭头和取色信息，支持撤销、重做、复制或保存标注图片。
- 从原始截图读取 HEX / RGB 颜色，提供像素放大镜辅助定位。
- 系统托盘、全局快捷键、浅色／深色主题及持久化设置。

测量基于冻结的屏幕截图，不读取控件代码。默认按系统缩放换算尺寸，也可切换为截图像素；换算值不等于控件源码尺寸。复制数值后保留当前截图与选区，复制或保存标注图片后可以继续编辑。

## 平台与发布状态

目标平台为 **UOS 25、amd64、X11**，技术栈为 Qt6 + QML + DTK6 与 C++17。历史 UOS 真机和自动化验证记录见 [验收记录](docs/acceptance-2026-10-16.md)，仅代表记录中的版本与范围。本次源码发布未重新完成 UOS 构建及真机验收。

尚未验证 Wayland、其他 Linux 发行版、Windows 或 macOS。Mac 仅作为代码开发主机。

## 从源码构建

在 UOS 上准备 CMake 3.21+、C++17 编译器、Git，以及 Qt6 Quick / QuickControls2 / DBus / Widgets / Network / Test、DTK6 Core / Gui / Declarative / Widget、X11 和 Xcursor 开发依赖。DTK QML 运行模块与系统 Chameleon 样式也须可用；具体软件包以目标系统仓库为准。

```sh
git clone https://github.com/yangeleiyan-create/uos-measure.git
cd uos-measure
```

常规构建入口包含 UOS 设计静态审查。先恢复固定版本审查工具（[来源说明](docs/skill-source.md)）；下载后阅读工具脚本，再执行构建：

```sh
git clone https://github.com/shule1987/uos-design-skill.git .agents/skills/uos-design
git -C .agents/skills/uos-design checkout e47351ca6c3dcad18bcb13f9cc04dee27c2145b9
# 阅读 .agents/skills/uos-design/scripts/audit_uos_qml.sh 后继续
bash scripts/build.sh
bash scripts/validate.sh
./build/uos-measure
```

正式桌面运行需处于已登录的 X11 用户会话。通过 SSH 启动时，可使用 `bash scripts/run.sh` 继承当前用户的相关桌面会话变量。

`validate.sh` 运行独立的后端、标注和浅深色交互测试，使用 offscreen 平台与隔离配置；不能代替实际桌面的截图、系统托盘、快捷键、窗口层级、多屏和主题验收。首次下载本预览版请先完成构建与测试。

## 项目资料

- [需求与交付标准](docs/requirements.md)
- [开发和验证约定](docs/development.md)
- [原生工具栏适配](docs/native-toolbar-integration.md)
- [版本记录](CHANGELOG.md)
- [截图录屏组件来源](third_party/deepin-screen-recorder/README.md)
- [控制中心颜色组件来源](third_party/dde-control-center/README.md)

## 许可证

本项目以 **GPL-3.0-or-later** 发布，完整文本见 [LICENSE](LICENSE)。第三方代码和素材保留其原有版权声明、许可证与来源记录；其中包含 GPL-3.0-or-later 和 LGPL-3.0-or-later 内容，详见各 `third_party` 目录。
