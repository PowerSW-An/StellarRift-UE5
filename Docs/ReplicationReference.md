# 网络接口速查

[射击时序](NetworkReplication.md) · [项目首页](../README.md)

O 表示拥有者，S 表示服务器，M 表示服务器和相关客户端。频率一栏记录调用时机。只列有 C++ 调用路径的消息，属性按变更同步。

### RPC · 请求与单连接回执

| 函数或属性 | 触发方 | 执行方/接收者 | Ownership 条件 | 可靠性/复制条件 | 频率 | 业务理由 |
|---|---|---|---|---|---|---|
| ServerCheckMatchState | PC BeginPlay | S | 本人 PC | Reliable | 每次 BeginPlay，未限本地 | 查 GM 当前阶段 |
| ClientJoinMidGame | S 查询成功 | O | 对应 PC | Reliable | 每次有效查询 | 补阶段及四项计时参数 |
| Server_RequestServerTime | 本地 PC | S | 本人 PC | Reliable | ReceivedPlayer 及默认每 5 秒 | 上传本机请求时间 |
| Client_ReportServerTime | S | O | 对应 PC | Reliable | 每次请求 | 回显请求与服务器接收时刻 |
| Client_ShowElimAnnouncement | S 的 GM | 各 O | 逐 PC 定向 | Reliable | 每次通告逐人 | 将攻击者或受害者替换为“你” |
| Server_EquipButtonPressed | O 装备键 | S | 角色 | Reliable | 每次按下 | 按服务端重叠对象拾取，否则尝试切枪 |
| Server_LeftGame | O 返回菜单 | S | 对战角色 | Reliable | 每次有效退出 | 通知 GM 离场 |
| Server_SetIsAiming | O 或状态清理 | S | 角色的 Combat | Reliable | 设置瞄准时 | 更新瞄准与速度 |
| Server_Reload | 本地换弹或自动触发 | S | 角色的 Combat | Reliable | 每次满足条件 | 按剩余空间及备弹进入换弹 |
| Server_ThrowingGrenade | 非权威投掷 | S | 角色的 Combat | Reliable | 每次开始 | 检查数量、扣雷、切动作 |
| Server_SendHostGrenade | 非权威持雷切换 | S | 角色的 Combat | Reliable | 暂停或松手 | 传暂停标志，并非主机身份 |
| Server_LaunchGrenade | 本地 LaunchGrenade | S | 角色的 Combat | Reliable | 每次释放回调 | 使用手雷网格位置与目标生成投射物 |
| Server_Fire | O 普通开火 | S | 角色的 Combat | Reliable | 每发 | 扣弹与普通射击分流 |
| Server_ShotgunFire | O 霰弹开火 | S | 角色的 Combat | Reliable | 每发而非每弹丸 | 查序号、重算散射、结算 |
| Client_ReceiveAuthAmmo | S SpendAmmo | O | 武器→角色→PC | Reliable | 每次扣弹 | 对账预测中的在途子弹 |

### RPC · 多播

| 函数或属性 | 触发方 | 执行方/接收者 | Ownership 条件 | 可靠性/复制条件 | 频率 | 业务理由 |
|---|---|---|---|---|---|---|
| Multicast_Fire | S 非回溯 | M | 角色相关；本控跳过 | Reliable | 每次该分支 | 远端开火及服务器武器逻辑 |
| Multicast_RewindFire | S 已查询回溯 | M | 同上 | Reliable | 每次完成查询含未命中 | 按返回点开火 |
| Multicast_ShotgunFire | S 霰弹 | M | 同上 | Reliable | 每次通过检查 | 使用权威种子重建表现 |
| MulticastGainTheCrown / MulticastLoseTheCrown | GS 排名变化等 | M | 角色相关 | Reliable | 获得或失去领先 | 冠冕特效；本地初始化也有调用 |
| MulticastElim | S 淘汰或离场 | M | 角色相关 | Unreliable | 每次 Elim | 设置淘汰、禁移动及延时回调 |
| Multicast_SetMoveSpeed / Multicast_SetJumpZVelocity | Buff 生效或恢复 | M | 角色相关 | Reliable | 各在施加和恢复时 | 同步速度或跳速，不是持久快照 |
| ProjectileActor::Multicast_ShotFX | 投射物碰撞路径 | M | 投射物相关 | Reliable | 碰撞处理时 | 表现与销毁 |
| Multicast_RemoveFXAndSound | 火箭碰撞路径 | M | 投射物相关 | Unreliable | 碰撞处理时 | 停止持续视听效果 |

