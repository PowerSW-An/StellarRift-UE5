# 角色、相机与操控（3C）：动画蓝图和双武器槽

[返回首页](../README.md) · [武器与动画](WeaponSystem.md) · [武器与命中](WeaponsAndHitDetection.md)

## 这段演示覆盖什么

演示围绕第三人称角色的输入、移动、相机和动画状态展开，后半段接上战斗状态机和双武器槽。录制用项目里的 `CharacterMovement`、`ABP_BlasterAnimationInstance`、SpringArm/FollowCamera、Enhanced Input 绑定和 `UCombatComponent` 状态机，叠字只读取 `UBlasterAnimInstance` 与组件的运行时值，不改骨骼姿势。

![3C 与双武器槽预览](../Media/Video/Team3C.webp)

[观看完整视频（30.5 秒 · 1080p · 30 fps）](../Media/Video/StellarRift-3C.mp4)

## 移动与动画蓝图

移动输入按相机朝向分解为前、右两个方向，再送进 `CharacterMovement`。`UBlasterAnimInstance::NativeUpdateAnimation` 每帧从角色和组件取状态：

| AnimInstance 字段 | 来源 | 驱动的动画行为 |
|---|---|---|
| `MoveSpeed` | 角色速度去掉 Z 分量后的长度 | `BS_IdleWalkRun` / `BS_EquippedRun` 的移动速度轴 |
| `OffsetYaw` | 移动方向与 `GetBaseAimRotation()` 的差值，经 `RInterpTo` 平滑 | 方向性跑步 BlendSpace；角色面朝瞄准方向时，横移和后退切换对应方向步态 |
| `bIsInAiring` | `CharacterMovement->IsFalling()` | `JumpStart → JumpLoop → JumpEnd` |
| `bIsCrouching` | `bIsCrouched` | 蹲姿 Idle / Crouch Walking |
| `bIsAiming`、`Aim_Yaw`、`Aim_Pitch` | `CombatComponent`、角色 Aim Offset 状态 | Hip / ADS Aim Offset |
| `TurningInPlace`、`bRotateRootBase` | `UpdateTurningInPlace` 与角色静止转向判定 | `TurningLeft / TurningRight` 和根骨修正 |

录制日志里，前进时 `MoveSpeed=540`、`OffsetYaw≈0°`；向右横移时 `OffsetYaw≈90°`，向左横移约 `-93°`。蹲姿移动时 `MoveSpeed≈270`，腾空帧 `bIsInAiring=1`。原地转身时 `AO_Yaw` 越过约 60° 阈值，`turn` 在 `TurningRight(1)`、`TurningLeft(0)`、`NotTurning(2)` 之间切换。

动画蓝图的实现值由 `BlasterCharacter.cpp` 的 `UpdateAimOffset`、`CalculateAO_Pitch`、`UpdateTurningInPlace` 和 `BlasterAnimInstance.cpp` 共同提供；角色在装备武器时由 `RotateInPlace` 将 `bUseControllerRotationYaw` 与 `bUseControllerDesiredRotation` 切到瞄准模式，装备武器会关闭 `bOrientRotationToMovement`。

## 瞄准偏移、相机和瞄准镜

`UCombatComponent::SetIsAiming` 更新复制属性 `bIsAiming`，本地 HUD 同步准星，狙击枪会调用 `ShowSniperScopeWidget`。相机本体是挂在角色上的 SpringArm 与 FollowCamera，俯仰和偏航来自控制旋转。

`ZoomedFOVInterp` 在每帧把 FollowCamera 的 FOV 插值到当前武器配置的 `ZoomedFOV`，松开瞄准后回到默认值。准星扩散在 Tick 中按移动速度、腾空、连射和瞄准状态计算：移动和空中增大，瞄准时收紧。

![Aim Offset 与开镜时的参数叠字](../Media/Screenshots/AimOffset.jpg)

## 左右手 IK 与武器握持

武器刚性挂在右手 `RightHandSocket` 下，所以右手到武器的相对旋转是常量。AnimInstance 缓存一次 `CachedHandToWeaponRotation`，之后用角色的瞄准旋转和 UpVector 计算 `WantedWeaponWorld`，再反推手部需要的 `RightHandRotation`。这样武器朝向跟随角色瞄准方向，而不是跟随动画里的手臂角度。

