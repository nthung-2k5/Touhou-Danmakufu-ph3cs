namespace Danmakufu.Host;

/// <summary>
/// The default shot graphics of script/default_system/Default_ShotData.toml - a straight port of the 250
/// <c>DS_*</c> constants from Default_ShotConst.txt (names without the DS_ prefix: <c>DS.BALL_S_RED</c>).
/// Call <c>Shot.LoadEnemyShotData("script/default_system/Default_ShotData.toml")</c> once (the stage framework
/// does) before using them.
/// </summary>
public static class DS
{

    // 粒弾
    /// <summary>Tiny ball, red. <c>粒弾</c></summary>
    public const int BALL_SS_RED = 1;
    /// <summary>Tiny ball, orange. <c>粒弾</c></summary>
    public const int BALL_SS_ORANGE = 2;
    /// <summary>Tiny ball, yellow. <c>粒弾</c></summary>
    public const int BALL_SS_YELLOW = 3;
    /// <summary>Tiny ball, green. <c>粒弾</c></summary>
    public const int BALL_SS_GREEN = 4;
    /// <summary>Tiny ball, sky blue. <c>粒弾</c></summary>
    public const int BALL_SS_SKY = 5;
    /// <summary>Tiny ball, blue. <c>粒弾</c></summary>
    public const int BALL_SS_BLUE = 6;
    /// <summary>Tiny ball, purple. <c>粒弾</c></summary>
    public const int BALL_SS_PURPLE = 7;
    /// <summary>Tiny ball, white. <c>粒弾</c></summary>
    public const int BALL_SS_WHITE = 8;

    // 小弾
    /// <summary>Small ball, red. <c>小弾</c></summary>
    public const int BALL_S_RED = 9;
    /// <summary>Small ball, orange. <c>小弾</c></summary>
    public const int BALL_S_ORANGE = 10;
    /// <summary>Small ball, yellow. <c>小弾</c></summary>
    public const int BALL_S_YELLOW = 11;
    /// <summary>Small ball, green. <c>小弾</c></summary>
    public const int BALL_S_GREEN = 12;
    /// <summary>Small ball, sky blue. <c>小弾</c></summary>
    public const int BALL_S_SKY = 13;
    /// <summary>Small ball, blue. <c>小弾</c></summary>
    public const int BALL_S_BLUE = 14;
    /// <summary>Small ball, purple. <c>小弾</c></summary>
    public const int BALL_S_PURPLE = 15;
    /// <summary>Small ball, white. <c>小弾</c></summary>
    public const int BALL_S_WHITE = 16;

    // 小弾（加算合成描画用）
    /// <summary>Small ball, drawn additively, red. <c>小弾（加算合成描画用）</c></summary>
    public const int BALL_S_A_RED = 241;
    /// <summary>Small ball, drawn additively, orange. <c>小弾（加算合成描画用）</c></summary>
    public const int BALL_S_A_ORANGE = 242;
    /// <summary>Small ball, drawn additively, yellow. <c>小弾（加算合成描画用）</c></summary>
    public const int BALL_S_A_YELLOW = 243;
    /// <summary>Small ball, drawn additively, green. <c>小弾（加算合成描画用）</c></summary>
    public const int BALL_S_A_GREEN = 244;
    /// <summary>Small ball, drawn additively, sky blue. <c>小弾（加算合成描画用）</c></summary>
    public const int BALL_S_A_SKY = 245;
    /// <summary>Small ball, drawn additively, blue. <c>小弾（加算合成描画用）</c></summary>
    public const int BALL_S_A_BLUE = 246;
    /// <summary>Small ball, drawn additively, purple. <c>小弾（加算合成描画用）</c></summary>
    public const int BALL_S_A_PURPLE = 247;
    /// <summary>Small ball, drawn additively, white. <c>小弾（加算合成描画用）</c></summary>
    public const int BALL_S_A_WHITE = 248;

