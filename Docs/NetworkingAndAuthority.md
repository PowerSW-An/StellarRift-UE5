# 网络同步与服务器权威

[返回首页](../README.md) · [网络同步约定](NetworkReplication.md) · [队伍与重生](TeamSystem.md)

## 客户端预测什么，服务器决定什么

客户端负责本地即时反馈：开火动画、后坐、枪口效果、准星扩散、弹匣预测值；服务器维护武器装备、真实弹药、命中结果、护盾/生命、淘汰、计分和重生。两边通过 RPC、复制属性和历史帧衔接。

几个典型的边界：

- 客户端射出的一条射线不会直接决定伤害，服务器重新执行当前帧或历史帧判定。
- 客户端上报的霰弹预测种子只用于本地表现，服务器会按 `PlayerId + ShotIndex` 派生权威种子。
- 护盾和生命只由服务器写入，客户端收到复制属性后刷新 HUD、播放受击动画。
- 淘汰后的旧 Pawn 可以销毁，但个人分数、死亡数和队伍信息留在 `PlayerState`。

## 连射时的弹量预测

服务器维护 `AmmoAmount`，本地 HUD 使用 `ForecastAmount`，`Sequence` 表示仍在途的开火请求。开火时 `ForecastAmount--` 和 `Sequence++` 立即执行，不等服务器；服务器 `SpendAmmo` 后通过 `Client_ReceiveAuthAmmo` 送回最新权威值，客户端按下面公式合并：

```text
ForecastAmount = InAmmoAmount - Sequence
```

![弹量预测与回执合并](../Media/Diagrams/AmmoPrediction.svg)

假设初始 30 发，在回执回来前连续开 3 枪，本地先显示 27；服务器先后返回 29、28、27，扣除在途的 2、1、0 发后，HUD 始终是 27，不会在 29、28、27 之间来回跳。

![步枪开火时的弹量与预测参数](../Media/Screenshots/AmmoPrediction.jpg)

录制画面里叠字读出了 `Ammo / Forecast / InFlight`、武器状态和当前输入状态；截图来自项目真实的步枪开火流程，展示用的录制面板不参与弹量判定。

对应代码：

- `CombatComponent.cpp` 的 `FireButtonOngoing`、`FireStart`、`FireFinish`
- `WeaponBase.cpp` 的 `SpendAmmo`、`Client_ReceiveAuthAmmo_Implementation`、`OnRep_AmmoAmount`
- `WeaponBase.h` 的 `AmmoAmount / ForecastAmount / Sequence`

## 服务器怎么结算伤害与淘汰

服务器拿到命中后先调用 `ABlasterCharacter::ReceiveDamage`。团队模式会先执行 `ATeamGameMode::CalculateDamage`：同队伤害返回 0，不同队或攻击者/受害者状态缺失时按基础伤害处理。

伤害进入角色后按固定顺序处理：

1. `CurrentShield` 足够时只扣护盾，生命值不变。
2. 护盾不足时清零，剩余伤害从 `CurrentHealth` 扣除。
3. 生命值降到 0 且 `bIsElim == false` 才进入淘汰流程；`bIsElim` 防止同一帧多粒命中重复计分或重复重生。
4. `GameMode::PlayerEliminated` 分别更新受害者死亡数、有效攻击者的个人分和有效敌对攻击者的队伍分，并广播击杀公告。
5. 角色播放淘汰表现并释放装备，延时销毁旧 Pawn，再由 `RequestRespawn` 选择出生点生成新 Pawn。

![权威伤害、淘汰与团队结算流程](../Media/Diagrams/AuthorityCombat.svg)

攻击者为空的场景单独做了处理：环境伤害或攻击者离场时，受害者照常死亡、计死亡数和重生；不存在的攻击者不会获得个人分，也不会触发队伍击杀加分。自伤只累计死亡，不给个人击杀分或队伍分。

### 运行时记录

![护盾扣到 0 后伤害进入生命值](../Media/Screenshots/AuthorityCombat.jpg)

本地录制中先填满护盾再施加两次无来源伤害：第一次 55 点让护盾 `100 → 45`；第二次 70 点先把护盾 `45 → 0`，剩余 25 点进入生命值，生命 `100 → 75`。截图中的 HUD 和录制叠字都是同一时刻的运行时值。

对应代码：

- `BlasterCharacter.cpp`：`ReceiveDamage`、`AddHealth`、`AddShield`
- `BlasterGameModeBase.cpp`：`PlayerEliminated`、`RequestRespawn`
- `TeamGameMode.cpp`：`CalculateDamage`、`UpdateTeamScore`
- `BlasterPlayerState.*`：跨重生保存分数、死亡数和队伍

## 历史回溯在网络层的位置

`LagCompensationComponent` 每帧记录角色 18 个骨骼盒的位置、朝向和尺寸，开火时按请求时间回查。HitScan 单次查询一次历史姿态；霰弹枪对所有弹丸共用一次查帧结果；抛射物按飞行轨迹分段查询不同时间点。查询用的时间来自服务器到达时刻减 `OWTT`，不采用客户端自行指定的受害者或伤害值。

命中时序和 Hand-off 见[网络同步约定](NetworkReplication.md)；插值、盒变换和轨迹求交细节见[服务器回溯](LagCompensation.md)。
