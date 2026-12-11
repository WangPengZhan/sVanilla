# Data And Storage Specification

## 配置存储

配置入口：

- `ClientUi/Config/SingleConfig.h`
- `ClientUi/Utils/Setting.h`

配置项：

| 配置 | 字段 | 用途 |
| --- | --- | --- |
| Aria2Config | `url`、`token`、`port`、`isRemote`、`enableAdvancedSetting` | aria2 连接和高级配置 |
| SystemTrayConfig | `enable`、`minimize` | 系统托盘行为 |
| StartUpConfig | `autoStart`、`keepMainWindow`、`autoRemuseUnfinishedTask` | 启动行为 |
| VideoWidgetConfig | `order`、`orderBy`、`isNoParseList`、`widgetLayout` | 视频列表排序和布局 |
| DownloadConfig | `downloadDir`、`videoQuality`、`nameRule` | 下载目录、质量、命名规则 |

规则：

- 配置读写应通过 `SingleConfig` 或 `Settings` 封装。
- `CustomSettings` 使用共享互斥保护读写。
- 新增配置必须给出默认值和迁移策略。
- `config/config.ini` 的 `AppConfig/DebugLoggingEnabled` 为布尔值，缺省 `false`；旧配置无需迁移，继续使用构建默认日志等级。

## SQLite 数据库

入口：

- `Sqlite/Storage/SqliteDBManager.h`
- `Sqlite/Storage/BaseStorage.h`
- `Sqlite/Storage/StorageFactory.h`

数据库路径：

- Confirmed：启动时设置为应用目录下 `.db`。

表创建：

- `StorageFactory::createStorage` 根据实体的 `TABLESTRUCTINFO` 自动创建表。

## DownloadingItem

位置：`ClientUi/Storage/DownloadingItemStorage.h`

用途：记录下载中任务。

业务唯一键（表结构中为 UNIQUE，非 PRIMARY KEY）：

- `uniqueId`

字段：

| 字段 | 含义 |
| --- | --- |
| `uniqueId` | 下载任务唯一标识 |
| `pluginId` | 来源插件 |
| `filePath` | 目标文件路径 |
| `coverPath` | 封面路径 |
| `id`、`idType` | 源站内容标识 |
| `title`、`author`、`url` | 展示和来源信息 |
| `option1`、`option2`、`option3` | 插件扩展选项 |
| `progress` | 下载进度 |
| `duration` | 时长 |
| `status` | 下载状态 |
| `fileType` | 文件类型 |
| `fileExtension` | 扩展名 |

## DownloadedItem

位置：`ClientUi/Storage/DownloadedItemStorage.h`

用途：记录已完成任务。

业务唯一键（表结构中为 UNIQUE，非 PRIMARY KEY）：

- `uniqueId`

额外字段：

- `fileExist`：标记本地文件是否仍存在。

规则：

- 完成任务应从 DownloadingItem 转移到 DownloadedItem。
- 下载中记录首次写入前应确定目标文件路径；Aria 下载器应同时保存首个资源 URI，以便后续定位来源。
- 文件存在性可通过 `updateFileExist` 刷新。

## CookiesInfo

位置：`ClientUi/Storage/CookiesInfoStorage.h`

用途：保存插件登录 Cookie。

联合唯一维度：

- `pluginId`
- `domain`

字段：

- `updateTimestamp`
- `cookie`
- `expires`
- `storedata`

规则：

- 插入同一 pluginId 和 domain 时应更新已有记录。
- 登录相关逻辑不应直接绕过 storage 层写数据库。

## SearchHistory

位置：`ClientUi/Storage/SearchHistoryStorage.h`

用途：保存用户搜索 URL 历史。

主键：

- `url`

字段：

- `pluginId`
- `timestamp`
- `searchTimes`

规则：

- 最大记录数为 `maxNum = 20`。
- 重复 URL 应更新次数或时间，而不是无限新增。
- 重复 URL 更新只写入插件 ID 与时间戳，由现有触发器递增搜索次数，不覆盖 `searchTimes`。
- 没有主键列的实体不能使用按实体批量更新接口；条件删除使用绑定参数，视图条件中的字符串须转义。
- LIKE / NOT LIKE 条件只有文本值自动追加 `%`；其他值保持原样进入参数绑定。