    // 枠小弾
    /// <summary>Outlined small ball, red. <c>枠小弾</c></summary>
    public const int BALL_BS_RED = 17;
    /// <summary>Outlined small ball, orange. <c>枠小弾</c></summary>
    public const int BALL_BS_ORANGE = 18;
    /// <summary>Outlined small ball, yellow. <c>枠小弾</c></summary>
    public const int BALL_BS_YELLOW = 19;
    /// <summary>Outlined small ball, green. <c>枠小弾</c></summary>
    public const int BALL_BS_GREEN = 20;
    /// <summary>Outlined small ball, sky blue. <c>枠小弾</c></summary>
    public const int BALL_BS_SKY = 21;
    /// <summary>Outlined small ball, blue. <c>枠小弾</c></summary>
    public const int BALL_BS_BLUE = 22;
    /// <summary>Outlined small ball, purple. <c>枠小弾</c></summary>
    public const int BALL_BS_PURPLE = 23;
    /// <summary>Outlined small ball, white. <c>枠小弾</c></summary>
    public const int BALL_BS_WHITE = 24;

    // 中弾
    /// <summary>Medium ball, red. <c>中弾</c></summary>
    public const int BALL_M_RED = 25;
    /// <summary>Medium ball, orange. <c>中弾</c></summary>
    public const int BALL_M_ORANGE = 26;
    /// <summary>Medium ball, yellow. <c>中弾</c></summary>
    public const int BALL_M_YELLOW = 27;
    /// <summary>Medium ball, green. <c>中弾</c></summary>
    public const int BALL_M_GREEN = 28;
    /// <summary>Medium ball, sky blue. <c>中弾</c></summary>
    public const int BALL_M_SKY = 29;
    /// <summary>Medium ball, blue. <c>中弾</c></summary>
    public const int BALL_M_BLUE = 30;
    /// <summary>Medium ball, purple. <c>中弾</c></summary>
    public const int BALL_M_PURPLE = 31;
    /// <summary>Medium ball, white. <c>中弾</c></summary>
    public const int BALL_M_WHITE = 32;

    // 中弾（加算合成描画用）
    /// <summary>Medium ball, drawn additively, red. <c>中弾（加算合成描画用）</c></summary>
    public const int BALL_M_A_RED = 225;
    /// <summary>Medium ball, drawn additively, orange. <c>中弾（加算合成描画用）</c></summary>
    public const int BALL_M_A_ORANGE = 226;
    /// <summary>Medium ball, drawn additively, yellow. <c>中弾（加算合成描画用）</c></summary>
    public const int BALL_M_A_YELLOW = 227;
    /// <summary>Medium ball, drawn additively, green. <c>中弾（加算合成描画用）</c></summary>
    public const int BALL_M_A_GREEN = 228;
    /// <summary>Medium ball, drawn additively, sky blue. <c>中弾（加算合成描画用）</c></summary>
    public const int BALL_M_A_SKY = 229;
    /// <summary>Medium ball, drawn additively, blue. <c>中弾（加算合成描画用）</c></summary>
    public const int BALL_M_A_BLUE = 230;
    /// <summary>Medium ball, drawn additively, purple. <c>中弾（加算合成描画用）</c></summary>
    public const int BALL_M_A_PURPLE = 231;
    /// <summary>Medium ball, drawn additively, white. <c>中弾（加算合成描画用）</c></summary>
    public const int BALL_M_A_WHITE = 232;

    // 針弾
    /// <summary>Needle, red. <c>針弾</c></summary>
    public const int NEEDLE_RED = 33;
    /// <summary>Needle, orange. <c>針弾</c></summary>
    public const int NEEDLE_ORANGE = 34;
    /// <summary>Needle, yellow. <c>針弾</c></summary>
    public const int NEEDLE_YELLOW = 35;
    /// <summary>Needle, green. <c>針弾</c></summary>
    public const int NEEDLE_GREEN = 36;
    /// <summary>Needle, sky blue. <c>針弾</c></summary>
    public const int NEEDLE_SKY = 37;
    /// <summary>Needle, blue. <c>針弾</c></summary>
    public const int NEEDLE_BLUE = 38;
    /// <summary>Needle, purple. <c>針弾</c></summary>
    public const int NEEDLE_PURPLE = 39;
    /// <summary>Needle, white. <c>針弾</c></summary>
    public const int NEEDLE_WHITE = 40;

