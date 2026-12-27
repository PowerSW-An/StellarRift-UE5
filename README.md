![Stellar Rift](Media/Branding/Rift.png)

# Stellar Rift · 星际裂隙

UE 5.6 / C++ / 多人第三人称 FPS。

项目从房间创建、分队和角色生成一直做到武器、动画、回溯、伤害结算和补给系统。这里记录的是各部分在运行时怎么接起来，以及演示画面里实际发生了什么。

## 演示

### 角色、相机与操控（3C）及双武器槽

[观看 3C 演示（30.5 秒 · 1080p · 30 fps）](Media/Video/StellarRift-3C.mp4)

![3C 与双武器槽预览](Media/Video/Team3C.webp)

演示跟随一个装备突击步枪和霰弹枪的第三人称角色：移动输入由相机方向分解，`CharacterMovement` 负责速度和落地，`ABP_BlasterAnimationInstance` 处理移动混合、Aim Offset、跳跃、蹲伏和原地转身；左右手分别用 FABRIK 和瞄准约束跟随武器。后半段通过步枪开火、换弹中切枪、霰弹开火和切回主武器，展示 `CombatState`、动画通知与双武器槽挂点。

实现记录见[角色、相机与操控（3C）](Docs/CharacterAnimation3C.md)。

### 回溯演示

[观看回溯演示（21.4 秒 · 1080p · 30 fps）](Media/Video/StellarRift-Team.mp4)

![回溯演示预览](Media/Video/TeamFight.webp)

七种武器先用正常速度展示，后面的 HitScan 和抛射物段落才切到慢动作，并加上演示用的延迟。敌人由 `CharacterMovement` 和动画蓝图驱动，横向往返跑时面朝跑动方向，不是只移动胶囊体。慢动作只用于观察判定过程，历史查询和伤害仍由服务器回溯逻辑计算。

## 系统怎么串起来

```text
Enhanced Input
    │ 移动 / 视角 / 瞄准 / 开火 / 换弹 / 切枪
    ▼
BlasterCharacter ── CharacterMovementComponent ── Camera / SpringArm
    │                         │
    │                         └─ MoveSpeed / OffsetYaw / IsFalling ...
    ▼
BlasterAnimInstance ── ABP_BlasterAnimationInstance
    │
    ├─ CombatComponent ── EquippedWeapon / SecondaryWeapon
    │       │
    │       ├─ HitScanWeapon / ShotgunWeapon / ProjectileWeaponBase
    │       │       │
    │       │       └─ 服务器命中 / 弹道查询
    │       │               │
    │       │               └─ LagCompensationComponent（角色历史帧 + 18 个骨骼盒）
    │       │
    │       └─ 弹量预测 / 换弹 / 投掷 / 切枪状态
    │
    └─ BuffComponent ── 生命 / 护盾恢复、速度与跳跃 Buff
              ▲
              └─ PickupActor / PickupSpawnPoint

伤害 → ABlasterCharacter::ReceiveDamage → 护盾 / 生命 / bIsElim
     → GameMode::PlayerEliminated → 个人分 / 团队分 / 公告 / 重生
```

### 角色、相机与操控

输入、移动组件和动画蓝图共用同一组状态，避免动画自己猜角色正在做什么：

- `MoveSpeed`、`OffsetYaw` 决定 `BS_IdleWalkRun` 与 `BS_EquippedRun` 的移动混合；角色在举枪时面向瞄准方向，移动方向通过 `OffsetYaw` 反映到步态。
- `bIsInAiring`、`bIsCrouching`、`bIsAiming`、`Aim_Yaw`、`Aim_Pitch` 分别驱动跳跃、蹲姿、腰射和举镜 Aim Offset。
- `TurningInPlace` 与 `bRotateRootBase` 处理静止瞄准时的左右转身和根骨修正。
- 左手通过武器 `LeftHandSocket` 到 `hand_r` 的变换计算 `LeftHandTransform`，由 FABRIK 跟随握把；右手根据瞄准方向反算 `RightHandRotation`；换弹和切枪时这些程序化修正会临时关闭。
- `ZoomedFOVInterp` 按枪械参数插值 FollowCamera 的 FOV，狙击枪另开瞄准镜；准星扩散随速度、腾空、连射和瞄准变化。

细节、运行值和分镜见[角色、相机与操控（3C）](Docs/CharacterAnimation3C.md)。

### 武器与命中判定

`UCombatComponent` 统一处理装备、瞄准、射速、装填和切枪。三条开火路径共用角色历史帧，但一次射击要查的时刻数和分散方式不同：

