# 系统截图工具栏源码复用

上游：https://github.com/linuxdeepin/deepin-screen-recorder ，标签 6.6.33，提交 91ccdd3b7a7a28a280f0b2acff113718a2a83674。

正式应用与交互测试共同链接 inspection-toolbar 静态目标。

- ToolButton：保留 paintEvent 和按钮状态实现；仅将全局光标 override 改为局部 widget cursor，及审查说明注释。
- ColorToolWidget：保留颜色按钮和双排布局。移除系统截图 ConfigSettings、Utils 日志/辅助函数依赖；颜色枚举和数值沿用 BaseUtils；选择由现有标注模型同步，setColor 不模拟点击。补丁文件记录差异。
- ShotToolWidget.cpp：保存上游原文件作为属性条抽取来源，不编译整个类。InspectionToolbar.cpp 中字号滑杆与粗细按钮组抽取自 initTextLabel/initThicknessLabel；替换配置回调，避免带入 MainWindow 和马赛克功能。
- SVG：原始字节保持不变，沿用 builtin/texts 与 color_pen 资源路径。选择、取色、撤销/重做、删除、复制内容使用现有系统图标主题；不宣称这些是系统截图自带的对应工具。
- DFloatingWidget、DComboBox、DSlider、DCheckBox、DVerticalLine 使用公开 DTK 控件。Tooltip 使用 Qt 原生提示；未移植上游完整 ToolBarWidget 和 ToolTips。

SOURCE.json 记录来源 Git blob 与本地 SHA-256。源码 GPL-3.0-or-later，SVG 以该标签 .reuse/dep5 的 LGPL-3.0-or-later 为依据，保留原授权文本。本目录不决定整个应用的最终发布许可证。

## 独立属性浮条

主工具条与属性条分别使用公开 DTK `DFloatingWidget`。背景配置参考上游提交 `8466493cacaeabc3aad840f671a346a5202207a3` 的 `src/widgets/toolbar.cpp`（`ToolBarWidget`）与 `src/widgets/sidebar.cpp`（`SideBarWidget::initSideBarWidget`）：GaussianBlur、半径 30、浅色遮罩 F7F7F7/153、深色遮罩 000000/76。由于本应用是独立 Widgets 窗口叠加 QML 画布，混合模式沿用 `InWidgetBlend`，通过 `setSourceImage` 使用 Capture 已有截图作为背景源；不宣称移植了整个上游浮条类。按钮、颜色和业务回调继续沿用上述来源。

## 保存入口（2026-10-15）

保存按钮 `SaveButton`、菜单 `SaveMenuManager` 与 `save_32px.svg`、`dropdown_32px.svg` 均取得自上述 **6.6.33 固定提交**，下载内容的 Git blob 已与该提交树核对。`save-adapter.patch` 记录适配：移除截图程序日志依赖；将 ConfigSettings 调用替换为宿主传入的 PreferenceStore 配置映射与持久化回调；使用上游对应的中文菜单文案。保留按钮分区、绘制、悬停/按下、菜单互斥和位置状态实现，SVG 原字节不变。

宿主在鼠标释放完成后排队执行保存，避免原生文件窗口嵌套事件循环让按钮滞留按下态。文件窗口调用公开 `DFileDialog::getSaveFileName`，经 UOS Qt 平台主题使用文件管理器原生保存窗口，不移植文件管理器页面。
