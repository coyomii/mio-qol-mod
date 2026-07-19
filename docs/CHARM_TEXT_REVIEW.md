# 护符数值文本替换审核稿

本文件记录已经人工审核并批准的替换文。`1.3.0` 会把下列 42 条简中/英文文本加入运行时本地化 Hook；本文件同时保留原文与实际替换文，便于后续复核。

语言选择与游戏内面板共用 `settings.ini` 的 `[ui] language=auto|zh-CN|en-US`。编辑原则是原文能不改就不改，只在原文的模糊表述处补充已经确认的数值、时间或条件，并保留原版按钮图标标签。技术分析和边界条件继续放在 `CHARMS.md`，不塞入游戏内描述。`raw damage` / “原始伤害”指进入最终 `(base + upgrade) × modifier × acc_percent` 公式之前的伤害分量。

## 逐项对照

### 1. GLIDE_STATIC — 萤火虫 / Firefly

- 原始简中：按 `<icon><Btn_glide></icon>` 使用滑翔翼时，可以在秘奥周围产生一片静态风暴，对敌人造成持续伤害。
- 建议简中：按 `<icon><Btn_glide></icon>` 使用滑翔翼时，可以在秘奥周围产生一片静态风暴，每 0.5s 对敌人造成 50 原始伤害。
- Original English: Using the Sail with `<icon><Btn_glide></icon>` generates a static storm around Mio that deals damage to enemies over time.
- Proposed English: Using the Sail with `<icon><Btn_glide></icon>` generates a static storm around Mio that deals 50 raw damage to enemies every 0.5 s.

### 2. HEAL_GROUND — 感激 / Gratitude

- 原始简中：秘奥在地面短暂停留时，可以获得一个附加保护层，不可叠加。
- 建议简中：秘奥在地面停留5s后，可以获得一个附加保护层，不可叠加。
- Original English: Restores an extra layer of protection (non-stackable) when Mio stays on the ground for a short time.
- Proposed English: Restores an extra layer of protection (non-stackable) when Mio stays on the ground for 5.0 seconds.

### 3. HOOK_SLASH — 尖锐发夹 / Sharpened Hairpin

- 原始简中：对敌人使用「发夹」时，可以按 `<icon><Btn_slash></icon>` 切割敌人。
- 建议简中：对敌人使用「发夹」时，可以按 `<icon><Btn_slash></icon>` 切割敌人。攻击等级 0–5 造成 180/195/215/240/270/300 原始伤害；精准命中时伤害为 1.5 倍。
- Original English: Grants the ability to slice enemies with `<icon><Btn_slash></icon>` when using the Hairpin on them.
- Proposed English: Grants the ability to slice enemies with `<icon><Btn_slash></icon>` when using the Hairpin on them. Attack Power levels 0–5 deal 180/195/215/240/270/300 raw damage; a precision hit deals 1.5x damage.

### 4. ALEXANDERS_FATE — 亚历山大的命运 / Alexander's Fate

- 原始简中：死亡时不会失去「母贝液滴」。
- 建议简中：死亡时不会失去「母贝液滴」。
- Original English: Nacre Droplets are no longer lost upon death.
- Proposed English: Nacre Droplets are no longer lost upon death.

### 5. CARLO_HOOK — 故障尾迹 / Glitch Trail

- 原始简中：对任意目标使用「发夹」之后，留下一条尾迹，可以对敌人造成伤害。
- 建议简中：对任意目标使用「发夹」之后，留下一条持续2.0秒的尾迹，可以对敌人造成 50 原始伤害。
- Original English: Leaves a trail that hurts enemies after using the Hairpin on any target.
- Proposed English: Leaves a trail lasting 2.0 seconds that deals 50 raw damage to enemies after using the Hairpin on any target.

### 6. DECOY — 残影 / Afterimage

- 原始简中：按 `<icon><Btn_hook></icon>` 使用「发夹」，产生一个诱饵，敌人会优先攻击此诱饵。经过短暂的延迟之后，诱饵就会爆炸。
- 建议简中：按 `<icon><Btn_hook></icon>` 使使用「发夹」，产生一个诱饵，敌人会优先攻击此诱饵。经过 2.0 秒的延迟之后，诱饵就会爆炸。攻击等级 0–5 造成 80/100/125/160/200/250 原始伤害。
- Original English: Using the Hairpin with `<icon><Btn_hook></icon>` generates a decoy that enemies will target first. The decoy explodes after a short delay.
- Proposed English: Using the Hairpin with `<icon><Btn_hook></icon>` generates a decoy that enemies will target first. The decoy explodes after 2.0 seconds. Attack Power levels 0–5 deal 80/100/125/160/200/250 raw damage.

