#include "charm_texts.h"

#include <array>

namespace MioQol::CharmTexts {

namespace {

struct Replacement {
    std::string_view key;
    StaticGameString simplifiedChinese;
    StaticGameString english;
};

#define GAME_STATIC_STRING(text)                                           \
    StaticGameString {                                                     \
        const_cast<char*>(text),                                           \
            static_cast<std::uint32_t>(sizeof(text) - 1), 1                \
    }

std::array<Replacement, 42> g_replacements{{
    {"ITEM_DESCRIPTION_TRINKET:GLIDE_STATIC",
     GAME_STATIC_STRING("按 <icon><Btn_glide></icon> 使用滑翔翼时，可以在秘奥周围产生一片静态风暴，每 0.5s 对敌人造成 50 原始伤害。"),
     GAME_STATIC_STRING("Using the Sail with <icon><Btn_glide></icon> generates a static storm around Mio that deals 50 raw damage to enemies every 0.5 s.")},
    {"ITEM_DESCRIPTION_TRINKET:HEAL_GROUND",
     GAME_STATIC_STRING("秘奥在地面停留5s后，可以获得一个附加保护层，不可叠加。"),
     GAME_STATIC_STRING("Restores an extra layer of protection (non-stackable) when Mio stays on the ground for 5.0 seconds.")},
    {"ITEM_DESCRIPTION_TRINKET:HOOK_SLASH",
     GAME_STATIC_STRING("对敌人使用「发夹」时，可以按 <icon><Btn_slash></icon> 切割敌人。攻击等级 0–5 造成 180/195/215/240/270/300 原始伤害；精准命中时伤害为 1.5 倍。"),
     GAME_STATIC_STRING("Grants the ability to slice enemies with <icon><Btn_slash></icon> when using the Hairpin on them. Attack Power levels 0–5 deal 180/195/215/240/270/300 raw damage; a precision hit deals 1.5x damage.")},
    {"ITEM_DESCRIPTION_TRINKET:ALEXANDERS_FATE",
     GAME_STATIC_STRING("死亡时不会失去「母贝液滴」。"),
     GAME_STATIC_STRING("Nacre Droplets are no longer lost upon death.")},
    {"ITEM_DESCRIPTION_TRINKET:CARLO_HOOK",
     GAME_STATIC_STRING("对任意目标使用「发夹」之后，留下一条持续2.0秒的尾迹，可以对敌人造成 50 原始伤害。"),
     GAME_STATIC_STRING("Leaves a trail lasting 2.0 seconds that deals 50 raw damage to enemies after using the Hairpin on any target.")},
    {"ITEM_DESCRIPTION_TRINKET:DECOY",
     GAME_STATIC_STRING("按 <icon><Btn_hook></icon> 使使用「发夹」，产生一个诱饵，敌人会优先攻击此诱饵。经过 2.0 秒的延迟之后，诱饵就会爆炸。攻击等级 0–5 造成 80/100/125/160/200/250 原始伤害。"),
     GAME_STATIC_STRING("Using the Hairpin with <icon><Btn_hook></icon> generates a decoy that enemies will target first. The decoy explodes after 2.0 seconds. Attack Power levels 0–5 deal 80/100/125/160/200/250 raw damage.")},
    {"ITEM_DESCRIPTION_TRINKET:ORB_BLOCK",
     GAME_STATIC_STRING("用 <icon><Btn_parry></icon> 闪躲攻击会生成一个能量碎片。"),
     GAME_STATIC_STRING("Dodging an attack with <icon><Btn_parry></icon> generates an Energy Shard.")},
    {"ITEM_DESCRIPTION_TRINKET:PACIFIC",
     GAME_STATIC_STRING("敌人不会攻击秘奥，除非秘奥率先发起攻击，头目除外。"),
     GAME_STATIC_STRING("Enemies (bosses excluded) don't attack Mio as long as she doesn't strike first.")},
    {"ITEM_DESCRIPTION_TRINKET:SCRAP_ATTACK",
     GAME_STATIC_STRING("携带 n 点「母贝液滴」时，原始伤害增加 250 × n / (n + 5000) 。攻击每次击中敌人都会消耗液滴，但是敌人死亡之后，所有的液滴都会恢复。"),
     GAME_STATIC_STRING("While carrying n Nacre Droplets, damage inflicted on enemies gains 250 × n / (n + 5000) raw damage. Each attack dealt to an enemy will use Droplets, but all Droplets will be recovered when the enemy dies.")},
    {"ITEM_DESCRIPTION_TRINKET:TURBO_GLIDE",
     GAME_STATIC_STRING("滑翔翼的速度和能量消耗增加 50% 。"),
     GAME_STATIC_STRING("Increases gliding speed while using the Sail and its energy consumption by 50%.")},
    {"ITEM_DESCRIPTION_TRINKET:VAMPIRE",
     GAME_STATIC_STRING("每击败 3 个敌人，都会获得一个附加保护层，不可叠加。"),
     GAME_STATIC_STRING("Creates an extra layer of protection (non-stackable) for every 3 enemies defeated.")},
    {"ITEM_DESCRIPTION_TRINKET:BERSERKER",
     GAME_STATIC_STRING("秘奥每失去一层保护，对敌人造成的原始伤害提高 5 。"),
     GAME_STATIC_STRING("Damage inflicted on enemies increases by 5 raw damage for each layer of protection that Mio has already lost.")},
    {"ITEM_DESCRIPTION_TRINKET:BETTER_DODGE",
     GAME_STATIC_STRING("<icon><Btn_parry></icon> 闪避窗口从 20 帧增加到 28 帧（约 0.333→0.467 秒）；与「非完美聚焦」同装时为 18 帧（约 0.300 秒）。"),
     GAME_STATIC_STRING("Dodging attacks with <icon><Btn_parry></icon> has an increased timing, from 20 to 28 frames (about 0.333→0.467 s). With Imperfect Focus, the timing is 18 frames (about 0.300 s).")},
    {"ITEM_DESCRIPTION_TRINKET:BIG_ENERGY_DRAIN",
     GAME_STATIC_STRING("攻击敌人时恢复的能量从 20 增加到 110 ，上限 100 。"),
     GAME_STATIC_STRING("Increases energy recovered when attacking an enemy from 20 to 110, up to the maximum of 100.")},
    {"ITEM_DESCRIPTION_TRINKET:COUNTER_ATTACK",
     GAME_STATIC_STRING("用 <icon><Btn_parry></icon> 闪避一次攻击，可以对敌人造成 5.0 秒“锁定目标”状态，不可叠加。"),
     GAME_STATIC_STRING(R"(Dodging an attack with <icon><Btn_parry></icon> applies the "targeted" status to the enemy for 5.0 seconds (non-stackable).)")},
    {"ITEM_DESCRIPTION_TRINKET:DOUBLE_DAMAGES",
     GAME_STATIC_STRING("所有保护层都激活时，最终伤害倍率+30%，与其他同类加成加算。"),
     GAME_STATIC_STRING("Increases damage inflicted on enemies by 30% when all layers of protection are active. This bonus is additive with other bonuses to the same modifier.")},
    {"ITEM_DESCRIPTION_TRINKET:ENERGY_EMPTY_ATTACK",
     GAME_STATIC_STRING("当前能量低于 100 时，每击增加基础伤害的 50%；能量为 100 时不触发。"),
     GAME_STATIC_STRING("Damage inflicted on enemies gains 50% of the attack's base damage when energy is below 100.")},
    {"ITEM_DESCRIPTION_TRINKET:FOUNTAIN_OVERLOAD",
     GAME_STATIC_STRING("可以在「母贝容器」购买一个附加保护层，不可叠加。"),
     GAME_STATIC_STRING("Allows to purchase an extra layer of protection (non-stackable) at the Nacre Basins.")},
    {"ITEM_DESCRIPTION_TRINKET:GLIDE_BERSERKER",
     GAME_STATIC_STRING("滑翔期间每击增加基础伤害的 50%；停止滑翔后继续生效 2.0 秒。"),
     GAME_STATIC_STRING("Damage inflicted on enemies gains 50% of the attack's base damage while using the Sail and for 2.0 seconds afterward.")},
    {"ITEM_DESCRIPTION_TRINKET:GOO_REVENGE",
     GAME_STATIC_STRING("秘奥被击中时，在身边引发一次爆炸，造成 200 原始伤害，持续 1.0 秒。"),
     GAME_STATIC_STRING("Creates an explosion around Mio that deals 200 raw damage and lasts 1.0 second when she takes a hit.")},
    {"ITEM_DESCRIPTION_TRINKET:HEAVY_ATTACK",
     GAME_STATIC_STRING("连击最后一击按攻击等级 0–5 额外增加 60/75/95/120/150/180 原始伤害。"),
     GAME_STATIC_STRING("The last attack of the combo deals 60/75/95/120/150/180 additional raw damage at Attack Power levels 0–5.")},
    {"ITEM_DESCRIPTION_TRINKET:HOOK_BERSERKER",
     GAME_STATIC_STRING("使用发夹后，下一次攻击将变为重击，增加基础伤害的 50%，命中后消耗此效果。"),
     GAME_STATIC_STRING("After using the Hairpin, the next attack will be a heavy strike that inflicts 50% of its base damage as extra damage, then consumes the effect.")},
    {"ITEM_DESCRIPTION_TRINKET:LAST_CHANCE",
     GAME_STATIC_STRING("5.0 秒内击败一个击中过秘奥的敌人，可以获得一个附加保护层，不可叠加。"),
     GAME_STATIC_STRING("Defeating an enemy within 5.0 seconds after it hits Mio restores one extra layer of protection (non-stackable).")},
    {"ITEM_DESCRIPTION_TRINKET:SHIELD_INC",
     GAME_STATIC_STRING("获得一个附加保护层。"),
     GAME_STATIC_STRING("Grants an additional layer of protection.")},
    {"ITEM_DESCRIPTION_TRINKET:SPIDER_BERSERKER",
     GAME_STATIC_STRING("神行步期间每击增加基础伤害的 50%；停止滑翔后继续生效 0.5 秒。"),
     GAME_STATIC_STRING("Damage inflicted on enemies gains 50% of the attack's base damage while using the Striders and for 0.5 seconds afterward.")},
    {"ITEM_DESCRIPTION_TRINKET:STAGGER_ATTACK",
     GAME_STATIC_STRING("经过短暂的延迟之后，下一次攻击将会自动击晕目标。"),
     GAME_STATIC_STRING("After a short delay, the next attack will automatically stun the target.")},
    {"ITEM_DESCRIPTION_TRINKET:ANALYZER",
     GAME_STATIC_STRING("显示敌人的剩余生命值。"),
     GAME_STATIC_STRING("Displays enemies' remaining health.")},
    {"ITEM_DESCRIPTION_TRINKET:FAST_RECOVERY",
     GAME_STATIC_STRING("被击中后恢复时间从0.5s缩短到0.25s。"),
     GAME_STATIC_STRING("Quicker recovery after getting hit, reducing the recovery threshold from 30 to 15 frames (about 0.500→0.250 s at 60 Hz).")},
    {"ITEM_DESCRIPTION_TRINKET:KINETIC_CONVERSION",
     GAME_STATIC_STRING("受到伤害时回满能量。"),
     GAME_STATIC_STRING("Energy fully recharges when taking damage.")},
    {"ITEM_DESCRIPTION_TRINKET:LOOT_SUPER_SCRAPS",
     GAME_STATIC_STRING("将敌人掉落「母贝液滴」的 20% 转化为「结晶化母贝」。"),
     GAME_STATIC_STRING("Converts 20% of Nacre Droplets dropped by enemies into Crystallised Nacre.")},
    {"ITEM_DESCRIPTION_TRINKET:MAINTENANCE_EXPERT",
     GAME_STATIC_STRING("在「母贝容器」修复防护镀层变为免费。"),
     GAME_STATIC_STRING("The Protective Coat repair at Nacre Basins is free.")},
    {"ITEM_DESCRIPTION_TRINKET:MORE_SCRAPS",
     GAME_STATIC_STRING("敌人在死亡时会进一步掉落更多「母贝液滴」。原掉落 N=0/1 时变为 N+3，N≥2 时变为 2N；与「资源短缺」同装时为 0→2、1→3、N≥2 时变为 1.85N。"),
     GAME_STATIC_STRING("Enemies leak a lot more Nacre Droplets when dying. An original drop N becomes N+3 when N=0/1, or 2N when N≥2. With Resources Shortage: 0→2, 1→3, and N≥2→trunc(1.85N).")},
    {"ITEM_DESCRIPTION_TRINKET:ORB_RECOVERY",
     GAME_STATIC_STRING("被敌人击中会生成一个新的能量碎片。"),
     GAME_STATIC_STRING("Getting hit by an enemy generates an Energy Shard.")},
    {"ITEM_DESCRIPTION_TRINKET:QUICK_RECHARGE",
     GAME_STATIC_STRING("地面回满能量的持续时间从 0.70 秒缩短到 0.35 秒；与「拆分处理」同装时为 1.05 秒。"),
     GAME_STATIC_STRING("Energy recharges quicker when on the ground: full-recharge duration decreases from 0.70 to 0.35 seconds. With Split Process, the duration is 1.05 seconds.")},
    {"ITEM_DESCRIPTION_TRINKET:KURO_CHARM",
     GAME_STATIC_STRING("增加调整元件栏位的数量，但是用 <icon><Btn_parry></icon> 闪躲攻击的时机会从 20 帧缩短到 10 帧（约 0.167 秒）；与「增强式闪避」同装时为 18 帧。"),
     GAME_STATIC_STRING("Increases the number of modifier slots, but the timing for dodging attacks with <icon><Btn_parry></icon> is reduced from 20 to 10 frames (about 0.167 s). With Enhanced Dodge, the timing is 18 frames.")},
    {"ITEM_DESCRIPTION_TRINKET:LESS_SCRAPS",
     GAME_STATIC_STRING("增加调整元件栏位的数量，但是击败敌人后掉落的「母贝液滴」原掉落 N=0/1 时变为 1 , N≥2 时变为 0.85N；与「高效拆解」同装时为 0→2、1→3、1.85N。"),
     GAME_STATIC_STRING("Increases the number of modifier slots, but enemies drop fewer Nacre Droplets when defeated. An original drop N becomes max(1, trunc(0.85N)). With Effective Dismantlement: 0→2, 1→3, and N≥2→trunc(1.85N).")},
    {"ITEM_DESCRIPTION_TRINKET:SHIELD_DEC",
     GAME_STATIC_STRING("增加调整元件栏位的数量，但是移除一层防护。"),
     GAME_STATIC_STRING("Increases the number of modifier slots, but removes one layer of protection.")},
    {"ITEM_DESCRIPTION_TRINKET:SLOW_ENERGY",
     GAME_STATIC_STRING("增加调整元件栏位的数量，但能量恢复所需时间从 0.70 秒变为 1.40 秒；与「心」的偏爱同装时为 1.05 秒。"),
     GAME_STATIC_STRING("Increases the number of modifier slots, but energy recharges more slowly: full-recharge duration increases from 0.70 to 1.40 seconds, or 1.05 seconds with The Heart's Favourite.")},
    {"ITEM_DESCRIPTION_TRINKET:DAREDEVIL",
     GAME_STATIC_STRING("增加调整元件栏位的数量，但是在战斗中受到的伤害翻倍。"),
     GAME_STATIC_STRING("Increases the number of modifier slots, but the damage received in combat are doubled.")},
    {"ITEM_DESCRIPTION_TRINKET:GLASS_CANNON",
     GAME_STATIC_STRING("增加调整元件栏位的数量，但是完全关闭防护镀层。"),
     GAME_STATIC_STRING("Increases the number of modifier slots, but disables the Protective Coat entirely.")},
    {"ITEM_DESCRIPTION_TRINKET:DRY_FOUNTAINS",
     GAME_STATIC_STRING("增加调整元件栏位的数量，但是「母贝容器」不能修复防护镀层。"),
     GAME_STATIC_STRING("Increases the number of modifier slots, but Nacre Basins stay dry.")},
    {"ITEM_DESCRIPTION_TRINKET:HUD",
     GAME_STATIC_STRING("在屏幕上显示秘奥的状态。"),
     GAME_STATIC_STRING("Displays Mio's status on the screen.")},
}};

#undef GAME_STATIC_STRING

constexpr std::string_view kDescriptionPrefix =
    "ITEM_DESCRIPTION_TRINKET:";

} // namespace

const StaticGameString* Find(std::string_view key, bool simplifiedChinese) {
    if (!key.starts_with(kDescriptionPrefix)) {
        return nullptr;
    }
    for (auto& replacement : g_replacements) {
        if (replacement.key == key) {
            return simplifiedChinese ? &replacement.simplifiedChinese
                                     : &replacement.english;
        }
    }
    return nullptr;
}

std::size_t Count() {
    return g_replacements.size();
}

} // namespace MioQol::CharmTexts
