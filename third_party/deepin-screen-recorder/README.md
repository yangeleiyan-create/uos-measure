# 系统截图工具栏源码复用

上游：https://github.com/linuxdeepin/deepin-screen-recorder ，标签 6.6.33，提交 91ccdd3b7a7a28a280f0b2acff113718a2a83674。

正式应用与交互测试共同链接 inspection-toolbar 静态目标。

- ToolButton：保留 paintEvent 和按钮状态实现；将全局光标 override 改为局部 widget cursor；带文字的 MenuButtonPopup 展开态继续交给原生 CC_ToolButton 绘制，保留下拉箭头及文字布局。
- ColorToolWidget：保留颜色按钮和双排布局。移除系统截图 ConfigSettings、Utils 日志/辅助函数依赖；颜色枚举和数值沿用 BaseUtils；选择由现有标注模型同步，setColor 不模拟点击。补丁文件记录差异。
- ShotToolWidget.cpp：保存上游原文件作为属性条抽取来源，不编译整个类。InspectionToolbar.cpp 中字号滑杆与粗细按钮组抽取自 initTextLabel/initThicknessLabel；替换配置回调，避免带入 MainWindow 和马赛克功能。
- SVG：原始字节保持不变，沿用 builtin/texts 与 color_pen 资源路径。选择、取色、撤销/重做、删除、复制内容使用现有系统图标主题；不宣称这些是系统截图自带的对应工具。
- DFloatingWidget、DComboBox、DSlider、DCheckBox、DVerticalLine 使用公开 DTK 控件。工具栏提示直接使用 6.6.39 的 ToolTips，移除录屏日志依赖。InspectionToolbar 负责悬停计时与浮窗生命周期，并沿用上游 HintFilter 的定位。未移植上游完整 ToolBarWidget。

SOURCE.json 记录来源 Git blob 与本地 SHA-256。源码 GPL-3.0-or-later，SVG 以该标签 .reuse/dep5 的 LGPL-3.0-or-later 为依据，保留原授权文本。本目录不决定整个应用的最终发布许可证。

## 独立属性浮条

主工具条与属性条分别使用公开 DTK `DFloatingWidget`。背景配置参考上游提交 `8466493cacaeabc3aad840f671a346a5202207a3` 的 `src/widgets/toolbar.cpp`（`ToolBarWidget`）与 `src/widgets/sidebar.cpp`（`SideBarWidget::initSideBarWidget`）：GaussianBlur、半径 30、浅色遮罩 F7F7F7/153、深色遮罩 000000/76。由于本应用是独立 Widgets 窗口叠加 QML 画布，混合模式沿用 `InWidgetBlend`，通过 `setSourceImage` 使用 Capture 已有截图作为背景源；不宣称移植了整个上游浮条类。按钮、颜色和业务回调继续沿用上述来源。

## 保存入口（2026-10-15）

保存按钮 `SaveButton`、菜单 `SaveMenuManager` 与 `save_32px.svg`、`dropdown_32px.svg` 均取得自上述 **6.6.33 固定提交**，下载内容的 Git blob 已与该提交树核对。`save-adapter.patch` 记录适配：移除截图程序日志依赖；将 ConfigSettings 调用替换为宿主传入的 PreferenceStore 配置映射与持久化回调；使用上游对应的中文菜单文案。保留按钮分区、绘制、悬停/按下、菜单互斥和位置状态实现，SVG 原字节不变。

宿主在鼠标释放完成后排队执行保存，避免原生文件窗口嵌套事件循环让按钮滞留按下态。文件窗口调用公开 `DFileDialog::getSaveFileName`，经 UOS Qt 平台主题使用文件管理器原生保存窗口，不移植文件管理器页面。


## 2026-10-27：按华为实机 6.6.39 复用底座

`src/widgets/toolbar.h/.cpp` 现在编译进 inspection-toolbar，移植自截图录屏 6.6.39 的 `ToolBarWidget` 底座构造与布局；固定提交为 `1b34a5d70a8d237d7e2a72a09ff7f66bf18be64c`。保留原有 DFloatingWidget、GaussianBlur、半径 30、InWidgetBlend、浅深色遮罩、68 高度与零纵向布局边距。属性浮条的水平边距取同版本 SideBarWidget。宿主仍使用原截图作为冻结背景源。

适配仅移出录屏 MainWindow/SubToolWidget 业务依赖，让既有 InspectionToolbar 提供按钮与动作，并由既有主题状态传入浅深色。没有新增 paintEvent、DFrame 或额外阴影效果；不宣称移植了录屏业务或未修改的完整 ToolBar 类。按钮点击区域沿用截图录屏的 36×36，测量助手的功能图标使用用户提供的 16×16 SVG。来源、适配范围及本地校验值见 SOURCE.json 的 toolbarBaseAdaptation。

测量单位按钮按用户指定采用 6px 内边距、4px 文字与箭头间距；文字由原生 style 绘制；下拉箭头采用用户提供的 assets/icons/unit-arrow-down.svg，保留原始 16×16 画布与路径，按 palette 着色；紧凑适配只对 compactMenuSpacing 按钮启用。

保存图标按用户提供的“下载备份.svg”替换，保存区域图标绘制尺寸由上游 24px 调整为 16px，保留原分区与点击范围。深色素材只调整前景色。

保存按钮右侧使用用户提供的“下拉.svg”，按原素材 10×10 绘制，深色仅调整前景色，保留上游点击分区。
