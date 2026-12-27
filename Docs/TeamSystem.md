# 团队对战、夺旗与重生

[首页](../README.md) · [整体架构](Architecture.md) · [联机会话](MultiplayerSessions.md)

当前大厅进入 `TeamMap`，地图使用 `BP_TeamMode_C`。工程里还保留了夺旗规则，两个模式共用角色、队伍和个人成绩，区别在于什么事件可以为队伍得分。

## 在角色生成前分队

`ATeamGameMode` 在普通登录的 `InitNewPlayer` 和无缝切图的 `InitSeamlessTravelPlayer` 中调用 `AddTeam`，然后进入父类初始化。这个顺序很重要：找出生点和选 Pawn 类时，都需要先知道玩家属于哪一队。

```mermaid
flowchart TD
    A[普通登录] --> C[读取 PlayerState]
    B[无缝旅行迁入] --> C
    C --> D{已有队伍?}
    D -->|否| E[选择人数较少的一队，平局先红]
    D -->|是| F[保留队伍]
    E --> G[选出生点和角色类]
    F --> G
    G --> H[生成并占有 Pawn]
    H --> I[淘汰与计分]
    I -->|继续比赛| G
    I -->|主动离场| J[移出队伍名册]
```

`ATeamPlayerState` 在这里是带队伍标签的 `APlayerStart`，真正存玩家数据的是 `ABlasterPlayerState`。选点时优先收集同队出生点，打乱顺序，再用候选 Pawn 的胶囊尺寸检查占用。`GetDefaultPawnClassForController_Implementation` 按队别选择红蓝角色类，没有专用类时回到模式默认值。

## 同一次淘汰，两个计分层次

| 规则 | 个人成绩 | 团队成绩 |
|---|---|---|
| `ABlasterGameModeBase` | 有效且非自杀的攻击者加分，受害者累计死亡，刷新领先名单 | 不处理队分 |
| `ATeamGameMode` | 沿用基类结算 | 检查攻守双方所属队伍，敌对击杀给攻击方队伍加分 |
| `ACaptureTheFlagTeamGameMode` | 直接调用基础个人结算 | 不走团队击杀加分，由 `AFlagZone` 触发计分 |

夺旗时，旗帜沿用武器的 Owner、装备状态和挂接逻辑。角色另外保存 `TheFlag` 和 `bIsHoldingFlag`，持旗期间拦截开火输入。交旗区检测进入的 Pawn，检查旗帜与区域队别；满足条件时由服务端按区域所属队伍记分，再把旗帜送回初始位置。

## 重生与回合结果

致死伤害由角色通知 GameMode。角色播放淘汰表现、释放装备，延时结束后服务器销毁旧 Pawn，重新选点并生成新 Pawn。玩家队伍和个人成绩留在 PlayerState，分数不会随枪械或角色一起销毁。

`ABlasterGameState` 复制双方比分和领先名单。比赛进入冷却时，控制器停止开火与瞄准，移除战斗界面，根据比赛模式显示个人领先者或团队结果。

[战斗界面](GameplaySupport.md) · [中途加入与离开](MultiplayerSessions.md#中途加入与离开)