### 7. ORB_BLOCK — 碎裂闪避 / Splintering Dodge

- 原始简中：用 `<icon><Btn_parry></icon>` 闪躲攻击会生成一个能量碎片。
- 建议简中：用 `<icon><Btn_parry></icon>` 闪躲攻击会生成一个能量碎片。
- Original English: Dodging an attack with `<icon><Btn_parry></icon>` generates an Energy Shard.
- Proposed English: Dodging an attack with `<icon><Btn_parry></icon>` generates an Energy Shard.

### 8. PACIFIC — 阿丝玛的意志 / Asma's Will

- 原始简中：敌人不会攻击秘奥，除非秘奥率先发起攻击，头目除外。
- 建议简中：敌人不会攻击秘奥，除非秘奥率先发起攻击，头目除外。
- Original English: Enemies (bosses excluded) don't attack Mio as long as she doesn't strike first.
- Proposed English: Enemies (bosses excluded) don't attack Mio as long as she doesn't strike first.

### 9. SCRAP_ATTACK — 母贝过载 / Nacre Overload

- 原始简中：每携带一点「母贝液滴」，都会提高对敌人造成的伤害。攻击每次击中敌人都会消耗液滴，但是敌人死亡之后，所有的液滴都会恢复。
- 建议简中：携带 n 点「母贝液滴」时，原始伤害增加 `250 × n / (n + 5000)` 。攻击每次击中敌人都会消耗液滴，但是敌人死亡之后，所有的液滴都会恢复。
- Original English: Damage inflicted on enemies increases for each Nacre Droplet carried. Each attack dealt to an enemy will use Droplets, but all Droplets will be recovered when the enemy dies.
- Proposed English: While carrying n Nacre Droplets, damage inflicted on enemies gains `250 × n / (n + 5000)` raw damage. Each attack dealt to an enemy will use Droplets, but all Droplets will be recovered when the enemy dies.

### 10. TURBO_GLIDE — 太阳帆 / Sunsail

- 原始简中：加快滑翔翼的速度，但也增加能量消耗。
- 建议简中：滑翔翼的速度和能量消耗增加 50% 。
- Original English: Increases gliding speed while using the Sail, but also increases its energy consumption.
- Proposed English: Increases gliding speed while using the Sail and its energy consumption by 50%.

### 11. VAMPIRE — 附加镀层处理器 / Extra-Coating Processor

- 原始简中：每击败 3 个敌人，都会获得一个附加保护层，不可叠加。
- 建议简中：每击败 3 个敌人，都会获得一个附加保护层，不可叠加。
- Original English: Creates an extra layer of protection (non-stackable) for every 3 enemies defeated.
- Proposed English: Creates an extra layer of protection (non-stackable) for every 3 enemies defeated.

### 12. BERSERKER — 「手」之贪欲 / The Hand's Greed

- 原始简中：秘奥每失去一层保护，就会提高对敌人造成的伤害。
- 建议简中：秘奥每失去一层保护，对敌人造成的原始伤害提高 5 。
- Original English: Damage inflicted on enemies increases for each layer of protection that Mio has already lost.
- Proposed English: Damage inflicted on enemies increases by 5 raw damage for each layer of protection that Mio has already lost.

### 13. BETTER_DODGE — 增强式闪避 / Enhanced Dodge

- 原始简中：按 `<icon><Btn_parry></icon>` 闪避攻击的时机延长。
- 建议简中：`<icon><Btn_parry></icon>` 闪避窗口从 20 帧增加到 28 帧（约 0.333→0.467 秒）；与「非完美聚焦」同装时为 18 帧（约 0.300 秒）。
- Original English: Dodging attacks with `<icon><Btn_parry></icon>` has an increased timing.
- Proposed English: Dodging attacks with `<icon><Btn_parry></icon>` has an increased timing, from 20 to 28 frames (about 0.333→0.467 s). With Imperfect Focus, the timing is 18 frames (about 0.300 s).

### 14. BIG_ENERGY_DRAIN — 能量榨取 / Energy Leecher

- 原始简中：大幅增加攻击敌人时恢复的能量。
- 建议简中：攻击敌人时恢复的能量从 20 增加到 110 ，上限 100 。
- Original English: Large increase to energy recovered when attacking an enemy.
- Proposed English: Increases energy recovered when attacking an enemy from 20 to 110, up to the maximum of 100.

### 15. COUNTER_ATTACK — 应对措施 / Counter Measures

