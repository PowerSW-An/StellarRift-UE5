# Server-Side Rewind：用历史姿态做命中判定

[首页](../README.md) · [网络时序](NetworkReplication.md) · [武器系统](WeaponSystem.md)

`ULagCompensationComponent` 在服务器上保存角色姿态历史。**单射线和霰弹都查询一个时刻，抛射物沿飞行轨迹查询多个时刻。** 三条路径共用历史帧和局部空间求交函数，区别在于时间采样和命中排序。

![单射线、确定性霰弹和分段弹道](../Media/Diagrams/ShotModels.svg)

[霰弹随机种子](WeaponSystem.md#霰弹枪的确定性散布) · [弹道回溯](#弹道回溯)

## 1. 确定查询时刻

普通 HitScan 请求只携带起点和目标点。服务器从射手的 `PlayerState` 取 Ping，在自己的世界时间轴上估算开火时刻。`GetOWTTTime` 同时完成半往返估算和毫秒到秒的转换。

```text
oneWaySeconds = clamp(pingMs / 2000, 0.02, 0.6)
queryTime     = serverReceiveTime - oneWaySeconds
```

这里用的是估计值。计分板倒计时使用的客户端时钟同步是另一条路径，开火请求不直接传递客户端时钟。

## 2. 从离散采样重建姿态

`ABlasterCharacter` 创建 18 个命名碰撞盒，覆盖头、躯干、四肢等部位。权威端 `ULagCompensationComponent` 在 Tick 中记录 `FFramePackage`。一帧包含时间、角色位置，以及从部位名到 `FBoxInformation` 的映射。盒数据包括世界中心、旋转和缩放后的半尺寸。

历史用双向链表保存，新帧放在头部，过时帧从尾部移除。默认窗口为 1 秒。`ServerSideRewind` 从新向旧查询，优先直接使用精确采样。比最旧帧更早的请求跳过该目标；比最新帧还新的查询直接使用最新姿态。

命中时刻位于两帧之间时，按部位名匹配双方都有的盒：

```text
alpha    = clamp((queryTime - older.time) / (younger.time - older.time), 0, 1)
center   = Lerp(older.center, younger.center, alpha)
rotation = Slerp(older.rotation, younger.rotation, alpha)
extent   = younger.extent
```

旋转转成四元数做球面插值，避免直接插值欧拉角时跨过 ±180° 产生绕转。两次采样的时间差接近零时直接取较新帧。

## 3. 单射线与旋转盒求交

`ServerFireSideCheck` 从 GameState 取得角色，跳过射手和已经淘汰的目标。取得历史姿态后，先按射程、前向投影和目标中心到射线的距离排除明显不相交的角色。只有留下的候选才逐盒检查。

`ServerFireSideCheckHitActorBox` 用盒变换的逆变换处理射线段两端。旋转盒在自己的局部空间里就是一个轴对齐盒，因此可以逐轴计算线段落在盒内的参数区间。

```text
P(t) = localStart + t * (localEnd - localStart), 0 ≤ t ≤ 1

t0 = (-extent - start) / delta
t1 = ( extent - start) / delta
enter = max(enter, min(t0, t1))
exit  = min(exit,  max(t0, t1))
```

- **平行轴**：方向分量接近零时，起点在该轴区间外就直接排除，否则这个轴不缩小区间。
- **区间相交**：`enter > exit` 表示三轴没有共同区间。`exit < 0` 或 `enter > 1` 则交点不在线段范围内。
- **起点在盒内**：取 `max(0, enter)` 作为首次接触参数。最后把交点变回世界坐标，用距离比较先后。

先在角色内部选最近的盒，再用当前世界的静态、动态物体做遮挡检测，最后选全局最近的可见命中。只有最近盒的键名为 `head` 才算爆头。这样射线先经过手臂再经过头部时，判定依据是实际先后顺序。角色姿态会回溯，移动掩体按查询时的场景处理。

![单射线回溯与最近命中选择](../Media/Diagrams/SSR.svg)

## 4. 霰弹：多条射线共用一份历史姿态

霰弹的多条射线共用一次开火时刻。`ServerFireSideCheckPoints` 先缓存各目标在这一时刻的姿态，再逐粒检测，避免每粒弹丸都重新查找同一个角色的历史帧。`ApplyHitActorDamageResults` 用浮点数按受击目标汇总头部和身体伤害。

散布由 `DeriveShotgunSeed(PlayerId, ShotIndex)` 和局部随机流重建。**随机种子决定每粒弹丸往哪里飞，查询时刻决定用目标的哪一帧姿态。** [散布重建流程与伤害算例](WeaponSystem.md#霰弹枪的确定性散布)

## 弹道回溯

瞬时射线用开火时刻的姿态检查整条射线。抛射物有飞行时间，目标可能在发射之后才跑进弹道。把所有轨迹段都拿去和开火时的姿态求交，会漏掉这种中途相遇的情况。

### 记录真实飞行轨迹

`AProjectileActor::Tick` 在权威端按 `TrailMinInterval` 采集弹体位置，分别写入 `TrailLocations` 和 `TrailTimes`。超过 `TrailMaxPoints` 后同步移除最旧的位置与时间。相邻两次采样连成线段，因此重力造成的弯曲路径由一系列短线段表示，不用从枪口向最终位置拉一条直线。

`TryResolveByReplay` 在结算时补入终点，取射手的单程延迟 `BackTime`，将位置、时间数组和碰撞半径交给 `ServerBallisticTrailCheck`。`bRewindResolved` 确保同一弹体的命中回调和 `EndPlay` 不会各执行一次回放。

### 每一段都有自己的查询时间

```text
segment[i] = P[i] → P[i+1]
query[i]   = TrailTimes[i] - BackTime
pose[i]    = sampleTargetHistory(query[i])
extent[i]  = pose[i].boxExtent + (radius, radius, radius)
```

以单程延迟 50 ms 为例，以下为示意数据。三个轨迹段分别使用**段起点**对应的目标姿态，而不是在整条曲线上使用一帧固定姿态。

| 弹体轨迹段 | 段起点时间 | 目标查询时间 | 示例相交结果 |
|---|---:|---:|---|
| P0 → P1 | 1,000 ms | 950 ms | 目标在弹道左侧 |
| P1 → P2 | 1,020 ms | 970 ms | 目标进入弹道，首次相交 |
| P2 → P3 | 1,040 ms | 990 ms | 已有更早的命中，无需继续检测 |

### 先查时间和范围，再逐盒求交

1. **时间筛选**：用轨迹首尾时间减去 `BackTime`，排除历史窗口与整段飞行时间没有交集的角色。
2. **空间筛选**：用全部轨迹点建立包围盒，按弹体半径扩张；目标侧使用历史首尾位置以及胶囊半高构造候选范围，排除不相交的候选。
3. **单向查帧**：每个候选从最旧历史帧开始，随段时间递增推进 `Older` 和 `Younger`。命中采样时刻直接取帧，否则插值。对于 F 帧历史、S 段轨迹，每个候选的游标推进和分段遍历合计为 `O(F + S)`，不含逐盒相交开销。
4. **近似弹体体积**：将历史盒三轴半尺寸各增加 `Radius`，再复用 `ServerFireSideCheckHitActorBox` 检查当前短线段。这样保留了弹体宽度的容差，计算仍采用线段与盒求交。
5. **选择最早命中**：先比较 `BestSegment`，段号相同再比较 `HitDistance`。后段交点即使离该段起点更近，也不会覆盖前段命中。

这套排序处理的是弹体与角色的直接相交。火箭撞击和榴弹爆炸的范围伤害按爆心距离衰减，属于另一条伤害结算路径。

## 单射线快照

`BeginShot` 过滤非 HitScan 请求，`Observe` 保存参与求交的姿态和相邻帧。快照独立于角色历史队列，冻结快照不会中断服务器的姿态采样。

[快照数据结构](../Showcase/Source/RewindDebug.h) · [绘制与取样](../Showcase/Source/RewindDebug.cpp)