    // 米粒弾
    /// <summary>Rice grain, red. <c>米粒弾</c></summary>
    public const int RICE_S_RED = 41;
    /// <summary>Rice grain, orange. <c>米粒弾</c></summary>
    public const int RICE_S_ORANGE = 42;
    /// <summary>Rice grain, yellow. <c>米粒弾</c></summary>
    public const int RICE_S_YELLOW = 43;
    /// <summary>Rice grain, green. <c>米粒弾</c></summary>
    public const int RICE_S_GREEN = 44;
    /// <summary>Rice grain, sky blue. <c>米粒弾</c></summary>
    public const int RICE_S_SKY = 45;
    /// <summary>Rice grain, blue. <c>米粒弾</c></summary>
    public const int RICE_S_BLUE = 46;
    /// <summary>Rice grain, purple. <c>米粒弾</c></summary>
    public const int RICE_S_PURPLE = 47;
    /// <summary>Rice grain, white. <c>米粒弾</c></summary>
    public const int RICE_S_WHITE = 48;

    // 氷塊弾
    /// <summary>Ice shard, red. <c>氷塊弾</c></summary>
    public const int ICE_RED = 49;
    /// <summary>Ice shard, orange. <c>氷塊弾</c></summary>
    public const int ICE_ORANGE = 50;
    /// <summary>Ice shard, yellow. <c>氷塊弾</c></summary>
    public const int ICE_YELLOW = 51;
    /// <summary>Ice shard, green. <c>氷塊弾</c></summary>
    public const int ICE_GREEN = 52;
    /// <summary>Ice shard, sky blue. <c>氷塊弾</c></summary>
    public const int ICE_SKY = 53;
    /// <summary>Ice shard, blue. <c>氷塊弾</c></summary>
    public const int ICE_BLUE = 54;
    /// <summary>Ice shard, purple. <c>氷塊弾</c></summary>
    public const int ICE_PURPLE = 55;
    /// <summary>Ice shard, white. <c>氷塊弾</c></summary>
    public const int ICE_WHITE = 56;

    // 座薬弾
    /// <summary>Missile, red. <c>座薬弾</c></summary>
    public const int MISSILE_RED = 57;
    /// <summary>Missile, orange. <c>座薬弾</c></summary>
    public const int MISSILE_ORANGE = 58;
    /// <summary>Missile, yellow. <c>座薬弾</c></summary>
    public const int MISSILE_YELLOW = 59;
    /// <summary>Missile, green. <c>座薬弾</c></summary>
    public const int MISSILE_GREEN = 60;
    /// <summary>Missile, sky blue. <c>座薬弾</c></summary>
    public const int MISSILE_SKY = 61;
    /// <summary>Missile, blue. <c>座薬弾</c></summary>
    public const int MISSILE_BLUE = 62;
    /// <summary>Missile, purple. <c>座薬弾</c></summary>
    public const int MISSILE_PURPLE = 63;
    /// <summary>Missile, white. <c>座薬弾</c></summary>
    public const int MISSILE_WHITE = 64;

    // 草履弾
    /// <summary>Large rice grain, red. <c>草履弾</c></summary>
    public const int RICE_M_RED = 65;
    /// <summary>Large rice grain, orange. <c>草履弾</c></summary>
    public const int RICE_M_ORANGE = 66;
    /// <summary>Large rice grain, yellow. <c>草履弾</c></summary>
    public const int RICE_M_YELLOW = 67;
    /// <summary>Large rice grain, green. <c>草履弾</c></summary>
    public const int RICE_M_GREEN = 68;
    /// <summary>Large rice grain, sky blue. <c>草履弾</c></summary>
    public const int RICE_M_SKY = 69;
    /// <summary>Large rice grain, blue. <c>草履弾</c></summary>
    public const int RICE_M_BLUE = 70;
    /// <summary>Large rice grain, purple. <c>草履弾</c></summary>
    public const int RICE_M_PURPLE = 71;
    /// <summary>Large rice grain, white. <c>草履弾</c></summary>
    public const int RICE_M_WHITE = 72;

    // 苦無弾
    /// <summary>Kunai, red. <c>苦無弾</c></summary>
    public const int KUNAI_RED = 73;
    /// <summary>Kunai, orange. <c>苦無弾</c></summary>
    public const int KUNAI_ORANGE = 74;
    /// <summary>Kunai, yellow. <c>苦無弾</c></summary>
    public const int KUNAI_YELLOW = 75;
    /// <summary>Kunai, green. <c>苦無弾</c></summary>
    public const int KUNAI_GREEN = 76;
    /// <summary>Kunai, sky blue. <c>苦無弾</c></summary>
    public const int KUNAI_SKY = 77;
    /// <summary>Kunai, blue. <c>苦無弾</c></summary>
    public const int KUNAI_BLUE = 78;
    /// <summary>Kunai, purple. <c>苦無弾</c></summary>
    public const int KUNAI_PURPLE = 79;
    /// <summary>Kunai, white. <c>苦無弾</c></summary>
    public const int KUNAI_WHITE = 80;

