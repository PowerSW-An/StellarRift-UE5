# 从创建房间到进入比赛

[首页](../README.md) · [比赛规则](TeamSystem.md) · [网络同步](NetworkReplication.md)

玩家从主菜单发起建房或加入。菜单负责按钮、焦点和提示，`UMultiplayerSessionsSubsystem` 持有 OnlineSubsystem 接口、会话设置、搜索结果和委托句柄。子系统跟随 GameInstance 存在，所以离开菜单地图后，对战中的返回界面仍能使用同一个会话接口。

```mermaid
sequenceDiagram
    participant H as 主机菜单
    participant O as OnlineSubsystem
    participant L as 监听主机
    participant C as 加入端
    H->>O: CreateSession 容量和模式
    O-->>H: OnCreateSessionComplete
    H->>L: ServerTravel 进入等待地图
    C->>O: FindSessions
    O-->>C: 搜索结果
    C->>O: JoinSession 匹配且有空位的房间
    O-->>C: 加入完成
    C->>O: GetResolvedConnectString
    O-->>C: 连接地址
    C->>L: ClientTravel 和引擎握手
    L->>L: PostLogin 核对人数
    L-->>C: 达到阈值后前往 TeamMap
```

## 创建与重建

主机提交公开席位、`MatchType`、Presence 和 Lobby 选项。Steam 路径还会写入项目标记，搜索时使用相同的键值过滤结果。NULL 子系统则使用 LAN 设置。

存在同名会话时，子系统缓存新会话参数，先请求销毁旧会话。销毁成功后，回调清理委托句柄，再用缓存参数调用 `SubmitCreateSession`。销毁与创建串行执行，避免重复提交。接口无效、身份未就绪或请求失败时，菜单收到失败通知并恢复按钮。

## 发现、连接与切图

1. **发现**：`FindSessions` 发起异步搜索。菜单从返回结果中选取第一个有效、模式相符且仍有公开席位的房间。
2. **连接**：`JoinSession` 完成后解析实际地址，玩家控制器调用 `ClientTravel`。SteamSockets 或 IP 驱动负责建立传输，UE 接着处理握手与地图登录。
3. **开局**：`ALobbyGameMode::PostLogin` 检查 `PlayerArray`。默认人数达到 2 时开启无缝旅行并调用 `ServerTravel` 进入团队地图。这个值是开局阈值，房间容量由 Session 设置单独管理。

## 中途加入与离开

迟加入的控制器通过 `ServerCheckMatchState` 获取当前阶段，服务器用 `ClientJoinMidGame` 返回阶段和计时参数。客户端据此初始化倒计时和界面。

退出时，大厅或无对战角色的玩家直接请求销毁会话。对战中的玩家先通知服务器处理离场和装备，等本地离场回调后再销毁会话。成功后主机调用 `ReturnToMainMenuHost`，客户端走自己的返回路径。