- 原始简中：按 `<icon><Btn_parry></icon>` 闪避一次攻击，可以对敌人造成“锁定目标”状态。
- 建议简中：用 `<icon><Btn_parry></icon>` 闪避一次攻击，可以对敌人造成 5.0 秒“锁定目标”状态，不可叠加。
- Original English: Dodging an attack with `<icon><Btn_parry></icon>` applies the "targeted" status to the enemy.
- Proposed English: Dodging an attack with `<icon><Btn_parry></icon>` applies the "targeted" status to the enemy for 5.0 seconds (non-stackable).

### 16. DOUBLE_DAMAGES — 完美状态 / Perfect State

- 原始简中：所有防护层都激活时，就会大幅提高对敌人造成的伤害。
- 建议简中：所有保护层都激活时，最终伤害倍率+30%，与其他同类加成加算。
- Original English: High increase of the damage inflicted on enemies when all layers of protection are active.
- Proposed English: Increases damage inflicted on enemies by 30% when all layers of protection are active. This bonus is additive with other bonuses to the same modifier.

### 17. ENERGY_EMPTY_ATTACK — 愚蠢理想 / Foolish Ideal

- 原始简中：能量未充满时，就会提高对敌人造成的伤害。
- 建议简中：当前能量低于 100 时，每击增加基础伤害的 50%；能量为 100 时不触发。
- Original English: Damage inflicted on enemies increases when energy is not fully charged.
- Proposed English: Damage inflicted on enemies gains 50% of the attack's base damage when energy is below 100.

### 18. FOUNTAIN_OVERLOAD — 高危凭证 / High-Risk Voucher

- 原始简中：可以在「母贝容器」购买一个附加保护层，不可叠加。
- 建议简中：可以在「母贝容器」购买一个附加保护层，不可叠加。
- Original English: Allows to purchase an extra layer of protection (non-stackable) at the Nacre Basins.
- Proposed English: Allows to purchase an extra layer of protection (non-stackable) at the Nacre Basins.

### 19. GLIDE_BERSERKER — 猛禽 / Bird of Prey

- 原始简中：使用滑翔翼时，对敌人造成的伤害暂时增加。
- 建议简中：滑翔期间每击增加基础伤害的 50%；停止滑翔后继续生效 2.0 秒。
- Original English: Damage inflicted on enemies temporarily increases while using the Sail.
- Proposed English: Damage inflicted on enemies gains 50% of the attack's base damage while using the Sail and for 2.0 seconds afterward.

### 20. GOO_REVENGE — 防御机制 / Defense Mechanism

- 原始简中：秘奥被击中时，在身边引发一次爆炸。
- 建议简中：秘奥被击中时，在身边引发一次爆炸，造成 200 原始伤害，持续 1.0 秒。
- Original English: Creates an explosion around Mio when she takes a hit.
- Proposed English: Creates an explosion around Mio that deals 200 raw damage and lasts 1.0 second when she takes a hit.

### 21. HEAVY_ATTACK — 动能猛推 / Kinetic Thrust

- 原始简中：连击的最后一次攻击可造成更高伤害。
- 建议简中：连击最后一击按攻击等级 0–5 额外增加 60/75/95/120/150/180 原始伤害。
- Original English: The last attack of the combo deals more damage
- Proposed English: The last attack of the combo deals 60/75/95/120/150/180 additional raw damage at Attack Power levels 0–5.

### 22. HOOK_BERSERKER — 野猫 / Wild Cat

- 原始简中：使用发夹后，下一次攻击将变为重击，对敌人造成大量额外伤害。
- 建议简中：使用发夹后，下一次攻击将变为重击，增加基础伤害的 50%，命中后消耗此效果。
- Original English: After using the Hairpin, the next attack will be a heavy strike that inflicts a lot more damage to enemies.
- Proposed English: After using the Hairpin, the next attack will be a heavy strike that inflicts 50% of its base damage as extra damage, then consumes the effect.

### 23. LAST_CHANCE — 临时恢复 / Makeshift Recovery

- 原始简中：快速击败一个击中过秘奥的敌人，可以获得一个附加保护层，不可叠加。
- 建议简中：5.0 秒内击败一个击中过秘奥的敌人，可以获得一个附加保护层，不可叠加。
- Original English: Quickly defeating an enemy that has hit Mio restores one extra layer of protection (non-stackable).
- Proposed English: Defeating an enemy within 5.0 seconds after it hits Mio restores one extra layer of protection (non-stackable).

### 24. SHIELD_INC — 防护涂层 / Protective Overlay