    // 鱗弾
    /// <summary>Scale, red. <c>鱗弾</c></summary>
    public const int SCALE_RED = 81;
    /// <summary>Scale, orange. <c>鱗弾</c></summary>
    public const int SCALE_ORANGE = 82;
    /// <summary>Scale, yellow. <c>鱗弾</c></summary>
    public const int SCALE_YELLOW = 83;
    /// <summary>Scale, green. <c>鱗弾</c></summary>
    public const int SCALE_GREEN = 84;
    /// <summary>Scale, sky blue. <c>鱗弾</c></summary>
    public const int SCALE_SKY = 85;
    /// <summary>Scale, blue. <c>鱗弾</c></summary>
    public const int SCALE_BLUE = 86;
    /// <summary>Scale, purple. <c>鱗弾</c></summary>
    public const int SCALE_PURPLE = 87;
    /// <summary>Scale, white. <c>鱗弾</c></summary>
    public const int SCALE_WHITE = 88;

    // 鱗弾（加算合成描画用）
    /// <summary>Scale, drawn additively, red. <c>鱗弾（加算合成描画用）</c></summary>
    public const int SCALE_A_RED = 233;
    /// <summary>Scale, drawn additively, orange. <c>鱗弾（加算合成描画用）</c></summary>
    public const int SCALE_A_ORANGE = 234;
    /// <summary>Scale, drawn additively, yellow. <c>鱗弾（加算合成描画用）</c></summary>
    public const int SCALE_A_YELLOW = 235;
    /// <summary>Scale, drawn additively, green. <c>鱗弾（加算合成描画用）</c></summary>
    public const int SCALE_A_GREEN = 236;
    /// <summary>Scale, drawn additively, sky blue. <c>鱗弾（加算合成描画用）</c></summary>
    public const int SCALE_A_SKY = 237;
    /// <summary>Scale, drawn additively, blue. <c>鱗弾（加算合成描画用）</c></summary>
    public const int SCALE_A_BLUE = 238;
    /// <summary>Scale, drawn additively, purple. <c>鱗弾（加算合成描画用）</c></summary>
    public const int SCALE_A_PURPLE = 239;
    /// <summary>Scale, drawn additively, white. <c>鱗弾（加算合成描画用）</c></summary>
    public const int SCALE_A_WHITE = 240;

    // 札弾
    /// <summary>Talisman, red. <c>札弾</c></summary>
    public const int BILL_RED = 89;
    /// <summary>Talisman, orange. <c>札弾</c></summary>
    public const int BILL_ORANGE = 90;
    /// <summary>Talisman, yellow. <c>札弾</c></summary>
    public const int BILL_YELLOW = 91;
    /// <summary>Talisman, green. <c>札弾</c></summary>
    public const int BILL_GREEN = 92;
    /// <summary>Talisman, sky blue. <c>札弾</c></summary>
    public const int BILL_SKY = 93;
    /// <summary>Talisman, blue. <c>札弾</c></summary>
    public const int BILL_BLUE = 94;
    /// <summary>Talisman, purple. <c>札弾</c></summary>
    public const int BILL_PURPLE = 95;
    /// <summary>Talisman, white. <c>札弾</c></summary>
    public const int BILL_WHITE = 96;

    // 銭弾
    /// <summary>Coin, red. <c>銭弾</c></summary>
    public const int COIN_RED = 97;
    /// <summary>Coin, orange. <c>銭弾</c></summary>
    public const int COIN_ORANGE = 98;
    /// <summary>Coin, yellow. <c>銭弾</c></summary>
    public const int COIN_YELLOW = 99;
    /// <summary>Coin, green. <c>銭弾</c></summary>
    public const int COIN_GREEN = 100;
    /// <summary>Coin, sky blue. <c>銭弾</c></summary>
    public const int COIN_SKY = 101;
    /// <summary>Coin, blue. <c>銭弾</c></summary>
    public const int COIN_BLUE = 102;
    /// <summary>Coin, purple. <c>銭弾</c></summary>
    public const int COIN_PURPLE = 103;
    /// <summary>Coin, white. <c>銭弾</c></summary>
    public const int COIN_WHITE = 104;

