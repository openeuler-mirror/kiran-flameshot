# D-Bus 真实产物集成测试

用 QTest 驱动真实 `kiran-flameshot`，每项用例使用独立的私有会话总线、Xvfb、HOME/XDG 目录。测试不会安装产物，也不使用 fake-daemon 或服务端 mock。

## 构建与运行

依赖项目已有的 Qt5::Test/Core/DBus/Gui、X11 开发库。运行环境需要 `dbus-run-session`、`Xvfb`、`xauth`、`sh`、`sleep` 和 `/usr/share/glib-2.0/schemas/gschemas.compiled`。不需要 Python 或额外 Qt 模块。

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --target kiran-flameshot tst_dbusdaemon -j 6
./build/tests/dbus/tst_dbusdaemon --binary ./build/src/kiran-flameshot --require-deps
```

CMake 仅构建测试程序，不注册 CTest，不编排测试或执行断言。其他 CTest 用例由
`tests/cmake`、`tests/core` 和 `tests/editor` 分别维护。通用沙箱、进程组、Xvfb
和私有总线实现位于 `tests/common`；本目录只保留 Flameshot 的产物、配置、CLI
和 owner 语义。

```sh
# 运行单个用例，使用标准 QTest 用例选择和输出参数。
./build/tests/dbus/tst_dbusdaemon --binary ./build/src/kiran-flameshot --require-deps test_interface_contract -v1
# 枚举用例，无须启动产物。
./build/tests/dbus/tst_dbusdaemon -functions
# 保留所有用例的证据。
./build/tests/dbus/tst_dbusdaemon --binary ./build/src/kiran-flameshot --require-deps --artifacts /tmp/kfs-dbus-results
```

`--binary` 必须明确指定可执行产物，不会回退到系统安装版本。每个沙箱复制该产物并校验 SHA-256，以隔离 SingleApplication 身份；实际 D-Bus owner 的 `/proc/<pid>/exe` 也会被核对。测试程序只链接 Qt 和 X11，不链接生产 service/adaptor 源码；所有业务行为都由真实进程执行。

## 覆盖范围

| 用例 | 验证内容 |
|---|---|
| `test_cold_activation_autostart` | 冷启动总线激活、真实实例身份、自启动文件生成、CLI reply，单独设置自启动不打开配置窗口 |
| `test_warm_autostart_disable` | 实例复用、自启动文件删除和配置值 |
| `test_tray_configuration` | 真实 CLI 设置 trayicon true/false，检查配置效果与 reply |
| `test_terminate_and_restart` | 同一显示和总线连续两次启动真实 daemon，验证 SIGTERM 后正常退出 |
| `test_service_name_conflict` | 两个 Xvfb 共用私有总线，第二个 daemon 报错并以 1 退出，原实例仍能响应 CLI |
| `test_open_config` | 配置窗口 reply 和真实 owner 对应的可见 X11 窗口 |
| `test_interface_contract` | 真实 introspection 的八个方法、两个信号的签名和 NoReply 语义 |
| `test_capture_taken_raw` | 真实截图经 D-Bus 回传，CLI 输出可解码 PNG |
| `test_window_fallback` | 构造 X11 窗口栈，验证失效窗口、自身配置窗口、工作区筛选和激活窗口优先级 |
| `test_capture_failed_signal` | 无效屏幕请求返回匹配 ID 的 captureFailed |
| `test_activation_exec_failure` | 激活配置的 Exec 不存在，真实 CLI 报 Spawn.ExecFailed |
| `test_config_partial_failure` | 激活失败时继续处理托盘和本地配置，组合命令和无参数打开窗口均返回 1，纯本地配置返回 0 |
| `test_slow_real_activation` | 延迟 300ms 后启动真实产物，配置仍成功送达 |
| `test_bus_activation_timeout` | 延迟 3000ms，私有总线激活期限 500ms，报 TimedOut |
| `test_client_reply_timeout` | 暂停已就绪的真实 daemon，私有总线 reply_timeout=500ms 后 CLI 报 NoReply |

配置请求断连、激活失败或未获正常回复时 CLI 返回 1。超时只代表未确认，不断言请求被取消或业务未执行。延迟启动包装器只控制真实进程何时启动，不注册任何 D-Bus 对象。信号接收器只是客户端。

## 隔离、清理与结果

父 QTest 通过 QProcess 直接启动带独立 xauth 认证的 Xvfb，由 `-displayfd` 原子分配显示号，再启动私有总线和新的 worker 进程，避免 Qt 缓存 sessionBus 连接导致跨用例串线。自定义总线只扫描该沙箱的激活目录；激活前已设置隔离的 HOME/XDG 环境，不连接用户桌面。窗口回退用例仅在私有 Xvfb 中创建窗口并设置 EWMH 属性，连接关闭时释放测试窗口。

需要真实 X server 的 ZoomMagnifier 测试在自定义 main 中，先通过
`TestEnvironment` 和 `IsolatedX11Display` 建立隔离环境，再创建 QApplication；
无需 shell 脚本或 xvfb-run。D-Bus 测试复用相同模块，另外组合
`IsolatedDbusSession`；这些模块不包含 Flameshot 业务名或文件路径。

正常模式缺运行依赖会显示 QTest SKIP；`--require-deps` 将缺依赖视为失败，验收必须使用此选项。无效产物、worker 崩溃、启动超时和断言失败始终失败。退出码遵循 QTest：零表示没有失败，跳过不等于已通过验收。

单项外层期限 45 秒，普通 CLI 期限 10 秒。真实 daemon 暂停后，即使断言失败也会恢复并终止。清理只处理本沙箱记录且身份仍匹配的 PID 和本次创建的进程组，不按名称批量杀进程；清理会等待整个进程组的活进程退出，必要时强制结束，不能只等组长退出。

失败保留临时目录并打印证据路径；成功默认清理，`--artifacts` 指定后全部保留。目录中包含产物来源/哈希、worker stdout/stderr、总线诊断、真实 daemon 输出、CLI 参数/输出和 klog 日志。`--worker` 是内部参数，不作为用户运行入口。

这些测试不能代替真实 Kiran/KWin 桌面上托盘图标可见性、焦点、窗口管理、多显示器和混合 DPR 的验收。
