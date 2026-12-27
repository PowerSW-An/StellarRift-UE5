# 从大厅到回合结算

[首页](../README.md) · [联机会话](MultiplayerSessions.md) · [队伍规则](TeamSystem.md) · [网络同步](NetworkReplication.md)

在 Stellar Rift 里，房间可以跨地图存在，玩家可以在一局内多次重生，手里的枪还可以被其他人捡走。这三个对象的寿命不同，决定了数据分别放在哪里。

![会话、服务端比赛规则与战斗组件](../Media/Diagrams/Architecture.svg)

## 一局游戏的时间线

```mermaid
flowchart LR
    A[创建或加入房间] --> B[大厅]
    B -->|达到开局人数| C[TeamMap]
    C --> D[分队与出生]
    D --> E[热身]
    E --> F[限时对战]
    F -->|淘汰| G[计分与重生]
    G --> F
    F -->|时间到| H[公布结果]
    H -->|冷却结束| I[重开比赛]
    J[中途加入] --> K[取得当前比赛阶段与时间]
    K --> F
```

`ALobbyGameMode` 只处理大厅人数和切图。进入比赛后，`ABlasterGameModeBase` 以服务器世界时间和关卡起始时间计算倒计时，依次驱动 `WaitingToStart`、`InProgress` 和 `Cooldown`。玩家中途进来时，自己的 `PlayerController` 会向服务器查询当前阶段和计时参数，不需要从头走一遍热身。

## 数据放在哪里

| 对象 | 存在范围 | 负责的数据和行为 |
|---|---|---|
| `UMultiplayerSessionsSubsystem` | 每个 GameInstance | 持有会话接口、搜索结果和异步委托，供菜单和退出流程共用 |
| `ABlasterGameModeBase` | 服务器 | 推进比赛，处理淘汰、个人加分、重生和回合结束 |
| `ABlasterGameState` | 服务器及客户端 | 领先玩家列表、红蓝比分、查询当前战斗角色 |
| `ABlasterPlayerState` | 服务器及相关客户端 | 玩家队伍、个人得分、死亡次数，跨 Pawn 重生保留 |
| `ABlasterPlayerController` | 服务器与所属客户端 | 估算服务器时间、同步比赛阶段、把状态送到本地 HUD |
| `ABlasterCharacter` | 服务器与相关客户端 | 输入、受击、生命与护盾、动画、淘汰及角色组件 |
| `AWeaponBase` | 可独立存在的复制 Actor | 武器状态、弹匣与持有者，支持装备、脱离与再次拾取 |

## 类之间的关系

```mermaid
classDiagram
    AGameMode <|-- ALobbyGameMode
    AGameMode <|-- ABlasterGameModeBase
    ABlasterGameModeBase <|-- ATeamGameMode
    ATeamGameMode <|-- ACaptureTheFlagTeamGameMode
    ABlasterGameModeBase --> ABlasterGameState : 更新排名
    ATeamGameMode --> ABlasterPlayerState : 分配队伍
    ABlasterPlayerController --> ABlasterHUD : 本地显示
    ABlasterPlayerController --> ABlasterCharacter : 占有
    ABlasterCharacter *-- UCombatComponent
    ABlasterCharacter *-- UBuffComponent
    ABlasterCharacter *-- ULagCompensationComponent
    UCombatComponent --> AWeaponBase : 主副武器
    UCombatComponent --> ULagCompensationComponent : 服务端命中查询
    APlayerStart <|-- ATeamPlayerState
    UGameInstanceSubsystem <|-- UMultiplayerSessionsSubsystem
    UMenu --> UMultiplayerSessionsSubsystem
```

角色上的三个组件有各自的更新节奏。`UCombatComponent` 响应输入、计时器和动画通知；`UBuffComponent` 按帧恢复数值或在计时结束时还原移动参数；`ULagCompensationComponent` 在权威端持续记录姿态，收到射击请求时才查询历史。

## 以一次淘汰为例

服务器先按玩法规则计算有效伤害，再扣盾、扣血。生命归零后，GameMode 更新个人成绩和领先名单，团队模式还会计算队分。角色负责武器释放、淘汰表现和延时重生。旧 Pawn 销毁后，控制器接管新 Pawn，个人成绩仍由 PlayerState 提供。

客户端展示分成两条路：比分、血盾等持久状态通过属性复制刷新；击杀通告按玩家控制器定向发送，所以同一条消息在射手与受害者的界面上可以分别显示“你”。

相关实现：[战斗状态机](WeaponSystem.md) · [补给与界面](GameplaySupport.md) · [中途加入与离开](MultiplayerSessions.md#中途加入与离开)