- 原始简中：获得一个附加保护层。
- 建议简中：获得一个附加保护层。
- Original English: Grants an additional layer of protection.
- Proposed English: Grants an additional layer of protection.

### 25. SPIDER_BERSERKER — 黑寡妇 / Black Widow

- 原始简中：使用神行步时，对敌人造成的伤害暂时增加。
- 建议简中：神行步期间每击增加基础伤害的 50%；停止滑翔后继续生效 0.5 秒。
- Original English: Damage inflicted on enemies temporarily increases while using the Striders.
- Proposed English: Damage inflicted on enemies gains 50% of the attack's base damage while using the Striders and for 0.5 seconds afterward.

### 26. STAGGER_ATTACK — 高压放电 / High-voltage Discharge

- 原始简中：经过短暂的延迟之后，下一次攻击将会自动击晕目标。
- 建议简中：经过短暂的延迟之后，下一次攻击将会自动击晕目标。
- Original English: After a short delay, the next attack will automatically stun the target.
- Proposed English: After a short delay, the next attack will automatically stun the target.

### 27. ANALYZER — 分析仪 / Analyser

- 原始简中：显示敌人的剩余生命值。
- 建议简中：显示敌人的剩余生命值。
- Original English: Displays enemies' remaining health.
- Proposed English: Displays enemies' remaining health.

### 28. FAST_RECOVERY — 降低延迟 / Reduced Latency

- 原始简中：被击中后会更快恢复。
- 建议简中：被击中后恢复时间从0.5s缩短到0.25s。
- Original English: Quicker recovery after getting hit.
- Proposed English: Quicker recovery after getting hit, reducing the recovery threshold from 30 to 15 frames (about 0.500→0.250 s at 60 Hz).

### 29. KINETIC_CONVERSION — 疼痛转化 / Pain Conversion

- 原始简中：受到伤害时恢复能量。
- 建议简中：受到伤害时回满能量。
- Original English: Energy recharges when taking damage.
- Proposed English: Energy fully recharges when taking damage.

### 30. LOOT_SUPER_SCRAPS — 便携结晶器 / Portable Crystalliser

- 原始简中：将敌人掉落的一些「母贝液滴」转化为「结晶化母贝」。
- 建议简中：将敌人掉落「母贝液滴」的 20% 转化为「结晶化母贝」。
- Original English: Converts some Nacre Droplets dropped by enemies into Crystallised Nacre.
- Proposed English: Converts 20% of Nacre Droplets dropped by enemies into Crystallised Nacre.

### 31. MAINTENANCE_EXPERT — 维护式侵入 / Maintenance Hack

- 原始简中：在「母贝容器」修复防护镀层变为免费。
- 建议简中：在「母贝容器」修复防护镀层变为免费。
- Original English: The Protective Coat repair at Nacre Basins is free.
- Proposed English: The Protective Coat repair at Nacre Basins is free.

### 32. MORE_SCRAPS — 高效拆解 / Effective Dismantlement

- 原始简中：敌人在死亡时会进一步掉落更多「母贝液滴」。
- 建议简中：敌人在死亡时会进一步掉落更多「母贝液滴」。原掉落 N=0/1 时变为 N+3，N≥2 时变为 2N；与「资源短缺」同装时为 0→2、1→3、N≥2 时变为 1.85N。
- Original English: Enemies leak a lot more Nacre Droplets when dying.
- Proposed English: Enemies leak a lot more Nacre Droplets when dying. An original drop N becomes N+3 when N=0/1, or 2N when N≥2. With Resources Shortage: 0→2, 1→3, and N≥2→trunc(1.85N).

### 33. ORB_RECOVERY — 整理碎片 / Defragmentation

- 原始简中：被敌人击中会生成一个新的能量碎片。
- 建议简中：被敌人击中会生成一个新的能量碎片。
- Original English: Getting hit by an enemy generates an Energy Shard.
- Proposed English: Getting hit by an enemy generates an Energy Shard.

### 34. QUICK_RECHARGE — 「心」的偏爱 / The Heart's Favourite

- 原始简中：站在地面上时，加快能量恢复。
- 建议简中：地面回满能量的持续时间从 0.70 秒缩短到 0.35 秒；与「拆分处理」同装时为 1.05 秒。
- Original English: Energy recharges quicker when on the ground.
- Proposed English: Energy recharges quicker when on the ground: full-recharge duration decreases from 0.70 to 0.35 seconds. With Split Process, the duration is 1.05 seconds.

### 35. KURO_CHARM — 非完美聚焦 / Imperfect Focus

