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

本地已初始化 Git 仓库；暂未添加远端。GitHub 浏览器当前停在登录流程，线上建仓需完成登录。

建议远端初始名 `uos-desktop-app`、私有。用户确定产品后可以改为更具体的名称；产品完成后再确定公开方式和许可证。

首次提交前确定 Git 作者信息。仅上传项目代码与项目文档，个人背景记录保留在仓库外，本机 SSH 参数与 skill 下载缓存被 Git 忽略。

### DTK Widget 开发依赖

原生菜单使用 Qt6 Widgets，“关于”直接使用 DTK Widget 的 DAboutDialog。标准开发环境需提供 `libdtk6widget-dev`，CMake 链接 `Dtk6::Widget`。若使用官方 deb 的隔离开发环境，将匹配的运行库和开发包解压到构建目录，然后用 `cmake -S . -B build -DCMAKE_PREFIX_PATH="$PWD/build/dependencies/root/usr"` 配置；不提交下载包或本机路径。隔离库仅用于该构建，部署前应按目标系统依赖完成打包验证。

## 原生设置页

设置窗口由 `AppService::showSettings` 复用 `DSettingsDialog`，以文本编辑器类的原生设置对话框为视觉基准。替换原因是原 QML Settings 模块与 Widgets 设置模块的默认导航、分组背景和字体层级不同；不通过手写 QML 样式近似 Widgets。

- 直接复用：DSettingsDialog、DSettingsWidgetFactory 的 checkbox / combobox / shortcut，内部 DBackgroundGroup、导航和恢复默认按钮。
- 组合适配：工厂没有可换行辅助说明类型，`note` 使用现有 DLabel，绑定 T7 / TextTips，不创建控件子类、不绘制背景。
- 数据：DSettings 仅作为界面适配模型，不设第二套持久化后端。写入仍经过 AppService::set 和 PreferenceStore，失败后回填原值；恢复默认仍经过 AppService::defaults。
- 快捷键：原生录入控件获得焦点时暂停全局快捷键；失焦、隐藏、窗口失活恢复注册。保留原冲突校验。
- 验收：BackendTests 覆盖实际原生对话框、设置双向同步和失败回填；InteractionTests 检查测量转入设置的业务调用。真机检查需覆盖浅色、深色、125% 缩放、导航滚动和快捷键录入。
