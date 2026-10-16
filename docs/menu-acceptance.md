# 主菜单要求与复用路径

主菜单顺序：设置、主题、一条原生分隔线、帮助、关于、退出。帮助、关于、退出之间不增加分隔线。主题子菜单顺序：浅色、深色、跟随系统，互斥勾选并保存。

用户确认以联想上计算器的实际菜单为视觉基准。计算器使用 Qt6 Widgets、DTK Widget 和 Chameleon 样式；对应 DTK 6.7.37 的 DTitlebar 主菜单与主题子菜单使用 QMenu、QActionGroup。项目本身已有 QApplication、Qt6::Widgets 和托盘 QMenu，无需增加 UI 技术栈或控件库。

- qml/Main.qml 保留 D.TitleBar，menu 中的 QtObject 仅适配其 popup、close、visible 和 closePolicy 调用接口，不绘制控件。
- src/AppService.h 直接组合 QMenu 和 QActionGroup；主菜单与托盘复用设置、帮助、关于、退出 QAction。主题通过现有 set、refresh 和 PreferenceStore 保存与同步。
- 两级菜单沿用系统样式的字体、字号、字重、间距、圆角、颜色、勾选、箭头和悬停效果，不设置 stylesheet、固定尺寸或绘制背景。
- 原生 QMenu 负责悬停展开、键盘、关闭和屏幕避让；移除原先 QML Popup.Window 背景覆盖、parent 重挂接和 MenuPopup::fit 补丁。
- 测量覆盖层的右键菜单不在此次修改范围。

## 验收

- BackendTests 的 nativeMenuActionsAndTheme 验证菜单分组、实际动作信号、主题互斥和持久化。
- nativeMenuPopupGeometry 通过真实 AppService 的菜单验证鼠标悬停展开、四种屏幕位置、完整显示、Esc、重复打开和窗口移动。
- 保留原有后端及浅色、深色 QML 交互回归测试。
- UOS 真机对照计算器，检查两级菜单浅色、深色和选中样式；验证真实标题栏入口、点击菜单外关闭、设置/帮助/关于和退出。

参考：https://github.com/linuxdeepin/dtkwidget/blob/6.7.37/src/widgets/dtitlebar.cpp

## 关于窗口

“关于”入口复用 Dtk::Widget::DAboutDialog，替换原 QML D.AboutDialog。只设置应用图标、名称、版本、描述、帮助链接；保留组件默认字体、字重、间距、布局和致谢。窗口标题和内容标题均留空，与计算器默认布局一致；仅设置无障碍名称“关于”。窗口按需创建并复用，关联主窗口，测量过程中不打开。

nativeAboutUsesDtkAndReopens 验证真实 DTK 类型、业务信息、父窗口、Esc 和重复打开；QML 交互测试验证入口与测量保护。真机并排截图对比计算器。
