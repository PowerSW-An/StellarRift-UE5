# 玩法系统：补给、Buff、队伍与回合

[返回首页](../README.md) · [战斗 HUD 与补给](GameplaySupport.md) · [分队与重生](TeamSystem.md) · [大厅与切图](MultiplayerSessions.md)

## 补给刷新与拾取

补给不常驻场景。`APickupSpawnPoint` 在服务器开始一个一次性计时器，时间到了从 `PickupClasses` 随机选一类补给生成；补给被玩家拾取并销毁时，`OnDestroyed` 回调会再次启动计时器。每个刷新点都有自己的刷新时间范围，补给消耗不影响其他点。

| 补给 | 服务器做什么 | 客户端看到什么 |
|---|---|---|
| 弹药 | 按当前枪型向 `CombatComponent` 加备弹并截断上限 | 拥有者客户端刷新备弹数字，当前弹匣空时可能触发换弹 |
| 生命 | 用 `BuffComponent::Heal(amount, time)` 设置恢复速率和待恢复量 | 生命条和数字逐步上升 |
| 护盾 | 用 `BuffComponent::ReplenishShield(amount, time)` 设置恢复速率和待恢复量 | 护盾条和数字逐步上升 |
| 速度 | 同时修改正常、蹲伏的最大移动速度，并开启到期计时器 | 本端与观察端通过多播同步移动参数 |
| 跳跃 | 修改 `JumpZVelocity`，并开启到期计时器 | 多播同步跳跃速度 |

补给效果在道具销毁后仍由角色组件持有，因此不需要让拾取物一直留在场景里。

## 恢复和限时 Buff 的状态

![补给刷新与Buff状态](../Media/Diagrams/PickupBuffs.svg)

生命和护盾恢复每帧写入的增量是 `min(恢复速率 × DeltaTime, 剩余恢复量)`。例如只剩 0.5 点而本帧按速率可以恢复 1 点，就只加 0.5 点并立即结束；`AddHealth` / `AddShield` 再按 `MaxHealth` / `MaxShield` 截断，重复拾取也不会越过上限。

速度和跳跃是限时参数：`BuffSpeed` 同时修改 `MaxWalkSpeed` 与 `MaxWalkSpeedCrouched`，`BuffJump` 修改 `JumpZVelocity`。对应计时器到期时恢复初始值，并通过多播同步到观察端。角色当前是否瞄准、是否蹲伏，继续由 `CombatComponent` 的移动速度倍率统一处理。

### 运行时记录

![护盾与生命恢复、速度和跳跃 Buff](../Media/Screenshots/PickupBuffs.jpg)

本地录制在权威伤害后挂入恢复与限时 Buff。HUD 和叠字记录：

| 时刻 | HP | Shield | MaxWalkSpeed | JumpZVelocity |
|---|---:|---:|---:|---:|
| 激活 Buff 前 | 75 | 0 | 540 | 1000 |
| Buff 生效中 | 逐帧 `75 → 83 → 91 → 99 → 100` | 每帧约增加 `13.3`，最终 100 | 750 | 650 |
| 2.5 秒后 | 100 | 100 | 600 | 1000 |

![护盾、生命与 Buff 恢复过程](../Media/Video/BuffRamp.webp)

对应代码：

- `PickupSpawnPoint.cpp`：定时刷新、`SpawnPickup`、`StartSpawnPickupTimer`
- `Pickup/` 下的 `PickupActor`、`AmmoPickup`、`HealthPickup`、`ShieldPickup`、`SpeedPickup`、`JumpPickup`
- `BuffComponent.cpp`：`Heal`、`ReplenishShield`、`HealthRampup`、`ReplenishShieldRampup`、`BuffSpeed`、`BuffJump`
- `CombatComponent.cpp`：`AddWeaponAmmo`、移动速度倍率与换弹触发

## 队伍、夺旗与回合

大厅默认两个玩家开局后进入团队地图。`ATeamGameMode` 在普通登录和 Seamless Travel 两个入口都会先 `AddTeam`，再处理选出生点和选 Pawn 类，这样出生点池和角色外观都能按队伍决定。每队玩家的初始选择优先找人数较少的一队，保留同一个 `PlayerState` 跨重生继续使用。

团队对战靠有效敌对击杀给队伍加分；夺旗模式复用同一个角色、武器和背包逻辑，把队伍得分的触发点换成 `AFlagZone` 检测持旗角色进入敌方交旗区。持旗角色不能开火，旗帜在状态上沿用武器的 Owner、装备和挂接语义。

淘汰时，服务器先处理个人分、死亡数与公告，再播放淘汰表现并释放装备；随后销毁旧 Pawn 并从当前队伍的可用 PlayerStart 重新生成。个人和队伍分数在 `GameState` 中复制，双方领先者由 `UpdateTopScore` 更新。

## 房间与切图

会话管理由 `MultiplayerSessionsSubsystem` 封装 `OnlineSubsystem`。创建房间会提交公开席位、模式、Presence / Lobby 设置，Steam 路径会额外带上项目标识，NULL 子系统则按 LAN 房间处理。

网络操作有互斥标记，存在旧房间时先销毁再按缓存参数重建，避免同一时刻并发创建和销毁。客户端搜索后通过 `JoinSession` 连接，再由 PlayerController 发起 `ClientTravel`；大厅人数达到阈值后通过 `ServerTravel` 进入团队地图。

迟加入的客户端先向服务器查询比赛状态和剩余时间，再初始化 HUD 与倒计时；比赛中离开的玩家先完成离场和装备清理，等本地回调后再销毁会话并返回主菜单。相关源码为 `Plugins/MultiplayerSessions/Source/MultiplayerSessions/Private/MultiplayerSessionsSubsystem.cpp` 与 `BlasterPlayerController.cpp`。
