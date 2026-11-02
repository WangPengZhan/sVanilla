# Runtime Flows

## 启动流程

```text
main
  -> initialize curl global
  -> set current dir, log dir, dump dir, db path
  -> initialize crashpad
  -> create Restarter
  -> AppInitializer::initApplicationBefore
  -> create SApplication
  -> parseCommandLineOption
  -> GUI: SingleAppHelper check
  -> AppInitializer::init
  -> SApplication::init
  -> GUI: MainWindow show
  -> CLI: execCommandLine
  -> restartOrExit
```

关键要求：

- 日志记录版本、分支、hash、构建时间、工作目录、应用目录和 OS。
- `LogTimer` 在作用域结束时记录耗时；`LogLimitTime` 仅在超过指定阈值时记录。提前结束的唯一计时器恰好记录一次。
- GUI 模式下应做单实例检查。
- 数据库路径必须在 storage 使用前设置。

## URL 解析流程

```text
HomePage/MainWindow receives URL
  -> MainWindow::parseUrl or VideoWidget::searchUrl
  -> PluginInterface/PluginManager selects plugin
  -> IPlugin::canParseUrl
  -> IPlugin::getVideoView
  -> VideoWidget::searchedVideoItem
  -> list/grid widgets show items
  -> SearchHistoryStorage records history
```

失败处理：

- 没有插件可解析时 UI 应提示失败或保持空状态。
- 插件解析异常不应中断主程序。

插件选择顺序：

- 每次 `canParseUrl` 调用都记录耗时；未超过 1 秒的插件保持 `PluginManager` 快照中的原始相对顺序。
- 最近一次调用超过 1 秒的插件排在普通插件之后，并按耗时从短到长排列，避免更慢的候选插件优先阻塞后续匹配。
- URL 匹配仍采用首个返回 `true` 的插件，原始 URL 无插件支持时再解析 HTTP Location，并对跳转 URL 进行第二轮匹配。
- CLI 显式指定插件时仍先检查原始 URL；插件不支持原始 URL 时解析 HTTP Location，并将跳转 URL 交给指定插件，不能绕过短链接解析。
- 显式指定插件仍须通过原始 URL 或跳转 URL 的 `canParseUrl` 校验；网络请求失败或二者均不匹配时返回空。

## 下载流程

```text
User selects media item
  -> VideoInfoFull composed
  -> IPlugin::getDownloader
  -> UiDownloader wraps real downloader
  -> DownloadManager::addItem
  -> UiDownloader::start
  -> createDbDownloadingItem
  -> DownloadStatusThread polls status
  -> UiDownloader emits update/statusChanged
  -> on finish: delete downloading item, create downloaded item
```

状态要求：

- 下载状态应以 `AbstractDownloader::Status` 为基准。
- UI 展示状态不得和数据库状态长期不一致。
- 完成任务必须具备可追踪的 `uniqueId`。
- 下载提示窗拖拽到上边界时，Y 坐标应夹取到允许区域的顶部。
- `DownloadStatusThread` 仅在复制任务快照和提交任务删除时持有任务集合锁；状态查询、下载器控制、持久化和信号通知必须在锁外执行。
- 下载器操作抛出异常时，状态线程必须记录任务 ID 和错误，将任务置为 `Error` 并移出调度容器；异常不得逃出后台线程入口。
- `Error`、`Stopped` 和 `Finished` 均为调度终态，CLI 不得因 Error 任务残留而无限等待。

## 登录和 Cookie 流程

```text
Plugin provides LoginProxy
  -> UI opens LoginDialog/LoginWebDialog/SetCookieDialog
  -> login succeeds or user sets cookie
  -> CookiesInfoStorage::insertOrUpdate
  -> plugin later uses stored cookie
```

约束：

- Cookie 按插件和 domain 隔离。
- Cookie 更新应保留更新时间。
- Cookie 过期时间按 `ddd, dd MMM yyyy HH:mm:ss GMT` 解析；无效日期不参与最早过期时间比较。

## 插件加载流程

```text
SApplication owns PluginInterface/PluginManager
  -> PluginManager::loadConfig
  -> create plugin directory if needed
  -> discover dynamic library files
  -> DynamicLibLoader::loadLibrary
  -> DynamicLibLoader::loadPluginSymbol
  -> PluginProxy wraps IPlugin
  -> enabled valid plugins become available
```

约束：

- 动态库扩展名平台相关。
- 插件配置保存后应可在下次启动恢复。
- PluginProxy 在注册前缓存插件元数据；元数据读取失败的插件不得进入运行时插件集合。
- 插件调用异常的日志只能使用缓存身份，catch 路径不得再次调用插件代码。
- 登录网页保留本地存储与全屏支持；本地内容跨源访问、剪贴板、屏幕捕获、不安全内容和脚本开窗权限默认关闭。
- 本地 aria2 启动失败时通过应用信号通知主窗口，并显示错误 Toast。

## 2026-06-20 Local Aria2 Security Flow

- 内置 aria2 RPC 仅监听回环地址，必须使用 `rpc-listen-all=false`。
- 内置 aria2 RPC 不允许任意浏览器 Origin，必须使用 `rpc-allow-origin-all=false`。
- 当前固定 RPC secret 保持兼容，但不得记录到应用日志。

## 设置变更流程

```text
Settings page changes value
  -> SingleConfig setter
  -> Settings/CustomSettings writes QSettings
  -> related service or UI applies value
```

影响面：

- 主题、语言和模糊效果影响 UI。
- 标题栏更新最大化图标后，应继续将 `WindowStateChange` 事件交给主窗口处理。
- 下载目录、质量、命名规则影响新建下载任务。
- aria2 设置影响下载服务连接。

## 退出流程

```text
MainWindow closeEvent
  -> system tray policy may hide instead of exit
  -> application event loop exits
  -> Restarter decides restart or exit
  -> logs exit time and code
```

约束：

- 退出时应释放 aria2、插件、线程和下载状态线程资源。
## 2026-06-19 Async Plugin Loading Flow

```text
SApplication::init
  -> set plugin loading flag
  -> std::async(std::launch::async) loads plugins
  -> PluginInterface sets cookies from snapshot
  -> clear plugin loading flag
  -> emit pluginsLoaded
```

- URL parsing and login-plugin UI must handle the async loading state before reading plugin snapshots.
- Plugin list iteration must use `PluginManager::pluginsSnapshot()`.
- `SApplication` shutdown must consume the plugin loading future with `get()` before `PluginInterface` is destroyed.
- `pluginsLoaded(bool succeeded)` tells the main window whether initial plugin loading completed successfully so the UI can show success or failure feedback.
## 2026-06-19 CLI Plugin Loading Flow

```text
main
  -> SApplication::init
  -> GUI branch: continue with MainWindow after async plugin loading starts
  -> CLI branch: waitForPluginLoadTask
  -> execCommandLine
```

- CLI 模式在调用 `execCommandLine()` 前必须等待 `SApplication::waitForPluginLoadTask()` 完成。

## 2026-06-19 CLI Help and Version Fast Exit

```text
main
  -> parseCommandLineOption
  -> print help/version
  -> exit before SApplication::init
```

- `-h` / `--help` / `-v` / `--version` should exit before `SApplication::init()` so Windows CLI output returns immediately and does not start plugin loading or background threads.
