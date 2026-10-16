# UOS 截图工具栏源码复用：最小集成验证

日期：2026-10-14

## 结论和边界

已将系统截图真实 ToolButton 源码、原始图标接入现有 QML 测量页面的交互测试，并在 UOS 25 / X11 / Qt 6.8 / DTK6 / 125% 缩放下验证真实鼠标输入。

本次交付是获确认的最小集成验证。正式应用的工具栏仍保持原实现；没有重启或清空正在运行的应用。本次不包含完整属性条、工具栏拖动、实时主题切换、多屏切换和正式替换验收。

## 源码证据

- 上游：https://github.com/linuxdeepin/deepin-screen-recorder
- 标签：6.6.33，与真机安装版本号一致；尚未证明发行包不存在额外补丁。
- 固定提交：91ccdd3b7a7a28a280f0b2acff113718a2a83674。
- 源码：src/widgets/toolbutton.h、src/widgets/toolbutton.cpp。
- 图标：assets/icons/texts/rectangle-normal_36px.svg、Arrow-normal_32px.svg、text_32px.svg、confirm_32px.svg。
- 本地副本：third_party/deepin-screen-recorder/，保持原路径。
- SOURCE.json 记录上游 Git blob 与本地 SHA-256；cursor-adaptation.patch 记录唯一行为适配。
- 保留上游 .reuse/dep5 和 GPL/LGPL 原始授权文本，没有擅自给整个应用指定许可证。正式发布前仍需明确整体许可证兼容安排。

## 复用与适配

| 部分 | 本轮做法 | 级别 |
| --- | --- | --- |
| 工具按钮、悬停、按下、选中、禁用绘制 | 使用上游 ToolButton 原始实现，未改 paintEvent | B |
| 四个图标 | 保留 SVG 原始字节，使用原 /icons/deepin/builtin/texts 资源路径及 DTK 图标引擎 | B |
| 浮层容器 | DTK DFloatingWidget；测试布局由适配代码组合 | A（容器），C（测试布局） |
| 工具切换、复制、历史 | 调用现有 QML 方法和 AnnotationSession，不另建模型 | A |
| 主工具栏整体、属性条、颜色圆点、字号滑杆 | 未接入，不能宣称已完成 L3 复用 | 后续阶段 |
| Tooltip | 暂用 Qt 内建提示，未接入上游 ToolTips | 非 L3 |

## 真机发现与处理

1. **窗口层级**：现有覆盖层使用 BypassWindowManagerHint。普通工具浮窗会被覆盖层遮挡，离屏测试发现不了。测试工具栏采用相同的绕过窗口管理器策略，建立 transient parent，并明确 raise。真实 X11 点击后已能切换工具。
2. **光标作用域**：上游 enterEvent 设置全局 overrideCursor，leaveEvent 不对称恢复。仅改为按钮自身 ArrowCursor，避免全局光标栈污染。连续十次进入/离开后 overrideCursor 仍为空。
3. **图标主题**：直接 QIcon(SVG 路径) 在暗色模式下仍为黑色。复用上游资源命名路径，并通过 DIconTheme::findQIcon 调用现有 DTK 引擎，SVG 不改色、不重绘。
4. **焦点与非活动态**：键盘焦点继续留在 QML 画布；工具栏不获取焦点。其 Inactive 色板使用当前 Active 主题角色，避免可操作按钮整体呈灰色。禁用角色保留。
5. **透明背景**：顶层 DFloatingWidget 开启 WA_TranslucentBackground，去除圆角外的方形不透明底板。

## 验证内容

新增 tests/InteractionTests.cpp 中 upstreamWidgetToolbarIntegration：

- 从快测进入连续标注，保留原有测量对象，截图捕获次数不增加。
- 通过真实 X11 鼠标点击上游箭头按钮，验证工具和按钮选中状态。
- 回到原 QML 画布绘制箭头，新建对象默认未选中。
- 点击原始确认图标触发现有复制图片动作；按钮松开复位，窗口继续显示，对象保持可编辑。
- 同一会话撤销、重做后数据还原。
- 禁用按钮不发出 clicked。
- 反复进出按钮不残留全局光标。
- 125% 下工具栏在 availableGeometry 范围内，避开任务栏。
- 深浅色分别截图检查普通、悬停、按下、选中和禁用态。

复制验证调用现有测试 CaptureStub，检查完整对象列表及会话行为；本探针不声称新增验证了实际 X11 剪贴板所有权。原有后端/导出测试保留。

## 修改范围

- CMakeLists.txt：上游代码和资源仅链接 measure-interaction-tests。
- tests/InteractionTests.cpp：新增混合窗口集成用例。
- third_party/deepin-screen-recorder/：上游最小源码、资源及可追溯记录。
- docs/upstream-toolbar-validation.md：本记录。
- 未修改 qml/Main.qml、src/AnnotationSession.h、src/Capture.h、正式应用入口。

## 后续正式替换范围

1. 将已验证的宿主窗口与动作桥接提取到一个必要的 C++ 适配器，生命周期跟随连续标注覆盖层，退出时必须隐藏/销毁。
2. 接入上游颜色与粗细/字号属性条的最小相关实现，替换 ConfigSettings 依赖为当前对象/默认样式接口，不引入截图软件整个 MainWindow。
3. 工具栏读当前工具和对象状态；绘制、选择、复制、退出和撤销只调用现有入口，避免两份业务状态。
4. 添加选择、取色、撤销/重做等尚未纳入本探针的动作，并逐项确认图标的真实来源。
5. 动态主题切换、多屏边界、原位文字输入焦点、退出确认层级，以及窗口隐藏/重开，必须在正式替换前完成真机验收。

## 截图说明

截图中的灰色背景来自现有测试用例的固定 Provider，用于稳定验证，不是把实际截图功能改成灰底。四按钮仅用于验证复用链路，不是最终工具栏布局。

## 最终运行结果

- UOS 目标机 scripts/build.sh：通过；设计审查无 findings。
- scripts/validate.sh：4/4 测试组通过，76.73 秒。
- X11 真机 upstreamWidgetToolbarIntegration：浅色、暗色均通过，实际 DPR=1.25。
- offscreen QT_SCALE_FACTOR=1.25：通过。
- 9 个源文件/资源/授权记录校验通过；除记录的光标适配和审查说明注释外，副本与上游一致。

已有环境诊断仍会出现：CMake 可选 XKB 检测及 DTK QML 扫描路径警告、离屏平台不支持 raise 的提示，部分运行出现 DTK MenuItem palette binding-loop 警告。本轮未修改这些既有模块；因此不宣称应用日志零警告。macOS 自带旧 Bash 执行设计审查出现数组兼容错误，最终审查以 UOS 上正常完成的脚本结果为准。

复现（UOS 项目根目录）：

```sh
bash scripts/build.sh
bash scripts/validate.sh
# 在 UOS 图形会话的终端运行；浅色
QT_QPA_PLATFORM=dxcb MEASURE_NATIVE_TOOLBAR_PROBE=1 MEASURE_TEST_ARTIFACTS=/tmp/uos-upstream-probe build/measure-interaction-tests upstreamWidgetToolbarIntegration
# 暗色
QT_QPA_PLATFORM=dxcb MEASURE_NATIVE_TOOLBAR_PROBE=1 MEASURE_TEST_DARK=1 MEASURE_TEST_ARTIFACTS=/tmp/uos-upstream-probe build/measure-interaction-tests upstreamWidgetToolbarIntegration
```
