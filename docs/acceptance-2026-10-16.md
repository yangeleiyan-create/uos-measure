# 验收复测记录（2026-10-16）

## 结论

**本轮未通过整体验收。** 构建和静态审查通过，文字编辑等定向用例通过；完整自动回归及真实 X11 测试各发现一处不稳定结果，仍需归因，不以单次重试通过覆盖首次失败。

范围：既有快测、连续标注、文字编辑、工具栏、主题、保存恢复、退出保护与原图导出。依据 docs/requirements.md、AGENTS.md、原生工具栏记录及前一会话测试清单。没有实施新功能或修改业务/测试源码。

## 环境与版本

- UOS 25 / X11 / Qt6 / DTK6，真实桌面 1920×1080、125% 缩放；核对实际 DTK 和 settings qmldir。
- 本地与远端 Main.qml、InspectionToolbar.cpp、InteractionTests.cpp 的 SHA-256 一致。这里只核对关键文件，未声称逐文件全仓一致。
- 运行程序 PID 在测试前后相同，原有快测选框仍在；没有重启或主动清空用户会话。
- 自动回归为 offscreen、software backend、隔离配置；X11 定向测试使用独立测试程序和配置。测试会使用剪贴板和短暂占用桌面鼠标/焦点。
- 独立程序部分服务为替身，详见下表；不把测试窗口中的灰色固定背景当成真实截图功能异常。

## 执行结果

| 检查 | 本轮结果 | 证据边界 |
| --- | --- | --- |
| scripts/build.sh | 通过，静态审查 no findings | 有既有 XKB / QML 扫描警告，不宣称零警告 |
| scripts/validate.sh | 3/4 组通过，90.78 秒 | 深色 interaction-dark 失败，见问题 2 |
| 完整回归细分 | annotations 10 passed；backend 36 passed/1 skipped；light 53 passed/3 skipped；dark 52 passed/1 failed/3 skipped | 含初始化/清理及重复主题执行，不是独立业务场景总数 |
| X11 浅色定向 | 12 个业务用例中 11 通过、1 失败；框架含初始化清理为 13 passed/1 failed | 保存恢复用例失败，见问题 1 |
| X11 深色定向 | 同上，11 个业务用例通过、保存恢复失败 | 不把 offscreen 结果当作这两轮 X11 证据 |
| 原生 Widgets 设置、颜色、吸管光标、退出确认 | 浅/深各 4 个业务用例通过，框架各 6 passed | 使用真实 AppService/DTK 控件及隔离偏好；不是在用户当前会话里修改设置 |
| 菜单主题定向复测 | offscreen 单独一次、重复两次和真实 X11 一次均通过 | 仍保留完整回归中的失败，需排查时序/跨用例影响 |
| 剪贴板独立读取 | 导出测试退出后，另一进程成功读出 1920×1080 图片 | 已查看图片，含数值和单位，没有测试工具栏/选中控制点；未验证办公/聊天应用实际粘贴 |

X11 浅深色均通过的业务用例：upstreamWidgetToolbarIntegration、nativeToolbarTooltips、nativeToolbarProperties、selectedTextStyleIsIsolated、textToolMovesAndReopens、inspectionMigrationAndDrawing、inspectionMoveUndoAndCopy、inspectionExitProtection、shortcutAfterCopyClearsPaint、rectangleStyleExport、nativeCaptureAndExport。

## 问题 1：保存后返回继续绘制的原生用例不稳定

位置：tests/InteractionTests.cpp 的 inspectionSavePreservesSession，当前第 441 行。

步骤：进入标注 → 取消/模拟失败保存 → 成功保存 → 打开保存位置 → 返回同一会话 → 切换矩形并新增 → 检查 dirty。

结果：浅色、深色以及一次单独浅色复测均在新增后 `annotations.dirty()` 为 false；开启 QtTest `-vs` 详细信号日志后通过。没有修改代码来使其通过。

判断：存在受时序影响的不稳定行为。当前断言不足以区分“返回后绘制事件未完整送达/新对象未建立”和“新对象已建立但 dirty 错误”；也不能据此断言保存内容丢失。该测试的文件选择、保存和打开文件夹使用 Service/Capture 替身，不是原生文件窗口端到端失败证据。

下一步：补充对象数、画布 active/focus、鼠标按下/释放、窗口显隐和工具状态诊断；分别检查恢复后的输入就绪与测试等待条件，再判定业务修复或测试同步修复。不能只增加任意 sleep 后宣布问题解决。

## 问题 2：完整深色回归的菜单主题检查失败一次

位置：tests/InteractionTests.cpp 的 measurementMenuFollowsThemeChanges，当前第 145 行。

结果：完整 interaction-dark 回归中，菜单截图采样亮度不符合预期；单独 offscreen 复测、同进程重复用例及真实 X11 下循环浅深色均通过，截图中菜单浅深主题可辨。

判断：尚不能确认实际产品主题错误。此用例固定等待后采样截图，需排查主题/动画完成时机、截图读取与前序用例影响。保留首次失败，不将后续通过视为已修复。

## 视觉检查与未覆盖

查看了真实 X11 浅深工具栏与属性条、设置页和退出确认截图，以及标注导出、offscreen 菜单截图。所查看场景未见文字/控件重叠或属性条内容互相覆盖；窗口均使用已有 DTK 路径。导出圆角标签可见。