### 属性 · 从服务器到相关副本

“默认”指 `DOREPLIFETIME` 无额外字段条件，仍受 Actor 相关性、网络调度和变化检测约束；Notify 为接收端 `OnRep_*`，不是另一条 RPC。条件与回调分开计数。

| 函数或属性 | 触发方 | 执行方/接收者 | Ownership 条件 | 可靠性/复制条件 | 频率 | 业务理由 |
|---|---|---|---|---|---|---|
| MatchState | S 阶段变化或查询 | O | PC 相关性 | 默认 + Notify | 阶段切换 | 更新比赛 UI |
| bShowTeamScore | S 开赛 | O | PC 相关性 | 默认 + Notify | 显示模式变化 | 初始化或隐藏队分 |
| OverlappingWeapon | S 重叠事件 | O | 角色拥有者 | COND_OwnerOnly + Notify | 进入或离开 | 拾取提示 |
| CurrentHealth / CurrentShield | S 伤害或恢复 | 相关端 | 角色相关 | 默认 + 各自 Notify | 数值变化 | HUD、受击动画 |
| bDisableGameplay | S 淘汰或冷却 | 相关端 | 角色相关 | 默认，普通字段 | 允许操作变化 | 输入门槛 |
| EquippedWeapon / SecondaryWeapon / TheFlag | S 装备或交换 | 相关端 | 角色相关 | 默认 + 各自 Notify | 引用变化 | 右手、背包、旗帜挂接 |
| bIsAiming | S 瞄准请求 | 相关端 | 角色相关 | 默认 + Notify | 瞄准切换 | 本控用按键状态覆盖回传值 |
| CombatState | S 动作转换 | 相关端 | 角色相关 | 默认 + Notify | 状态改变 | 停旧动作，换弹、续射、投掷或切枪 |
| Grenades | S 扣雷 | 相关端 | 角色相关 | 默认 + Notify | 数量变化 | 更新 HUD |
| bIsHostGrenade | S 持雷切换 | 相关端 | 角色相关 | 默认 + Notify | 暂停或恢复 | 控制蒙太奇 |
| bIsHoldingFlag | S 持旗状态 | 相关端 | 角色相关 | 默认 + Notify | 持旗变化 | 本控持旗下蹲 |
| CarriedAmmoAmount | S 备弹计算 | O | 角色拥有者 | COND_OwnerOnly + Notify | 换枪、装填、补给 | 当前类型备弹与霰弹装填结束 |
| WeaponState | S 装备或掉落 | 相关端 | 武器相关 | 默认 + Notify | 状态变化 | 切碰撞、物理与描边 |
| AmmoAmount | S 扣弹或装填 | 相关端 | 武器相关，非仅 O | 默认 + Notify | 弹匣变化 | 重置预测、刷 HUD、满匣结束装填 |
| Defeat / TeamType | S 统计或分队 | 相关端 | PS 相关 | 默认 + 各自 Notify | 死亡或队伍变化 | 个人统计和角色队色 |
| PlayerStateTopScoreArray | S 排名维护 | 相关端 | GS 相关 | 默认，普通字段 | 领先集合变化 | 结算名单 |
| BlueTeamScore / RedTeamScore | S 计分 | 相关端 | GS 相关 | 默认 + 各自 Notify | 队分变化 | 本地队分文本 |
