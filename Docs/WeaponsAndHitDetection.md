# 武器与命中判定

[返回首页](../README.md) · [整体架构](Architecture.md) · [武器动画与状态机](WeaponSystem.md) · [服务器回溯](LagCompensation.md)

## 开火路径与服务器职责

武器系统都挂在上层的 `AWeaponBase` 下，但不同武器的命中模型不一样。`UCombatComponent` 负责装备、瞄准、射速、装填和切换，具体开火时再按 `FireType` 走三条路径：

| 路径 | 代表武器 | 一次开火需要解决的问题 |
|---|---|---|
| HitScan | 手枪、冲锋枪、狙击枪 | 起点到瞄准点之间，哪一条历史或当前射线先命中 |
| Shotgun | 霰弹枪 | 同一时刻的多粒弹丸怎样在各端保持相同散布 |
| Projectile | 突击步枪、火箭筒、榴弹发射器 | 弹体飞行轨迹每个采样点对应目标哪个历史姿态 |

客户端负责输入、动画和本地反馈；服务器负责扣弹、命中、伤害和同步给其他客户端。具体接口见[网络同步](NetworkReplication.md)和[服务器回溯](LagCompensation.md)。

## 霰弹枪：只传散布参数

霰弹枪每枪不在网络上发送所有弹丸的终点，只传枪口、瞄准点、`ShotIndex` 和用于本地预测的种子。服务器不直接采用这个预测种子，而是读取服务端 `PlayerState` 的 `PlayerId`，结合本次 `ShotIndex` 重新派生 `AuthSeed`。

![霰弹散射：参数上传、服务器重建与逐弹丸判定](../Media/Diagrams/ShotgunDeterminism.svg)

### 随机流与采样

`ShotgunTraceEndWithScatter` 在一次开火中只创建一次局部 `FRandomStream`，每粒弹丸依次取方向和半径，所以调用顺序固定时，同一组参数会得到同一组方向。其他系统使用随机数也不会扰动这组样本。

```text
center = muzzle + normalize(aim - muzzle) * DistanceToSphere
rng = FRandomStream(seed)
for i in 0 .. NumberOfPellets-1:
    dir = rng.VRand()
    radius = rng.FRandRange(0, SphereRadius)
    point = muzzle + normalize(center + dir * radius - muzzle) * TRACE_LENGTH
```

客户端发请求时先用预测种子播放本地弹道；服务器派生 `AuthSeed` 后，用自己重建的方向做权威命中检查，再把 `AuthSeed` 放进多播参数，其他客户端按相同种子重建可见弹道。即使客户端请求里的预测种子被改动，服务器伤害仍然来自它自己的 `AuthSeed`。

### 一次查帧，多粒求交，按人结算

开启服务器回溯时，`ServerFireSideCheckPoints` 对每个候选目标只做一次 `ServerSideRewind(target, HitTime)`；这一帧姿态中的 18 个骨骼盒供整组弹丸复用。每粒弹丸独立选最近无遮挡命中并区分头、身伤害，结果先累加到 `TMap<AActor*, float>`，最后每个目标只调用一次 `ApplyDamage`。

因此增加弹丸数时，变重的是本地射线与盒测试，而不是网络请求里逐粒追加终点；同一目标被多粒命中也不会触发多次淘汰或加分。

### 运行时画面

![霰弹枪开火与散布画面](../Media/Screenshots/ShotgunDeterminism.jpg)

演示中的霰弹枪命中走的是服务器历史和当前工程真实的开火路径；画面叠字与回溯碰撞盒来自录制构建，正常游戏下不会常驻。

### 对应源码

- `Showcase/Source/Blaster/Private/ActorComponent/CombatComponent.cpp`：`ShotgunFire`、`Local_ShotgunFire`、`Server_ShotgunFire_Implementation`
- `Showcase/Source/Blaster/Private/FunctionLibrary/CombatFunctionLibrary.cpp`：`DeriveShotgunSeed`
- `Showcase/Source/Blaster/Private/Weapon/ShotgunWeapon.cpp`：散射采样与弹丸追踪
- `Showcase/Source/Blaster/Private/ActorComponent/LagCompensationComponent.cpp`：`ServerFireSideCheckPoints`、`ApplyHitActorDamageResults`

## HitScan 与抛射物的回溯

狙击枪、手枪和冲锋枪走 HitScan。服务器用接收时刻减估算单程延迟得到一个 `HitTime`，从角色历史帧中插值出一个姿态，然后用一条枪口射线检查命中盒并按距离选择最近的无遮挡命中。历史存在时，角色本体不会真的被传送到过去。

抛射物则不同：服务器在弹体飞行过程中持续记录位置和时间，命中检查后再把轨迹看成相邻采样点组成的折线，每段用“该段起始时间 − OWTT”找目标当时的历史姿态，以弹体半径扩张后的碰撞盒求交，优先最早命中的轨迹段。`ProjectileActor` 的轨迹数组和 `LagCompensationComponent::ServerBallisticTrailCheck` 对应这一路径。

![HitScan：实时跑动目标与历史姿态](../Media/Screenshots/Rewind.jpg)

![抛射物：逐段历史姿态与最终命中姿态](../Media/Screenshots/Projectile.jpg)

两种路径的几何、时间戳和命中顺序详见 [服务器回溯](LagCompensation.md)。