    // 蝶弾
    /// <summary>Butterfly, red. <c>蝶弾</c></summary>
    public const int BUTTERFLY_RED = 105;
    /// <summary>Butterfly, orange. <c>蝶弾</c></summary>
    public const int BUTTERFLY_ORANGE = 106;
    /// <summary>Butterfly, yellow. <c>蝶弾</c></summary>
    public const int BUTTERFLY_YELLOW = 107;
    /// <summary>Butterfly, green. <c>蝶弾</c></summary>
    public const int BUTTERFLY_GREEN = 108;
    /// <summary>Butterfly, sky blue. <c>蝶弾</c></summary>
    public const int BUTTERFLY_SKY = 109;
    /// <summary>Butterfly, blue. <c>蝶弾</c></summary>
    public const int BUTTERFLY_BLUE = 110;
    /// <summary>Butterfly, purple. <c>蝶弾</c></summary>
    public const int BUTTERFLY_PURPLE = 111;
    /// <summary>Butterfly, white. <c>蝶弾</c></summary>
    public const int BUTTERFLY_WHITE = 112;

    // 光弾
    /// <summary>Glowing ball, red. <c>光弾</c></summary>
    public const int LIGHT_RED = 113;
    /// <summary>Glowing ball, orange. <c>光弾</c></summary>
    public const int LIGHT_ORANGE = 114;
    /// <summary>Glowing ball, yellow. <c>光弾</c></summary>
    public const int LIGHT_YELLOW = 115;
    /// <summary>Glowing ball, green. <c>光弾</c></summary>
    public const int LIGHT_GREEN = 116;
    /// <summary>Glowing ball, sky blue. <c>光弾</c></summary>
    public const int LIGHT_SKY = 117;
    /// <summary>Glowing ball, blue. <c>光弾</c></summary>
    public const int LIGHT_BLUE = 118;
    /// <summary>Glowing ball, purple. <c>光弾</c></summary>
    public const int LIGHT_PURPLE = 119;
    /// <summary>Glowing ball, white. <c>光弾</c></summary>
    public const int LIGHT_WHITE = 120;

    // 小星弾
    /// <summary>Small star, red. <c>小星弾</c></summary>
    public const int STAR_S_RED = 121;
    /// <summary>Small star, orange. <c>小星弾</c></summary>
    public const int STAR_S_ORANGE = 122;
    /// <summary>Small star, yellow. <c>小星弾</c></summary>
    public const int STAR_S_YELLOW = 123;
    /// <summary>Small star, green. <c>小星弾</c></summary>
    public const int STAR_S_GREEN = 124;
    /// <summary>Small star, sky blue. <c>小星弾</c></summary>
    public const int STAR_S_SKY = 125;
    /// <summary>Small star, blue. <c>小星弾</c></summary>
    public const int STAR_S_BLUE = 126;
    /// <summary>Small star, purple. <c>小星弾</c></summary>
    public const int STAR_S_PURPLE = 127;
    /// <summary>Small star, white. <c>小星弾</c></summary>
    public const int STAR_S_WHITE = 128;

    // 大星弾
    /// <summary>Large star, red. <c>大星弾</c></summary>
    public const int STAR_M_RED = 129;
    /// <summary>Large star, orange. <c>大星弾</c></summary>
    public const int STAR_M_ORANGE = 130;
    /// <summary>Large star, yellow. <c>大星弾</c></summary>
    public const int STAR_M_YELLOW = 131;
    /// <summary>Large star, green. <c>大星弾</c></summary>
    public const int STAR_M_GREEN = 132;
    /// <summary>Large star, sky blue. <c>大星弾</c></summary>
    public const int STAR_M_SKY = 133;
    /// <summary>Large star, blue. <c>大星弾</c></summary>
    public const int STAR_M_BLUE = 134;
    /// <summary>Large star, purple. <c>大星弾</c></summary>
    public const int STAR_M_PURPLE = 135;
    /// <summary>Large star, white. <c>大星弾</c></summary>
    public const int STAR_M_WHITE = 136;

