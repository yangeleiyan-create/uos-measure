# 开发与验证约定

## 当前环境结论

2026-10-12 已通过 SSH 验证 UOS 25 Professional、x86_64、Deepin X11、Qt 6.8.0、DTK6 运行库与 DTK QML 模块。Qt6 与 DTK6 开发依赖已安装并完成原生项目构建。

当前已实现界面测量助手，验证入口和覆盖范围见 README。自动测试使用独立程序及隔离配置，不在用户桌面模拟输入。

## 预定迭代流程

1. 在 Mac 编写代码，源代码为唯一维护入口。
2. 用已配置的 SSH 别名连接 UOS，项目同步到独立目录；排除 `.git`、本地配置、个人数据和平台构建产物。
3. 在 UOS 上执行静态审查、CMake 配置与构建。
4. 从真实用户桌面启动，验证实际交互；普通 SSH 会话不自动提供正确的图形会话环境。
5. 留下真机运行证据和失败分支验证结果，再交付 `.deb`。

建立代码骨架时增加实际可执行的 `sync`、`build` 与 `validate` 入口，避免现在生成没有应用可验证的占位通过脚本。同步脚本默认不使用 `rsync --delete`。

## GitHub 准备

GitHub 仓库为 https://github.com/yangeleiyan-create/uos-measure 。用户已授权公开源码，并确认使用 GPL-3.0-or-later。首次公开版本为源码开发预览版，不包含安装包；后续 `.deb` 需在 UOS 构建、测试并完成真机验收后发布。

仅上传项目代码与项目文档；本地 SSH 参数、配置、桌面截图、构建产物、研究缓存和私人会话接续记录不公开。设计审查 skill 按 `docs/skill-source.md` 恢复，不随项目再分发。

### DTK Widget 开发依赖

原生菜单使用 Qt6 Widgets，“关于”直接使用 DTK Widget 的 DAboutDialog。标准开发环境需提供 `libdtk6widget-dev`，CMake 链接 `Dtk6::Widget`。若使用官方 deb 的隔离开发环境，将匹配的运行库和开发包解压到构建目录，然后用 `cmake -S . -B build -DCMAKE_PREFIX_PATH="$PWD/build/dependencies/root/usr"` 配置；不提交下载包或本机路径。隔离库仅用于该构建，部署前应按目标系统依赖完成打包验证。

## 原生设置页

设置窗口由 `AppService::showSettings` 复用 `DSettingsDialog`，以文本编辑器类的原生设置对话框为视觉基准。替换原因是原 QML Settings 模块与 Widgets 设置模块的默认导航、分组背景和字体层级不同；不通过手写 QML 样式近似 Widgets。

- 直接复用：DSettingsDialog、DSettingsWidgetFactory 的 checkbox / combobox / shortcut，内部 DBackgroundGroup、导航和恢复默认按钮。
- 组合适配：工厂没有可换行辅助说明类型，`note` 使用现有 DLabel，绑定 T7 / TextTips，不创建控件子类、不绘制背景。
- 数据：DSettings 仅作为界面适配模型，不设第二套持久化后端。写入仍经过 AppService::set 和 PreferenceStore，失败后回填原值；恢复默认仍经过 AppService::defaults。
- 快捷键：原生录入控件获得焦点时暂停全局快捷键；失焦、隐藏、窗口失活恢复注册。保留原冲突校验。
- 验收：BackendTests 覆盖实际原生对话框、设置双向同步和失败回填；InteractionTests 检查测量转入设置的业务调用。真机检查需覆盖浅色、深色、125% 缩放、导航滚动和快捷键录入。

## 主窗口原生勾选框

“按系统缩放换算尺寸（px）”按用户选定的文件管理器“显示预览”组件，使用系统 Chameleon 样式的 QWidget `QCheckBox`。DTK QML `D.CheckBox` 的指示图标与该 Widgets 控件不同，因此 `src/NativeCheckBox.h` 只负责将真实控件的原生子窗口嵌入现有 QQuickWindow；不绘制指示器、背景或鼠标状态，不增加业务设置模型。

适配层同步布局、可见性、启用状态及键盘焦点，将宿主窗口的激活和焦点信息传给原生 style option，复用现有 DGuiApplicationHelper 的 applicationPalette，并保留系统字体与 sizeHint。空格键转交原控件处理，Tab / Shift+Tab 接回现有 QML 焦点链。设置仍通过 `AppService::set` 和 `PreferenceStore` 保存，设置页修改后继续回填。

`InteractionTests::nativeLogicalCheckBox` 覆盖勾选切换、设置同步、原生与 QML 键盘路径、焦点转移、移动窗口和开始测量时隐藏。视觉验收在 UOS 25 X11 真机完成，分别检查浅色和深色下的未选、已选、悬停、按下与返回主窗口；离屏测试不作为视觉验收依据。

## 关闭操作选择

主窗口关闭时默认询问，复用 DTK `DialogWindow`、`RadioButton`、`ButtonGroup`、`CheckBox` 与 `Button`，按音乐应用的关闭选择组织操作。对照来源：[deepin-music CloseConfirmDialog.qml](https://github.com/linuxdeepin/deepin-music/blob/master/src/music-player/dialogs/CloseConfirmDialog.qml)。没有跨应用调用其私有窗口，也未复制音乐播放器的状态模型或绘制代码。

当前 UOS 25 / DTK6 的 `DialogButtonBox` ListView 将这组按钮压成细条，真机截图验证后使用音乐同类的等宽 DTK 按钮行；只做布局，不改按钮绘制。`closeChoiceFlow` 检查按钮有效高度，避免仅凭点击事件通过验收。

`closeAction` 由 PreferenceStore 单独保存：0 每次询问，1 最小化到系统托盘，2 退出。旧版 `stay` 不再决定关闭行为，升级后默认重新询问。仅确认“不再询问”才保存；取消、Esc、关闭弹窗不改变选择。设置中的“关闭主窗口时”可随时改回每次询问。托盘不可用时禁用托盘选项，并对旧的托盘偏好重新询问。退出仍经过标注丢弃确认；取消丢弃会保留标注并返回可见窗口。

确认退出统一调用 AppService::quitApplication，在完成标注确认后结束事件循环，避免 Qt.quit 再次触发关闭询问而阻止进程结束。
