# 高级剪贴板工具：GitHub 复用调查

调查日期：2026-10-12。用户认可高级剪贴板转换方向，并要求调查已有实现。当前进入技术验证和复用方案比较，尚未完成应用实现，也未确认 UOS 商店中没有同类。

## 推荐结论

参考 PowerToys 的功能流程，用 Qt6 的剪贴板、富文本和文件能力实现后端，用 QML + DTK 实现 UOS 界面。优先验证 Qt 自带 HTML → Markdown；Turndown 作为转换质量不足时的候选。JSON 首版限定明确的表格输入与可选首行字段名，不复制所有自动格式猜测。

不把 PowerToys Windows UI 或 CopyQ 的整套剪贴板历史直接搬入本项目。按需复用成熟部件，保留来源、固定版本、许可证与修改记录。

## 候选项目

| 项目 | 已读内容 | 可借鉴/复用 | 成本与限制 |
| --- | --- | --- | --- |
| microsoft/PowerToys | AdvancedPaste 的 MarkdownHelper.cs、JsonHelper.cs、ClipboardHelper.cs、AdvancedPaste.csproj 与根 LICENSE | 内容格式识别、转换流程、文件导出交互、异常分支 | C#、WinUI、Windows 数据传输 API；模块不能直接在 UOS 编译。根许可证 MIT，具体依赖仍要分别核对 |
| hluk/CopyQ | README、根 LICENSE、命令扩展仓库说明 | Linux/Qt 剪贴板格式处理及快捷操作思路 | 项目识别为 GPL-3.0；直接复制/组合代码前要按具体文件与分发方式核对义务。当前仅作参考，不已纳入依赖 |
| mixmark-io/turndown | package.json、src/turndown.js 与 README | HTML 转 Markdown，可作为可复用转换引擎 | MIT；实现需要 DOM。Qt 的 JavaScript 引擎不自动提供浏览器 DOM，不能直接粘入 QML。Node 路线会增加运行时和打包依赖 |
| mixmark-io/turndown-plugin-gfm | src/tables.js 与仓库说明 | 表格、删除线等 GitHub Markdown 扩展 | MIT；表格插件对表头有条件，没有合适表头时可能保留 HTML，不保证每张表都转成 Markdown 表格 |
| lightswitch05/table-to-json | package.json 与项目说明 | HTML 表格字段映射、忽略行列等规则 | MIT，依赖 jQuery/DOM，2020 年以来最后代码推送日期较旧；适合借鉴规则，不作为 Qt 项目的首选依赖 |

在线目录与提交会变化。本次源码只保存在工作缓存；正式采用时固定提交并记录第三方清单，不把当前分支当作固定版本。

## 实際源码发现

PowerToys Markdown 路径优先取 HTML，否则取文本，清理片段标记与部分 HTML 内容，然后调用 ReverseMarkdown。它的清理规则包含删除上标和压缩空白等行为，可能损失内容；不能盲目照搬，应由本项目样例决定需要的保留规则。

PowerToys JSON 路径包含已是 JSON、XML、INI、CSV 和逐行文本等情况。CSV 有分隔符与引号处理，但当前代码按换行拆行，不能由此宣称覆盖带引号的多行字段。我们需要明确输入范围、字段选择、重复字段名与错误提示，不采用失败后悄悄换成另一种结构的行为。

## UOS 上的小型验证

在联想 UOS 的临时目录编译并运行固定样例探针：Qt 6.8.0，QTextDocument::setHtml() → toMarkdown(MarkdownDialectGitHub)。通过 offscreen 平台运行，不读取用户剪贴板，不安装新软件。

样例包含中文标题、加粗、链接、两项列表及一个有表头的两列表格；均生成对应 Markdown，表格中的字符串 `001` 保留。

结果只证明这组样例与当前 Qt 环境可行，不代表真实浏览器/WPS 剪贴板、复杂 HTML、合并单元格、图片或全部编码情况已验证。它不是应用构建或发布验收。

## 下一步验证范围

1. 主动读取一次剪贴板的格式快照，识别 text/html、text/plain 和图像；不先做长期历史记录。
2. 固定样例比较 Qt 转换质量：标题、链接、嵌套列表、代码块、表格、实体字符和中文。
3. 再验证实际浏览器与 WPS 表格复制的数据格式，决定 HTML 表格与 TSV 的处理优先级。
4. 表格转 JSON 默认按字符串保留值，避免 `001` 等编号失真；首行为字段名由用户选择，重复/空字段名明确提示。
5. 文本与 PNG 导出使用原生选择路径流程，处理取消、无权限与重名。
6. 首版“复制结果”与“保存文件”先形成完整闭环；自动回到其他应用粘贴涉及焦点与平台接口，单独验证后决定是否纳入。

## 来源

- PowerToys 模块：https://github.com/microsoft/PowerToys/tree/main/src/modules/AdvancedPaste/AdvancedPaste
- MarkdownHelper：https://github.com/microsoft/PowerToys/blob/main/src/modules/AdvancedPaste/AdvancedPaste/Helpers/MarkdownHelper.cs
- JsonHelper：https://github.com/microsoft/PowerToys/blob/main/src/modules/AdvancedPaste/AdvancedPaste/Helpers/JsonHelper.cs
- PowerToys 许可证：https://github.com/microsoft/PowerToys/blob/main/LICENSE
- CopyQ：https://github.com/hluk/CopyQ
- CopyQ 许可证：https://github.com/hluk/CopyQ/blob/master/LICENSE
- CopyQ 命令库：https://github.com/hluk/copyq-commands
- Turndown：https://github.com/mixmark-io/turndown
- GFM 插件：https://github.com/mixmark-io/turndown-plugin-gfm
- table-to-json：https://github.com/lightswitch05/table-to-json
- Qt 文档：https://doc.qt.io/qt-6/qtextdocument.html#toMarkdown
- Qt 剪贴板：https://doc.qt.io/qt-6/qclipboard.html