    // 小刀弾
    /// <summary>Short knife (Youmu style), red. <c>小刀弾</c></summary>
    public const int KNIFE_YOUMU_RED = 137;
    /// <summary>Short knife (Youmu style), orange. <c>小刀弾</c></summary>
    public const int KNIFE_YOUMU_ORANGE = 138;
    /// <summary>Short knife (Youmu style), yellow. <c>小刀弾</c></summary>
    public const int KNIFE_YOUMU_YELLOW = 139;
    /// <summary>Short knife (Youmu style), green. <c>小刀弾</c></summary>
    public const int KNIFE_YOUMU_GREEN = 140;
    /// <summary>Short knife (Youmu style), sky blue. <c>小刀弾</c></summary>
    public const int KNIFE_YOUMU_SKY = 141;
    /// <summary>Short knife (Youmu style), blue. <c>小刀弾</c></summary>
    public const int KNIFE_YOUMU_BLUE = 142;
    /// <summary>Short knife (Youmu style), purple. <c>小刀弾</c></summary>
    public const int KNIFE_YOUMU_PURPLE = 143;
    /// <summary>Short knife (Youmu style), white. <c>小刀弾</c></summary>
    public const int KNIFE_YOUMU_WHITE = 144;

    // ナイフ弾
    /// <summary>Knife (Sakuya style), red. <c>ナイフ弾</c></summary>
    public const int KNIFE_KOUMA_RED = 145;
    /// <summary>Knife (Sakuya style), orange. <c>ナイフ弾</c></summary>
    public const int KNIFE_KOUMA_ORANGE = 146;
    /// <summary>Knife (Sakuya style), yellow. <c>ナイフ弾</c></summary>
    public const int KNIFE_KOUMA_YELLOW = 147;
    /// <summary>Knife (Sakuya style), green. <c>ナイフ弾</c></summary>
    public const int KNIFE_KOUMA_GREEN = 148;
    /// <summary>Knife (Sakuya style), sky blue. <c>ナイフ弾</c></summary>
    public const int KNIFE_KOUMA_SKY = 149;
    /// <summary>Knife (Sakuya style), blue. <c>ナイフ弾</c></summary>
    public const int KNIFE_KOUMA_BLUE = 150;
    /// <summary>Knife (Sakuya style), purple. <c>ナイフ弾</c></summary>
    public const int KNIFE_KOUMA_PURPLE = 151;
    /// <summary>Knife (Sakuya style), white. <c>ナイフ弾</c></summary>
    public const int KNIFE_KOUMA_WHITE = 152;

    // 光線
    /// <summary>Beam: a graphic for lasers, red. <c>光線</c></summary>
    public const int BEAM_RED = 153;
    /// <summary>Beam: a graphic for lasers, orange. <c>光線</c></summary>
    public const int BEAM_ORANGE = 154;
    /// <summary>Beam: a graphic for lasers, yellow. <c>光線</c></summary>
    public const int BEAM_YELLOW = 155;
    /// <summary>Beam: a graphic for lasers, green. <c>光線</c></summary>
    public const int BEAM_GREEN = 156;
    /// <summary>Beam: a graphic for lasers, sky blue. <c>光線</c></summary>
    public const int BEAM_SKY = 157;
    /// <summary>Beam: a graphic for lasers, blue. <c>光線</c></summary>
    public const int BEAM_BLUE = 158;
    /// <summary>Beam: a graphic for lasers, purple. <c>光線</c></summary>
    public const int BEAM_PURPLE = 159;
    /// <summary>Beam: a graphic for lasers, white. <c>光線</c></summary>
    public const int BEAM_WHITE = 160;
    /// <summary>Beam: a graphic for lasers, rainbow. <c>光線</c></summary>
    public const int BEAM_RAINBOW = 161;

    // 炎弾
    /// <summary>Flame, red. <c>炎弾</c></summary>
    public const int FIRE_RED = 162;
    /// <summary>Flame, blue. <c>炎弾</c></summary>
    public const int FIRE_BLUE = 163;

    // 卒塔婆弾
    /// <summary>Grave tablet. <c>卒塔婆弾</c></summary>
    public const int TABLET = 164;

    // 大弾
    /// <summary>Large ball, red. <c>大弾</c></summary>
    public const int BALL_L_RED = 165;
    /// <summary>Large ball, orange. <c>大弾</c></summary>
    public const int BALL_L_ORANGE = 166;
    /// <summary>Large ball, yellow. <c>大弾</c></summary>
    public const int BALL_L_YELLOW = 167;
    /// <summary>Large ball, green. <c>大弾</c></summary>
    public const int BALL_L_GREEN = 168;
    /// <summary>Large ball, sky blue. <c>大弾</c></summary>
    public const int BALL_L_SKY = 169;
    /// <summary>Large ball, blue. <c>大弾</c></summary>
    public const int BALL_L_BLUE = 170;
    /// <summary>Large ball, purple. <c>大弾</c></summary>
    public const int BALL_L_PURPLE = 171;
    /// <summary>Large ball, white. <c>大弾</c></summary>
    public const int BALL_L_WHITE = 172;