左手使用 FABRIK：每帧取武器上的 `LeftHandSocket` 世界位置，转换到 `hand_r` 骨骼空间得到 `LeftHandTransform`；动画蓝图另维护 `bUseFABRIK`、`bUseAimOffset`、`bUseRightTransform`，在装填、换弹、切枪、投掷等占用动作时关闭程序化修正，避免 IK 覆盖蒙太奇。切枪状态中日志可见 `FABRIK=0`，`FinishSwapWeapon` 后恢复为 1。

![双手 IK 近景](../Media/Screenshots/HandIK.jpg)

## 双武器槽与战斗状态机

角色有 `EquippedWeapon` 和 `SecondaryWeapon` 两个槽位，`OnEquippedWeapon` 把当前武器挂到右手，`OnEquipSecondaryWeapon` 把副武器挂到背包。武器槽的状态机由 `UCombatComponent::CombatState` 维护：

```text
ECS_Unoccupied
  ├─ FireButtonPressed → FireStart → FireFinish（按武器 FiringRate 计时）
  ├─ Reload() → ECS_Reloading → 动画 FinishReload / FinishShotgunReload
  ├─ ThrowingGrenade() → ECS_ThrowingGrenade → 动画释放节点
  └─ SwapWeapon() → ECS_SwappingWeapons
ECS_Reloading / ECS_ThrowingGrenade
  └─ SwapWeapon() → ECS_SwappingWeapons（StopMontageAnim 先终止旧动作）
ECS_SwappingWeapons
  └─ 动画通知 AnimSwapAttachWeapon → SwapAttachWeapon()
       ├─ EquippedWeapon ⇄ SecondaryWeapon
       ├─ 右手 Socket ⇄ 背包 Socket
       └─ 更新武器状态、HUD 图标、备弹显示
  └─ 动画结束 FinishSwapWeapon() → ECS_Unoccupied
```

换枪不是瞬间换模型：按下切换后，旧枪仍挂在右手，动画播放到 `AnimSwapAttachWeapon` 时服务器 `SwapAttachWeapon` 交换两个引用和挂点；`bFinishedSwapping` 与战斗状态到 `FinishSwapWeapon` 才恢复，避免中途瞄准、开火或再次切枪。

录制中用突击步枪和霰弹枪完成一轮完整流程：

1. 步枪在 `ECS_Unoccupied` 连续开火，弹量从 `30` 降到 `17`，HUD 实时变化。
2. 请求换弹，进入 `ECS_Reloading`，播放换弹动画。
3. 换弹动画未完成时切枪：`StopMontageAnim` 停止旧蒙太奇，进入 `ECS_SwappingWeapons`。
4. 动画通知触发后 `Primary` 从 `AssaultRifle` 变为 `Shotgun`，`Secondary` 变回 `AssaultRifle`，两把枪的右手/背包挂点交换。
5. 切枪完成后开霰弹枪，弹量 `4 → 3`；随后切回步枪，战斗状态回到 `ECS_Unoccupied`。

![切枪中途的主副武器与状态参数](../Media/Screenshots/DualSlot.jpg)

## 演示分镜与运行记录

| 片段 | 画面内容 | 主要运行时字段 |
|---|---|---|
| 移动混合 | 前进、右横移、左横移、后退 | `MoveSpeed`、`OffsetYaw`、`bIsAccelerating` |
| Aim Offset / 开镜 | AR 腰射扫视 → ADS → 狙击瞄准镜 | `Aim_Yaw`、`Aim_Pitch`、`bIsAiming`、`FOV` |
| 跳跃与蹲伏 | 跑动中起跳落地；蹲姿移动并瞄准 | `bIsInAiring`、`bIsCrouching`、`MoveSpeed` |
| 原地转身 | 静止瞄准左转、右转 | `AO_Yaw`、`TurningInPlace`、`bRotateRootBase` |
| 手持与 IK | 近景瞄准扫视 | `LeftHandTransform`、`RightHandRotation`、`bUseFABRIK` |
| 开火与换弹 | 步枪连射、HUD 弹量下降、换弹 | `CombatState`、`AmmoAmount`、`ForecastAmount` |
| 双武器槽 | 换弹中切枪、通知换挂点、霰弹开火、切回 | `EquippedWeapon`、`SecondaryWeapon`、`CombatState` |

## 源码位置

- `Showcase/Source/Blaster/Private/Character/BlasterAnimInstance.cpp`
- `Showcase/Source/Blaster/Private/Character/BlasterCharacter.cpp`
- `Showcase/Source/Blaster/Private/ActorComponent/CombatComponent.cpp`
- `Showcase/Source/Blaster/Private/Weapon/WeaponBase.cpp`

头文件位于对应的 `Showcase/Source/Blaster/Public/` 目录。
