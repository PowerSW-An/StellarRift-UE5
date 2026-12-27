# 多人射击的网络同步

[首页](../README.md) · [RPC 与复制属性速查](ReplicationReference.md) · [战斗状态机](WeaponSystem.md) · [服务器回溯](LagCompensation.md)

开火动画在射手客户端立即播放，不等待服务器响应。服务器扣减弹量、判定命中并结算伤害，再通过定向回执、多播和属性复制分别同步弹量、开火表现与血盾状态。

![远端射手使用 HitScan 且开启回溯时的时序](../Media/Diagrams/Network.svg)

## 一发狙击枪子弹

以远端玩家使用开启回溯的狙击枪为例：

```mermaid
sequenceDiagram
    participant O as 射手客户端
    participant S as 服务器 Combat
    participant R as 服务器回溯组件
    participant V as 受击角色
    participant P as 其他相关客户端
    O->>O: CanFire、预测弹量、Local_Fire
    O->>S: Server_Fire 起点与目标点
    S->>S: 检查武器与余弹、SpendAmmo
    S-->>O: Client_ReceiveAuthAmmo
    S->>R: ServerFireSideCheck
    R-->>S: 最近可见命中或未命中点
    opt 命中且满足伤害条件
        S->>V: ApplyDamage
        V->>V: 队伍规则、护盾、生命值
        V-->>P: 复制血盾变化
    end
    S-->>P: Multicast_RewindFire
    S-->>O: 本地已播放，跳过重播
```

图中箭头表示业务调用的先后。弹量属于武器，血盾属于受击角色，各连接接收这些对象的更新时间可能不同。

## 弹匣预测与校正

`AmmoAmount` 是服务器维护的弹匣数量，`ForecastAmount` 用于本地 HUD，`Sequence` 记录还有多少发在等待服务器回复。射手连续开火时，本地先扣预测值。收到 `Client_ReceiveAuthAmmo` 后先确认一发，再从服务器回传的余量中减去仍在途的请求。

举例：弹匣原有 30 发，连续开了 3 枪，HUD 先显示 27。第一条扣弹回执给出 29，仍有两发在途，因此回执路径计算 `29 − 2 = 27`。这个例子只描述回执计算；`AmmoAmount` 的属性通知也会刷新本地弹量。

## 哪些数据发给谁

| 数据 | 接收者 | 选用方式 |
|---|---|---|
| 场景中的候选武器、当前枪型备弹 | 角色拥有者 | `COND_OwnerOnly`，仅向所属客户端同步拾取提示和备弹数量 |
| 开火、霰弹散布参数 | 相关客户端 | 多播触发当次表现，射手跳过已经在本地播放的动作 |
| 主副枪、瞄准、换弹、投掷与切枪 | 相关角色副本 | 复制引用或状态，`OnRep` 对应更新挂点、速度和蒙太奇 |
| 个人得分、死亡次数、队伍 | 各玩家的 PlayerState 副本 | 独立于本次生成的 Pawn，重生后继续使用 |
| 队伍比分、当前领先者 | GameState 副本 | 保持当前比赛结果，供战斗 HUD 和结算公告读取 |

## 两种时间计算

**比赛倒计时**通过 `Server_RequestServerTime` 和 `Client_ReportServerTime` 估算客户端与服务器的时钟差。迟加入玩家拿到阶段和起始时间后就能计算剩余时间。

**命中回溯**由服务器根据请求到达时刻和射手的 Ping 估算。普通 HitScan 开火 RPC 不携带客户端自行指定的受害者、伤害值或精确时间戳。

[接口表](ReplicationReference.md)列出对应函数、方向、所有权与可靠性。[网络 HUD](../Showcase/Source/NetworkPanel.cpp)可在本地观察网络角色、Ping、丢包与弹量。
