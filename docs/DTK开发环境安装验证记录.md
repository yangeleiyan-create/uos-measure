# DTK 开发环境安装验证记录

日期：2026-10-12。

## 安装结果

用户在联想 UOS 上通过 sudo 完成安装，SSH 已独立核验三个包均为 `ii` 状态：

| 包 | 已安装版本 |
| --- | --- |
| libdtk6core-dev | 6.7.47 |
| libdtk6gui-dev | 6.7.47 |
| libdtk6declarative-dev | 6.7.47.1-1 |

此前索引过旧导致旧版本包下载 404。刷新官方软件索引后候选版本更新，安装成功。没有更换软件源，没有进行全系统升级。`dpkg --audit` 无输出。

## 编译与加载验证

在 UOS 临时目录构建最小探针，使用 CMake 和 g++：

- `find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick)` 成功。
- `find_package(Dtk6 REQUIRED COMPONENTS Core Gui Declarative)` 成功。
- 链接 `Dtk6::Core`、`Dtk6::Gui`、`Dtk6::Declarative` 成功。
- 实际包含并使用 DSysInfo、DGuiApplicationHelper、DQuickWindow。
- QML 导入 `org.deepin.dtk 1.0` 并创建 `D.Button` 成功。
- 进程返回码为 0，输出 `PASS Qt=6.8.0 OS=uos DTK headers/link/QML button=OK helper=1`。

本次使用 offscreen 软件渲染，无可见桌面窗口，不读取或捕获用户桌面。测试证明开发依赖、头文件、链接和基本 QML 加载可用；尚未验证实际桌面的标题栏、覆盖层、截图、缩放、焦点或测量准确性。

CMake 提示 XKB 开发库未找到，当前探针仍成功编译；进程有非阻断的应用管理识别提示。后续真实窗口与输入测试中如涉及对应能力，再按实际错误评估依赖，不据此进行额外系统安装。

## 下一阶段

建立屏幕尺子最小 QML/DTK 工程和同步/构建/桌面启动入口，在真实 UOS 会话中验证控制窗口、覆盖层与 Esc 退出。开发环境已就绪，不代表屏幕尺子已实现或交付。
