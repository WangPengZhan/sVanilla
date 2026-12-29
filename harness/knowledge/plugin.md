# Plugin Knowledge

## 子模块更新与版本一致性

- 更新项目自有子模块时，限定路径为 `ThirdParty/sVanillaPluginCommon` 和 `ThirdParty/sVanillaPlugins`，使用 `git submodule update --init --remote --checkout -- <路径>` 获取其跟踪分支版本。
- 更新后用 `git submodule status --recursive` 检查嵌套公共库和模板与父仓库锁定提交一致；嵌套依赖应按父仓库记录同步，不单独追踪远端，避免形成未提交的依赖组合。
- 2026-12-29 更新：公共库为 `a60f6ac`，插件集合为 `92e1ff7`，模板为 `39a0c7b`；插件集合和模板均锁定公共库 `a60f6ac`。
- 此次公共库更新新增静态方法 `CNetWork::parseSetCookies`；`parseHeader` 解析最终响应头并排除 trailer，重复字段以 `; ` 合并，`Set-Cookie` 使用规范拼写。插件集合已配套更新 Cookie 和会话处理。未修改插件生命周期导出接口及持久化结构，无数据迁移；发布时应配套重新构建主程序、公共库与插件。

## 模块范围

- `sVanilla/src/Plugin`
- `ThirdParty/sVanillaPluginCommon`
- `ThirdParty/sVanillaPlugins`

## 已知规则

- 插件 ID、插件目录结构、插件接口属于兼容性敏感点。
- 配置匹配使用稳定插件 ID；插件改名时保留启用状态。保存配置前创建目录，写入失败不清除待保存标记。
- 插件配置保存失败时记录 WARN 和具体失败阶段；待保存标记保留，以便修复目录或文件权限后重试。
- 首次启动时配置文件可能不存在；`loadConfig()` 应先检查文件是否成功打开，再解析 JSON，缺失文件按空配置初始化并保存默认状态。
- Windows MSVC 编译必须启用 `/EHsc`，确保插件错误隔离和配置 JSON 解析的 `catch` 能执行完整异常展开。
- `addPlugin` 可在加载动态库后再加锁，但配置查找、合并和运行时 map 更新必须在同一锁内完成，避免并发配置修改被旧快照覆盖。
- 插件缺少 `pluginDeinit` 时应在调用 `pluginInit` 前拒绝加载，不能把空函数指针作为 `shared_ptr` 删除器。
- `IPlugin::loginer()` 按值返回不可复制、不可移动的 `LoginProxy` 引用包装器。UI 若需延长包装器生命周期，应从 `realLogin()` 识别 `AbstractLoginApi` / `AbstractLoginWeb` 后重新构造包装器；插件实例必须继续存活以保证被引用的登录对象有效。
- 修改插件启用状态时，需要区分 UI 状态、持久化状态、运行时可用状态。
- 禁用插件的默认安全语义应优先影响后续使用，不应默认中断已经运行的任务，除非需求明确要求。
- 如果启用或禁用失败，UI 应回滚到真实状态。

## 需要确认的问题

- 当前插件启用状态存放在配置、数据库还是内存结构中。
- 当前插件管理页是否已经有刷新信号或模型层。

## 证据

- 需要结合实际任务读取插件管理 UI 和 `sVanilla/src/Plugin`。
## 2026-06-19 Threading Note

- `PluginManager` owns plugin containers and path sets behind `m_pluginsMutex`.
- UI and coordination code should use `pluginsSnapshot()` for iteration. Do not expose or iterate the internal `unordered_map`.
- `SApplication` loads plugins asynchronously and emits `pluginsLoaded()` when the initial load and cookie setup have completed.
- URL parsing should return a loading response instead of treating an incomplete plugin set as unsupported.
- The plugin loading future must be consumed before `PluginInterface` destruction; keep the future declared after `PluginInterface` and call `get()` during shutdown.
- `pluginsLoaded(bool succeeded)` carries initial load result for main-window feedback.
- Add loading checks to every URL parsing entry point, including `VideoWidget::Complete` and icon pre-parse.

## 2026-06-20 Exception Isolation Note

- `PluginProxy` caches `PluginMessage` once at construction because plugin identity is a stable contract.
- If the initial metadata call throws, the proxy is invalid and PluginManager rejects the plugin.
- Proxy logging and catch handlers use only cached metadata. Never call `pluginMessage()` or another plugin method from a catch block.

## 2026-07-27 URL Matching Order Note

- `PluginInterface` measures and logs every `canParseUrl` call using `steady_clock`.
- Plugins whose latest `canParseUrl` call takes at most one second preserve the current snapshot order.
- Plugins whose latest call exceeds one second follow normal plugins and are ordered from shorter to longer duration.
- The duration is runtime-only state and is neither persisted nor part of the plugin ABI.
- An explicitly selected CLI plugin also participates in original-URL and Location-URL checks so short URLs are resolved before `getVideoView`.
