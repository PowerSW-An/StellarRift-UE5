# 源码索引

本目录存放与开发笔记、演示视频对应的 C++ 源码，目录结构沿用开发工程。这里不是完整工程镜像，不能单独构建。

| 技术主题 | 核心代码（相对 `Showcase/Source/Blaster`） |
|---|---|
| 确定性霰弹散布 | `Private/ActorComponent/CombatComponent.cpp`、`Private/Weapon/ShotgunWeapon.cpp`、`Private/FunctionLibrary/CombatFunctionLibrary.cpp`、`Private/ActorComponent/LagCompensationComponent.cpp` |
| 客户端预测与权威弹量 | `Private/ActorComponent/CombatComponent.cpp`、`Private/Weapon/WeaponBase.cpp`、对应头文件 |
| 权威伤害、淘汰与团队结算 | `Private/Character/BlasterCharacter.cpp`、`Private/GameMode/BlasterGameModeBase.cpp`、`Private/GameMode/TeamGameMode.cpp`、`Private/PlayerStates/BlasterPlayerState.cpp` |
| 权威补给与 Buff 状态机 | `Private/ActorComponent/BuffComponent.cpp`、`Private/Pickup/*.cpp`、对应头文件 |
| 回溯与弹道 | `Private/ActorComponent/LagCompensationComponent.cpp`、`Private/Weapon/Projectile*.cpp`、`Private/Weapon/WeaponBase.cpp` |
| 动画蓝图 3C 与双武器槽 | `Private/Character/BlasterAnimInstance.cpp`、`Private/Character/BlasterCharacter.cpp`、`Private/ActorComponent/CombatComponent.cpp` |

`Showcase/Source/RewindDebug.*` 与 `Showcase/Source/NetworkPanel.*` 是原有的展示/观测层源码；录制脚本、自动化驱动和压测辅助不随公开核心源码镜像分发。

源码镜像自开发副本 `StellarRift-Dev`，与开发笔记和演示视频保持同一版本。
