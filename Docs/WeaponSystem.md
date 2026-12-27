# 武器、装填与动作状态

[首页](../README.md) · [射击同步](NetworkReplication.md) · [命中判定](LagCompensation.md)

武器与弹体分别继承自 `AWeaponBase` 和 `AProjectileActor`。武器管理枪口、弹药与开火表现，弹体独立处理运动、碰撞和销毁。发射火箭后切换武器不会中断已生成弹体的飞行。

```mermaid
classDiagram
    AActor <|-- AWeaponBase
    AWeaponBase <|-- AHitScanWeapon
    AHitScanWeapon <|-- AShotgunWeapon
    AWeaponBase <|-- AProjectileWeaponBase
    AWeaponBase <|-- AFlag
    AProjectileWeaponBase --> AProjectileActor : Spawn
    AActor <|-- AProjectileActor
    AProjectileActor <|-- AProjectileBullet
    AProjectileActor <|-- AProjectileRocket
    AProjectileActor <|-- AProjectileGrenade
```

## 双武器槽

`AWeaponBase` 在服务器监听拾取范围。角色的 `OverlappingWeapon` 只复制给本人，用来显示拾取提示。按下装备键后，服务器根据候选对象和主副槽占用情况处理装备；附近没有可拾取武器而双槽都有枪时，同一个按键用于切枪。

主武器挂在手上，副武器挂在背后。`EquippedWeapon` 与 `SecondaryWeapon` 复制到其他客户端后，对应的 `OnRep` 根据引用恢复挂点。枪的 `Owner` 则决定弹量回执发给哪位玩家。

换枪动画里有两个时刻：`AnimSwapAttachWeapon` 负责交换槽位和挂点，`FinishSwapWeapon` 让角色回到可操作状态。这样换枪键按下时旧枪仍在手上，手伸向背包时才发生交换。

## 战斗状态机

```mermaid
stateDiagram-v2
    [*] --> Unoccupied
    Unoccupied --> Unoccupied : 开火与射速计时
    Unoccupied --> Reloading : 请求装填
    Reloading --> Reloading : 霰弹逐发入膛
    Reloading --> Unoccupied : 装填完成或霰弹开火
    Unoccupied --> ThrowingGrenade : 开始投掷
    ThrowingGrenade --> Unoccupied : 收回武器
    Unoccupied --> SwappingWeapons : 切枪
    Reloading --> SwappingWeapons : 停止换弹
    ThrowingGrenade --> SwappingWeapons : 停止投掷
    SwappingWeapons --> Unoccupied : 动画结束
```

开火没有单独占用一个持续动作状态。`FireStart` 设置冷却，计时器按武器射速触发 `FireFinish`；自动武器在按键仍按下时继续尝试下一发。瞄准单独控制移动速度和相机 FOV，因此可以保持瞄准连射。

### 两种装填节奏

- **弹匣式**：服务器计算 `min(弹匣容量 − 当前弹量, 对应口径备弹)`，到 `FinishReload` 时从库存划转。
- **逐发式**：`FinishShotgunReload` 每次转移一发。满匣或备弹用尽就跳到 `ShotgunEnd`；一发装完、局部换弹锁释放后，可以打断剩下的动作开火。

手雷也有独立的动作节点。开始投掷时把枪挂到左手，显示手雷网格；按住可停在持雷动作，松开后继续。到释放节点才提交目标位置，由服务器从手雷网格所在位置生成弹体。

## 三条开火路径

| 入口 | 请求与判定 | 代表武器 |
|---|---|---|
| `HitScanFire` | 传量化起点和目标。满足回溯条件时检查历史盒，否则走当前帧枪口射线 | 狙击枪、手枪、冲锋枪 |
| `ShotgunFire` | 传枪口、目标、序号和种子。服务器重建各粒散布，按受击角色汇总伤害 | 霰弹枪 |
| `ProjectileFire` | 弹体独立飞行。直接命中的回溯按轨迹分段检测；火箭和榴弹的爆炸伤害按距离衰减 | 突击步枪、火箭筒、榴弹发射器 |

## 霰弹枪的确定性散布

一次开火只发送一份 `FShotgunFireParams`：两个量化位置、一个 `uint16` 射击序号和一个 `int32` 种子。网络上传输生成散布所需的输入，弹丸数量增加时无需逐粒追加射线终点。

```mermaid
sequenceDiagram
    participant C as 射手客户端
    participant S as 服务器
    participant R as 其他相关客户端
    C->>C: 递增 ShotIndex，派生预测种子并播放散布
    C->>S: Server_ShotgunFire 起点、目标、序号、种子
    S->>S: 检查下一序号、武器与弹量
    S->>S: 用服务端 PlayerId 和 ShotIndex 重算 AuthSeed
    S->>S: 重建射线，逐粒检测，按目标汇总伤害
    S-->>R: Multicast_ShotgunFire 携带 AuthSeed
    R->>R: 用相同随机流重建弹丸方向
    S-->>C: 本控角色跳过重复播放
```

### 一次开火对应一个随机流

`BuildShotgunSeed` 从射手的 PlayerState 取出玩家 ID，调用 `DeriveShotgunSeed(PlayerId, ShotIndex)`。服务器要求本次序号等于 `uint16(LastAcceptedShotIndex + 1)`，判定时使用自行派生的种子。客户端上报的预测种子不会直接决定服务器散布。

`ShotgunTraceEndWithScatter` 在瞄准方向上放置一个采样球，用这次开火的种子初始化局部 `FRandomStream`。随机流在循环外创建，每粒弹丸依次取一个方向和一段径向距离：

```text
center = muzzle + normalize(aim - muzzle) * DistanceToSphere
stream = FRandomStream(seed)
repeat NumberOfPellets times:
    direction = stream.VRand()
    radius    = stream.FRandRange(0, SphereRadius)
    sample    = center + direction * radius
    endpoint  = muzzle + normalize(sample - muzzle) * TRACE_LENGTH
```

局部随机流独立于其他游戏逻辑的随机调用。给定相同的起点、瞄准点、武器参数、种子和取样顺序，就能重建同一组方向。相同种子本身不代表不同位置的两把枪会打到同一组世界坐标。

### 一次查帧，多粒判定，按人结算

`ServerFireSideCheckPoints` 对每个候选角色查询一次开火时刻的姿态。所有弹丸复用这些历史盒，但各自独立选择最近的无遮挡命中。`ApplyHitActorDamageResults` 用 `TMap<AActor*, float>` 累计伤害。

例如，三粒命中甲的身体、一粒命中甲的头部、两粒命中乙的身体，服务器给甲结算 `3 × Damage + HeadDamage`，给乙结算 `2 × Damage`。每个目标只调用一次 `ApplyDamage`，同时保留每粒弹丸的部位伤害差异。

## 武器离开角色后

武器的寿命可以长于持有它的角色。淘汰时服务器先保存主副武器引用并清空槽位，再核对每把枪的 Owner。默认枪按配置销毁，可拾取武器保留世界变换脱离角色，恢复物理和拾取范围。旧角色稍后销毁时，已经释放出去的武器不会再从原槽位取出。

[弹道回溯](LagCompensation.md#弹道回溯) · [战斗状态与网络面板源码](../Showcase/Source/NetworkPanel.cpp)