- 原始简中：增加调整元件栏位的数量，但是用 `<icon><Btn_parry></icon>` 闪躲攻击的时机会缩短。
- 建议简中：增加调整元件栏位的数量，但是用 `<icon><Btn_parry></icon>` 闪躲攻击的时机会从 20 帧缩短到 10 帧（约 0.167 秒）；与「增强式闪避」同装时为 18 帧。
- Original English: Increases the number of modifier slots, but the timing for dodging attacks with `<icon><Btn_parry></icon>` is reduced.
- Proposed English: Increases the number of modifier slots, but the timing for dodging attacks with `<icon><Btn_parry></icon>` is reduced from 20 to 10 frames (about 0.167 s). With Enhanced Dodge, the timing is 18 frames.

### 36. LESS_SCRAPS — 资源短缺 / Resources Shortage

- 原始简中：增加调整元件栏位的数量，但是击败敌人后掉落的「母贝液滴」较少。
- 建议简中：增加调整元件栏位的数量，但是击败敌人后掉落的「母贝液滴」原掉落 N=0/1 时变为 1 , N≥2 时变为 0.85N；与「高效拆解」同装时为 0→2、1→3、1.85N。
- Original English: Increases the number of modifier slots, but enemies drop fewer Nacre Droplets when defeated.
- Proposed English: Increases the number of modifier slots, but enemies drop fewer Nacre Droplets when defeated. An original drop N becomes `max(1, trunc(0.85N))`. With Effective Dismantlement: 0→2, 1→3, and N≥2→trunc(1.85N).

### 37. SHIELD_DEC — 轻量化躯壳 / Thinner Frame

- 原始简中：增加调整元件栏位的数量，但是移除一层防护。
- 建议简中：增加调整元件栏位的数量，但是移除一层防护。
- Original English: Increases the number of modifier slots, but removes one layer of protection.
- Proposed English: Increases the number of modifier slots, but removes one layer of protection.

### 38. SLOW_ENERGY — 拆分处理 / Split Process

- 原始简中：增加调整元件栏位的数量，但是能量恢复减慢。
- 建议简中：增加调整元件栏位的数量，但能量恢复所需时间从 0.70 秒变为 1.40 秒；与「心」的偏爱同装时为 1.05 秒。
- Original English: Increases the number of modifier slots, but energy recharges more slowly.
- Proposed English: Increases the number of modifier slots, but energy recharges more slowly: full-recharge duration increases from 0.70 to 1.40 seconds, or 1.05 seconds with The Heart's Favourite.

### 39. DAREDEVIL — 于烬誓言 / Oath to Ember

- 原始简中：增加调整元件栏位的数量，但是在战斗中受到的伤害翻倍。
- 建议简中：增加调整元件栏位的数量，但是在战斗中受到的伤害翻倍。
- Original English: Increases the number of modifier slots, but the damage received in combat are doubled.
- Proposed English: Increases the number of modifier slots, but the damage received in combat are doubled.

### 40. GLASS_CANNON — 缺陷核心 / Defective Core

- 原始简中：增加调整元件栏位的数量，但是完全关闭防护镀层。
- 建议简中：增加调整元件栏位的数量，但是完全关闭防护镀层。
- Original English: Increases the number of modifier slots, but disables the Protective Coat entirely.
- Proposed English: Increases the number of modifier slots, but disables the Protective Coat entirely.

### 41. DRY_FOUNTAINS — 母贝短缺 / Nacre Drought

- 原始简中：增加调整元件栏位的数量，但是「母贝容器」不能修复防护镀层。
- 建议简中：增加调整元件栏位的数量，但是「母贝容器」不能修复防护镀层。
- Original English: Increases the number of modifier slots, but Nacre Basins stay dry.
- Proposed English: Increases the number of modifier slots, but Nacre Basins stay dry.

### 42. HUD — 自我意识 / Self-Awareness

- 原始简中：在屏幕上显示秘奥的状态。
- 建议简中：在屏幕上显示秘奥的状态。
- Original English: Displays Mio's status on the screen.
- Proposed English: Displays Mio's status on the screen.

## 审核时需要特别确认的项目

- `9 SCRAP_ATTACK`：公式已确认，但“每击消耗多少液滴”尚未唯一确认；建议决定是否保留这句未决说明，或暂不替换该项。
- `26 STAGGER_ATTACK`：三个常量已确认，但完整时序未闭环；当前建议是暂不替换。
- `4、8、27、40、41、42`：原文已经完整且不存在可补充数值，建议保持原文。
- 其余建议文本均只写入当前 exe 指纹下已经静态确证的常量与公式。