本轮未实际操作中文输入法候选/选词；文字用例通过设置文本验证对象编辑，不代表中文 IME 端到端通过。保存成功/取消/失败有模型与文件后端覆盖，但没有在正式应用中操作原生文件窗口完成一轮完整保存。未测试多屏、其他缩放、屏幕热插拔、锁屏恢复、磁盘写满和安装包。

此前确认的文字完成提示过时、设置失败提示位置问题仍保留；本轮没有顺手修改。非破坏性裁切及其他未开发功能不列为测试通过。

## 本地证据

完整日志和截图保存在本机被 Git 忽略的 `.local/acceptance-20261016/`，不将桌面截图和用户数据加入提交：

- uos-acceptance-build-20261016.log、uos-acceptance-tests-20261016.log、ctest-details.log。
- uos-acceptance-native-light.log、uos-acceptance-native-dark.log、uos-acceptance-save-retry.log、uos-acceptance-save-diagnostic.log。
- uos-acceptance-theme-retry.log、uos-acceptance-theme-repeat.log、uos-acceptance-theme-native.log。
- uos-acceptance-backend-light.log、uos-acceptance-backend-dark.log。
- native-light/、native-dark/、backend-light/、backend-dark/、offscreen/、menu-native/ 的截图，以及 before.png、after.png、clipboard.png。

复现入口为既有 scripts/build.sh、scripts/validate.sh；X11 额外执行上述命名的 measure-interaction-tests / measure-backend-tests 用例，设置 QT_QPA_PLATFORM=dxcb、MEASURE_NATIVE_TOOLBAR_PROBE=1、MEASURE_TEST_ARTIFACTS 和隔离配置目录，深色使用 MEASURE_TEST_DARK=1。图形会话参数只从本机配置继承，不记录在此文档。


## 后续定位与修正（2026-10-16）

本节更新前述两个问题的原因；前面的首次失败记录保留。

- 菜单主题测试：DTK 的应用主题还通过 DConfig 保存，单独隔离 XDG_CONFIG_HOME 不足以隔离它。两个测试程序在 QApplication 创建前设置 DontSaveApplicationTheme，避免测试写入桌面会话的主题记录。菜单检查改为等待打开、背景对象创建和主题帧实际渲染，并避开阴影及文字采样；未修改产品菜单绘制。
- 保存后继续绘制：补充对象数和 focusWindowChanged 诊断后，失败时没有新增对象，不能归因于 dirty 或撤销栈。测试在保存对话框结束、工具栏尚未通过 Qt.callLater 重新显示时直接发送 QWidget 模拟点击；原生桌面还存在用户原有覆盖层。修正为等待按钮可见，原生路径使用真实鼠标点击保存、返回与拖动，并等待画布自身取得焦点。isActive 不能替代对实际 focusWindow 的检查。保留对象数、原标注、截图次数、dirty 和撤销恢复断言。
- 补齐上述测试同步后，原生重复测试仍有失败，因而没有将它们当作完整修复。最终在既有 InspectionToolbar 中调整返回顺序：隐藏主窗口后，异步检查 X11 窗口管理器的 _NET_ACTIVE_WINDOW，待其处理主窗口隐藏后再显示和激活画布，避免窗口管理器稍后的焦点回退取消第一笔拖动。每 10ms 检查一次，最长 1 秒后回退到原有显示激活方式，不阻塞 UI 等待；连接和定时器随窗口销毁释放。
- QML 返回入口调用该方法，既有按钮增加 objectName 供测试定位；未新增 UI 组件或标注状态。没有修改 AnnotationSession、保存数据、鼠标取消和撤销逻辑。原生测试只等待画布焦点，不在等待中强制激活它。
- 排查中试验过调整失活时取消拖动的处理及新增取消测试，未能解决原生问题，已撤回。

窗口顺序修正前，真实文件窗口验证使用独立 QA 进程，复用正式业务对象、资源与 QML，仅隔离单实例标识、偏好并输出对象计数。完成取消保存、成功写入、打开所在文件夹、点击返回标注、新增矩形、Ctrl+Z 撤销。日志显示对象 1 → 保存后 dirty=false → 返回新增后对象 2、dirty=true → 撤销后对象 1、dirty=false；期间只有一次截图捕获。已查看原生文件窗口、返回主窗口、返回后的双矩形截图，原矩形保留。原生文件窗口及文件管理器主题由系统进程决定；这轮手工流程为深色，不能据此声称浅深色原生文件窗口均验收。

新增证据在被 Git 忽略的 `.local/fix-20261016/`，包括压力测试日志、完整回归日志和原生流程截图。未重启用户正在使用的原实例；测试期间临时隐藏其覆盖层，测试结束恢复显示。

### 修复版最终结果

- 静态设计审查、UOS 构建通过；scripts/validate.sh 四组全部通过，0 failed，81.35 秒。
- 真实 X11 中，保存后返回并继续绘制用例：浅色 20/20、深色 20/20；菜单主题用例：浅色 20/20、深色 20/20。每组在同一测试进程内重复 20 次，原生桌面测试串行运行。QtTest 每组另计初始化和清理，日志为 22 passed、0 failed。
- 修复版重新完成真实保存窗口写入、打开文件夹、返回、新增和撤销；再次确认对象数 1 → 2 → 1，dirty 为 false → true → false，只有一次捕获。final-dialog.png、final-return.png 及 native-final.log 为本轮证据；已检查截图。
- 这轮是上述缺陷的定向验收，不替代前文列出的中文输入法、多屏、缩放及其他未覆盖事项。运行中的用户原实例保留，修复版可执行文件已构建，下一次启动生效。
