# 控制中心自定义颜色组件

来源：https://github.com/linuxdeepin/dde-control-center/tree/6.1.89/src/plugin-personalization/qml

以真机安装的 dde-control-center 6.1.89 对照，同名 tag 的 DccColorDialog.qml 与 DccSaturationLightnessPicker.qml。上游 WallpaperPage.qml 使用 Popup.Item，宽 274、高 322，居中显示。不是公共 DTK DColorDialog，也不调用控制中心的壁纸业务接口。

upstream/ 保留修改前源码快照：Dialog 直接下载；Picker 经源码页面逐行提取，空白规范化。哈希见 SOURCE.json；tag 对应提交 dc485c1f0607928a457fb7ac2da79700a9033ad1。许可证为 GPL-3.0-or-later，保留原作者头及 GPL-3 文本。

适配只包括：移除控制中心私有模块和 dccData；吸管改发 sampleRequested，由现有 Capture 原图与放大镜采样；中文取消/保存及自动化 objectName；RGB 输入按通道 index 区分，修复相等通道数值时修改错通道，拒绝无效输入；通道标签超宽省略。保留原浮动面板、色板 ShaderEffect/ItemViewport、HueGradient 滑条、字体、尺寸和 footer 布局。文件级设计审查豁免仅适用于用户指定保留的这份上游实现。

Main.qml 使用该组件，AppService 仍负责颜色请求与确认结果；AnnotationSession 仍是标注和撤销数据来源。取色期间不重新截图，不增加标注，保存才写入颜色，取消不提交。

吸管图标 color_extractor.dci 为该安装版本插件内的原始 :/dsg/icons 资源，按相同路径打包；不自绘或替换成相似图标。公开上游路径与提取内容哈希保存在 SOURCE.json。

2026-11-17：修正底部保存按钮低对比度问题。取消直接使用 D.Button，保存直接使用 D.RecommandButton；移除原 footer 的固定灰色背景与自定义 textColor，状态与主题颜色由 DTK 管理。