| 路径 | 判定方式 | 关键点 |
|---|---|---|
| HitScan | 一颗弹丸一条枪口射线，查一个历史时刻 | 选最近的无遮挡命中 |
| Shotgun | 一次查帧，多粒弹丸各选最近命中 | 各端用同一随机流重建散布，按目标汇总伤害 |
| Projectile | 弹体飞行位置形成折线，每段查对应历史时刻 | 以弹体半径扩张盒，优先最早命中的轨迹段 |

![霰弹散射：参数上传、服务器重建与逐弹丸判定](Media/Diagrams/ShotgunDeterminism.svg)

霰弹枪只上传枪口、瞄准点、`ShotIndex` 和预测种子。服务器根据 `PlayerId + ShotIndex` 重算权威种子，其他端按同一 `FRandomStream(AuthSeed)` 重建方向；每个候选目标只读一次历史姿态，所有弹丸共用这组 18 个碰撞盒。

![霰弹枪开火画面](Media/Screenshots/ShotgunDeterminism.jpg)

HitScan 和抛射物的历史回溯实现见[武器与命中判定](Docs/WeaponsAndHitDetection.md)、[服务器回溯](Docs/LagCompensation.md)和[武器、装填与动作状态](Docs/WeaponSystem.md)。

### 网络同步与服务器权威

客户端负责即时反馈，服务器决定最终结果。开火时本地先扣 `ForecastAmount`、`Sequence` 加 1，等服务器 `SpendAmmo` 和 `Client_ReceiveAuthAmmo` 回来后按：

```text
ForecastAmount = InAmmoAmount - Sequence
```

合并，连射时不会因为回执先后顺序让 HUD 来回跳。

![客户端预测与服务器权威弹量对账](Media/Diagrams/AmmoPrediction.svg)

伤害进入 `ReceiveDamage` 后先扣护盾，剩余部分再进生命值；`bIsElim` 防止同一帧多粒命中重复淘汰。`GameMode::PlayerEliminated` 把受害者死亡、攻击者个人分和有效敌对击杀的队伍分分开处理：无来源或离场攻击者不会获得击杀分，但受害者仍正常死亡和重生；自伤只计死亡。

![服务器权威伤害与团队结算](Media/Diagrams/AuthorityCombat.svg)

相关记录见[网络同步与服务器权威](Docs/NetworkingAndAuthority.md)、[网络同步](Docs/NetworkReplication.md)和[服务器回溯](Docs/LagCompensation.md)。

### 补给与 Buff

`PickupSpawnPoint` 在服务器设置一次性刷新计时器，生成补给并绑定 `OnDestroyed`，拾取销毁后再次安排刷新。生命和护盾恢复按 `min(恢复速率 × DeltaTime, 剩余恢复量)` 逐帧写入，达到上限立即停止；速度和跳跃用计时器维护，到期恢复初始移动参数。

![补给刷新与 Buff 状态](Media/Diagrams/PickupBuffs.svg)

![护盾、生命与 Buff 恢复画面](Media/Screenshots/PickupBuffs.jpg)

运行时记录里，护盾从 0 逐帧恢复到 100，生命从 75 恢复到 100；速度 Buff 生效时 `MaxWalkSpeed=750`、`JumpZVelocity=650`，2.5 秒后恢复为 `600 / 1000`。恢复短动画见 [BuffRamp.webp](Media/Video/BuffRamp.webp)。

补给、Buff 之外，队伍、夺旗、回合和房间流转的记录集中在[玩法系统](Docs/GameplaySystems.md)。

## 源码

本仓库的 `Showcase/Source/Blaster` 放了与上述模块直接相关的核心 C++ 源文件，目录与开发工程保持一致：

- `Private/Character/BlasterCharacter.cpp`、`BlasterAnimInstance.cpp`
- `Private/ActorComponent/CombatComponent.cpp`、`LagCompensationComponent.cpp`、`BuffComponent.cpp`
- `Private/Weapon/WeaponBase.cpp`、`HitScanWeapon.cpp`、`ShotgunWeapon.cpp`、`Projectile*.cpp`
- `Private/GameMode/BlasterGameModeBase.cpp`、`TeamGameMode.cpp`
- `Private/Pickup/` 下的补给点、拾取 Actor 和各类型补给

完整映射见[源码索引](Showcase/Source/README.md)。

## 其他文档

[整体架构](Docs/Architecture.md) · [网络同步](Docs/NetworkReplication.md) · [服务器回溯](Docs/LagCompensation.md) · [队伍与重生](Docs/TeamSystem.md) · [联机与切图](Docs/MultiplayerSessions.md) · [补给、Buff 与 HUD](Docs/GameplaySupport.md)