    // 反転小弾
    /// <summary>Small ball with inverted colours, white. <c>反転小弾</c></summary>
    public const int BALL_S_R_WHITE = 173;
    /// <summary>Small ball with inverted colours, red. <c>反転小弾</c></summary>
    public const int BALL_S_R_RED = 174;
    /// <summary>Small ball with inverted colours, purple. <c>反転小弾</c></summary>
    public const int BALL_S_R_PURPLE = 175;
    /// <summary>Small ball with inverted colours, blue. <c>反転小弾</c></summary>
    public const int BALL_S_R_BLUE = 176;

    // 反転枠小弾
    /// <summary>Outlined small ball with inverted colours, white. <c>反転枠小弾</c></summary>
    public const int BALL_BS_R_WHITE = 177;
    /// <summary>Outlined small ball with inverted colours, red. <c>反転枠小弾</c></summary>
    public const int BALL_BS_R_RED = 178;
    /// <summary>Outlined small ball with inverted colours, purple. <c>反転枠小弾</c></summary>
    public const int BALL_BS_R_PURPLE = 179;
    /// <summary>Outlined small ball with inverted colours, blue. <c>反転枠小弾</c></summary>
    public const int BALL_BS_R_BLUE = 180;

    // 反転中弾
    /// <summary>Medium ball with inverted colours, white. <c>反転中弾</c></summary>
    public const int BALL_M_R_WHITE = 181;
    /// <summary>Medium ball with inverted colours, red. <c>反転中弾</c></summary>
    public const int BALL_M_R_RED = 182;
    /// <summary>Medium ball with inverted colours, purple. <c>反転中弾</c></summary>
    public const int BALL_M_R_PURPLE = 183;
    /// <summary>Medium ball with inverted colours, blue. <c>反転中弾</c></summary>
    public const int BALL_M_R_BLUE = 184;

    // 反転針弾
    /// <summary>Needle with inverted colours, white. <c>反転針弾</c></summary>
    public const int NEEDLE_R_WHITE = 185;
    /// <summary>Needle with inverted colours, red. <c>反転針弾</c></summary>
    public const int NEEDLE_R_RED = 186;
    /// <summary>Needle with inverted colours, purple. <c>反転針弾</c></summary>
    public const int NEEDLE_R_PURPLE = 187;
    /// <summary>Needle with inverted colours, blue. <c>反転針弾</c></summary>
    public const int NEEDLE_R_BLUE = 188;

    // 反転米粒弾
    /// <summary>Rice grain with inverted colours, white. <c>反転米粒弾</c></summary>
    public const int RICE_S_R_WHITE = 189;
    /// <summary>Rice grain with inverted colours, red. <c>反転米粒弾</c></summary>
    public const int RICE_S_R_RED = 190;
    /// <summary>Rice grain with inverted colours, purple. <c>反転米粒弾</c></summary>
    public const int RICE_S_R_PURPLE = 191;
    /// <summary>Rice grain with inverted colours, blue. <c>反転米粒弾</c></summary>
    public const int RICE_S_R_BLUE = 192;

    // 反転氷塊弾
    /// <summary>Ice shard with inverted colours, white. <c>反転氷塊弾</c></summary>
    public const int ICE_R_WHITE = 193;
    /// <summary>Ice shard with inverted colours, red. <c>反転氷塊弾</c></summary>
    public const int ICE_R_RED = 194;
    /// <summary>Ice shard with inverted colours, purple. <c>反転氷塊弾</c></summary>
    public const int ICE_R_PURPLE = 195;
    /// <summary>Ice shard with inverted colours, blue. <c>反転氷塊弾</c></summary>
    public const int ICE_R_BLUE = 196;

    // 反転座薬弾
    /// <summary>Missile with inverted colours, white. <c>反転座薬弾</c></summary>
    public const int MISSILE_R_WHITE = 197;
    /// <summary>Missile with inverted colours, red. <c>反転座薬弾</c></summary>
    public const int MISSILE_R_RED = 198;
    /// <summary>Missile with inverted colours, purple. <c>反転座薬弾</c></summary>
    public const int MISSILE_R_PURPLE = 199;
    /// <summary>Missile with inverted colours, blue. <c>反転座薬弾</c></summary>
    public const int MISSILE_R_BLUE = 200;

    // 反転草履弾
    /// <summary>Large rice grain with inverted colours, white. <c>反転草履弾</c></summary>
    public const int RICE_M_R_WHITE = 201;
    /// <summary>Large rice grain with inverted colours, red. <c>反転草履弾</c></summary>
    public const int RICE_M_R_RED = 202;
    /// <summary>Large rice grain with inverted colours, purple. <c>反転草履弾</c></summary>
    public const int RICE_M_R_PURPLE = 203;
    /// <summary>Large rice grain with inverted colours, blue. <c>反転草履弾</c></summary>
    public const int RICE_M_R_BLUE = 204;

    // 反転蝶弾
    /// <summary>Butterfly with inverted colours, white. <c>反転蝶弾</c></summary>
    public const int BUTTERFLY_R_WHITE = 205;
    /// <summary>Butterfly with inverted colours, red. <c>反転蝶弾</c></summary>
    public const int BUTTERFLY_R_RED = 206;
    /// <summary>Butterfly with inverted colours, purple. <c>反転蝶弾</c></summary>
    public const int BUTTERFLY_R_PURPLE = 207;
    /// <summary>Butterfly with inverted colours, blue. <c>反転蝶弾</c></summary>
    public const int BUTTERFLY_R_BLUE = 208;

    // 反転光弾
    /// <summary>Glowing ball with inverted colours, white. <c>反転光弾</c></summary>
    public const int LIGHT_R_WHITE = 209;
    /// <summary>Glowing ball with inverted colours, red. <c>反転光弾</c></summary>
    public const int LIGHT_R_RED = 210;
    /// <summary>Glowing ball with inverted colours, purple. <c>反転光弾</c></summary>
    public const int LIGHT_R_PURPLE = 211;
    /// <summary>Glowing ball with inverted colours, blue. <c>反転光弾</c></summary>
    public const int LIGHT_R_BLUE = 212;

    // 反転小星弾
    /// <summary>Small star with inverted colours, white. <c>反転小星弾</c></summary>
    public const int STAR_S_R_WHITE = 213;
    /// <summary>Small star with inverted colours, red. <c>反転小星弾</c></summary>
    public const int STAR_S_R_RED = 214;
    /// <summary>Small star with inverted colours, purple. <c>反転小星弾</c></summary>
    public const int STAR_S_R_PURPLE = 215;
    /// <summary>Small star with inverted colours, blue. <c>反転小星弾</c></summary>
    public const int STAR_S_R_BLUE = 216;

    // 反転大星弾
    /// <summary>Large star with inverted colours, white. <c>反転大星弾</c></summary>
    public const int STAR_M_R_WHITE = 217;
    /// <summary>Large star with inverted colours, red. <c>反転大星弾</c></summary>
    public const int STAR_M_R_RED = 218;
    /// <summary>Large star with inverted colours, purple. <c>反転大星弾</c></summary>
    public const int STAR_M_R_PURPLE = 219;
    /// <summary>Large star with inverted colours, blue. <c>反転大星弾</c></summary>
    public const int STAR_M_R_BLUE = 220;

    // 反転光線
    /// <summary>Beam: a graphic for lasers with inverted colours, white. <c>反転光線</c></summary>
    public const int BEAM_R_WHITE = 221;
    /// <summary>Beam: a graphic for lasers with inverted colours, red. <c>反転光線</c></summary>
    public const int BEAM_R_RED = 222;
    /// <summary>Beam: a graphic for lasers with inverted colours, purple. <c>反転光線</c></summary>
    public const int BEAM_R_PURPLE = 223;
    /// <summary>Beam: a graphic for lasers with inverted colours, blue. <c>反転光線</c></summary>
    public const int BEAM_R_BLUE = 224;

    // 天狗弾
    /// <summary>Tengu leaf. <c>天狗弾</c></summary>
    public const int TENGU = 254;

    // 弾幕裁判弾
    /// <summary>Judgment. <c>弾幕裁判弾</c></summary>
    public const int JUDGMENT = 255;
}
