namespace Danmakufu.Host;

/// <summary>
/// The default shot graphics of script/default_system/Default_ShotData.txt - a straight port of the 250
/// <c>DS_*</c> constants from Default_ShotConst.txt (names without the DS_ prefix: <c>DS.BALL_S_RED</c>).
/// Call <c>Shot.LoadEnemyShotData("script/default_system/Default_ShotData.txt")</c> once (the stage framework
/// does) before using them.
/// </summary>
public static class DS
{

    // 粒弾
    public const int BALL_SS_RED = 1;
    public const int BALL_SS_ORANGE = 2;
    public const int BALL_SS_YELLOW = 3;
    public const int BALL_SS_GREEN = 4;
    public const int BALL_SS_SKY = 5;
    public const int BALL_SS_BLUE = 6;
    public const int BALL_SS_PURPLE = 7;
    public const int BALL_SS_WHITE = 8;

    // 小弾
    public const int BALL_S_RED = 9;
    public const int BALL_S_ORANGE = 10;
    public const int BALL_S_YELLOW = 11;
    public const int BALL_S_GREEN = 12;
    public const int BALL_S_SKY = 13;
    public const int BALL_S_BLUE = 14;
    public const int BALL_S_PURPLE = 15;
    public const int BALL_S_WHITE = 16;

    // 小弾（加算合成描画用）
    public const int BALL_S_A_RED = 241;
    public const int BALL_S_A_ORANGE = 242;
    public const int BALL_S_A_YELLOW = 243;
    public const int BALL_S_A_GREEN = 244;
    public const int BALL_S_A_SKY = 245;
    public const int BALL_S_A_BLUE = 246;
    public const int BALL_S_A_PURPLE = 247;
    public const int BALL_S_A_WHITE = 248;

    // 枠小弾
    public const int BALL_BS_RED = 17;
    public const int BALL_BS_ORANGE = 18;
    public const int BALL_BS_YELLOW = 19;
    public const int BALL_BS_GREEN = 20;
    public const int BALL_BS_SKY = 21;
    public const int BALL_BS_BLUE = 22;
    public const int BALL_BS_PURPLE = 23;
    public const int BALL_BS_WHITE = 24;

    // 中弾
    public const int BALL_M_RED = 25;
    public const int BALL_M_ORANGE = 26;
    public const int BALL_M_YELLOW = 27;
    public const int BALL_M_GREEN = 28;
    public const int BALL_M_SKY = 29;
    public const int BALL_M_BLUE = 30;
    public const int BALL_M_PURPLE = 31;
    public const int BALL_M_WHITE = 32;

    // 中弾（加算合成描画用）
    public const int BALL_M_A_RED = 225;
    public const int BALL_M_A_ORANGE = 226;
    public const int BALL_M_A_YELLOW = 227;
    public const int BALL_M_A_GREEN = 228;
    public const int BALL_M_A_SKY = 229;
    public const int BALL_M_A_BLUE = 230;
    public const int BALL_M_A_PURPLE = 231;
    public const int BALL_M_A_WHITE = 232;

    // 針弾
    public const int NEEDLE_RED = 33;
    public const int NEEDLE_ORANGE = 34;
    public const int NEEDLE_YELLOW = 35;
    public const int NEEDLE_GREEN = 36;
    public const int NEEDLE_SKY = 37;
    public const int NEEDLE_BLUE = 38;
    public const int NEEDLE_PURPLE = 39;
    public const int NEEDLE_WHITE = 40;

    // 米粒弾
    public const int RICE_S_RED = 41;
    public const int RICE_S_ORANGE = 42;
    public const int RICE_S_YELLOW = 43;
    public const int RICE_S_GREEN = 44;
    public const int RICE_S_SKY = 45;
    public const int RICE_S_BLUE = 46;
    public const int RICE_S_PURPLE = 47;
    public const int RICE_S_WHITE = 48;

    // 氷塊弾
    public const int ICE_RED = 49;
    public const int ICE_ORANGE = 50;
    public const int ICE_YELLOW = 51;
    public const int ICE_GREEN = 52;
    public const int ICE_SKY = 53;
    public const int ICE_BLUE = 54;
    public const int ICE_PURPLE = 55;
    public const int ICE_WHITE = 56;

    // 座薬弾
    public const int MISSILE_RED = 57;
    public const int MISSILE_ORANGE = 58;
    public const int MISSILE_YELLOW = 59;
    public const int MISSILE_GREEN = 60;
    public const int MISSILE_SKY = 61;
    public const int MISSILE_BLUE = 62;
    public const int MISSILE_PURPLE = 63;
    public const int MISSILE_WHITE = 64;

    // 草履弾
    public const int RICE_M_RED = 65;
    public const int RICE_M_ORANGE = 66;
    public const int RICE_M_YELLOW = 67;
    public const int RICE_M_GREEN = 68;
    public const int RICE_M_SKY = 69;
    public const int RICE_M_BLUE = 70;
    public const int RICE_M_PURPLE = 71;
    public const int RICE_M_WHITE = 72;

    // 苦無弾
    public const int KUNAI_RED = 73;
    public const int KUNAI_ORANGE = 74;
    public const int KUNAI_YELLOW = 75;
    public const int KUNAI_GREEN = 76;
    public const int KUNAI_SKY = 77;
    public const int KUNAI_BLUE = 78;
    public const int KUNAI_PURPLE = 79;
    public const int KUNAI_WHITE = 80;

    // 鱗弾
    public const int SCALE_RED = 81;
    public const int SCALE_ORANGE = 82;
    public const int SCALE_YELLOW = 83;
    public const int SCALE_GREEN = 84;
    public const int SCALE_SKY = 85;
    public const int SCALE_BLUE = 86;
    public const int SCALE_PURPLE = 87;
    public const int SCALE_WHITE = 88;

    // 鱗弾（加算合成描画用）
    public const int SCALE_A_RED = 233;
    public const int SCALE_A_ORANGE = 234;
    public const int SCALE_A_YELLOW = 235;
    public const int SCALE_A_GREEN = 236;
    public const int SCALE_A_SKY = 237;
    public const int SCALE_A_BLUE = 238;
    public const int SCALE_A_PURPLE = 239;
    public const int SCALE_A_WHITE = 240;

    // 札弾
    public const int BILL_RED = 89;
    public const int BILL_ORANGE = 90;
    public const int BILL_YELLOW = 91;
    public const int BILL_GREEN = 92;
    public const int BILL_SKY = 93;
    public const int BILL_BLUE = 94;
    public const int BILL_PURPLE = 95;
    public const int BILL_WHITE = 96;

    // 銭弾
    public const int COIN_RED = 97;
    public const int COIN_ORANGE = 98;
    public const int COIN_YELLOW = 99;
    public const int COIN_GREEN = 100;
    public const int COIN_SKY = 101;
    public const int COIN_BLUE = 102;
    public const int COIN_PURPLE = 103;
    public const int COIN_WHITE = 104;

    // 蝶弾
    public const int BUTTERFLY_RED = 105;
    public const int BUTTERFLY_ORANGE = 106;
    public const int BUTTERFLY_YELLOW = 107;
    public const int BUTTERFLY_GREEN = 108;
    public const int BUTTERFLY_SKY = 109;
    public const int BUTTERFLY_BLUE = 110;
    public const int BUTTERFLY_PURPLE = 111;
    public const int BUTTERFLY_WHITE = 112;

    // 光弾
    public const int LIGHT_RED = 113;
    public const int LIGHT_ORANGE = 114;
    public const int LIGHT_YELLOW = 115;
    public const int LIGHT_GREEN = 116;
    public const int LIGHT_SKY = 117;
    public const int LIGHT_BLUE = 118;
    public const int LIGHT_PURPLE = 119;
    public const int LIGHT_WHITE = 120;

    // 小星弾
    public const int STAR_S_RED = 121;
    public const int STAR_S_ORANGE = 122;
    public const int STAR_S_YELLOW = 123;
    public const int STAR_S_GREEN = 124;
    public const int STAR_S_SKY = 125;
    public const int STAR_S_BLUE = 126;
    public const int STAR_S_PURPLE = 127;
    public const int STAR_S_WHITE = 128;

    // 大星弾
    public const int STAR_M_RED = 129;
    public const int STAR_M_ORANGE = 130;
    public const int STAR_M_YELLOW = 131;
    public const int STAR_M_GREEN = 132;
    public const int STAR_M_SKY = 133;
    public const int STAR_M_BLUE = 134;
    public const int STAR_M_PURPLE = 135;
    public const int STAR_M_WHITE = 136;

    // 小刀弾
    public const int KNIFE_YOUMU_RED = 137;
    public const int KNIFE_YOUMU_ORANGE = 138;
    public const int KNIFE_YOUMU_YELLOW = 139;
    public const int KNIFE_YOUMU_GREEN = 140;
    public const int KNIFE_YOUMU_SKY = 141;
    public const int KNIFE_YOUMU_BLUE = 142;
    public const int KNIFE_YOUMU_PURPLE = 143;
    public const int KNIFE_YOUMU_WHITE = 144;

    // ナイフ弾
    public const int KNIFE_KOUMA_RED = 145;
    public const int KNIFE_KOUMA_ORANGE = 146;
    public const int KNIFE_KOUMA_YELLOW = 147;
    public const int KNIFE_KOUMA_GREEN = 148;
    public const int KNIFE_KOUMA_SKY = 149;
    public const int KNIFE_KOUMA_BLUE = 150;
    public const int KNIFE_KOUMA_PURPLE = 151;
    public const int KNIFE_KOUMA_WHITE = 152;

    // 光線
    public const int BEAM_RED = 153;
    public const int BEAM_ORANGE = 154;
    public const int BEAM_YELLOW = 155;
    public const int BEAM_GREEN = 156;
    public const int BEAM_SKY = 157;
    public const int BEAM_BLUE = 158;
    public const int BEAM_PURPLE = 159;
    public const int BEAM_WHITE = 160;
    public const int BEAM_RAINBOW = 161;

    // 炎弾
    public const int FIRE_RED = 162;
    public const int FIRE_BLUE = 163;

    // 卒塔婆弾
    public const int TABLET = 164;

    // 大弾
    public const int BALL_L_RED = 165;
    public const int BALL_L_ORANGE = 166;
    public const int BALL_L_YELLOW = 167;
    public const int BALL_L_GREEN = 168;
    public const int BALL_L_SKY = 169;
    public const int BALL_L_BLUE = 170;
    public const int BALL_L_PURPLE = 171;
    public const int BALL_L_WHITE = 172;

    // 反転小弾
    public const int BALL_S_R_WHITE = 173;
    public const int BALL_S_R_RED = 174;
    public const int BALL_S_R_PURPLE = 175;
    public const int BALL_S_R_BLUE = 176;

    // 反転枠小弾
    public const int BALL_BS_R_WHITE = 177;
    public const int BALL_BS_R_RED = 178;
    public const int BALL_BS_R_PURPLE = 179;
    public const int BALL_BS_R_BLUE = 180;

    // 反転中弾
    public const int BALL_M_R_WHITE = 181;
    public const int BALL_M_R_RED = 182;
    public const int BALL_M_R_PURPLE = 183;
    public const int BALL_M_R_BLUE = 184;

    // 反転針弾
    public const int NEEDLE_R_WHITE = 185;
    public const int NEEDLE_R_RED = 186;
    public const int NEEDLE_R_PURPLE = 187;
    public const int NEEDLE_R_BLUE = 188;

    // 反転米粒弾
    public const int RICE_S_R_WHITE = 189;
    public const int RICE_S_R_RED = 190;
    public const int RICE_S_R_PURPLE = 191;
    public const int RICE_S_R_BLUE = 192;

    // 反転氷塊弾
    public const int ICE_R_WHITE = 193;
    public const int ICE_R_RED = 194;
    public const int ICE_R_PURPLE = 195;
    public const int ICE_R_BLUE = 196;

    // 反転座薬弾
    public const int MISSILE_R_WHITE = 197;
    public const int MISSILE_R_RED = 198;
    public const int MISSILE_R_PURPLE = 199;
    public const int MISSILE_R_BLUE = 200;

    // 反転草履弾
    public const int RICE_M_R_WHITE = 201;
    public const int RICE_M_R_RED = 202;
    public const int RICE_M_R_PURPLE = 203;
    public const int RICE_M_R_BLUE = 204;

    // 反転蝶弾
    public const int BUTTERFLY_R_WHITE = 205;
    public const int BUTTERFLY_R_RED = 206;
    public const int BUTTERFLY_R_PURPLE = 207;
    public const int BUTTERFLY_R_BLUE = 208;

    // 反転光弾
    public const int LIGHT_R_WHITE = 209;
    public const int LIGHT_R_RED = 210;
    public const int LIGHT_R_PURPLE = 211;
    public const int LIGHT_R_BLUE = 212;

    // 反転小星弾
    public const int STAR_S_R_WHITE = 213;
    public const int STAR_S_R_RED = 214;
    public const int STAR_S_R_PURPLE = 215;
    public const int STAR_S_R_BLUE = 216;

    // 反転大星弾
    public const int STAR_M_R_WHITE = 217;
    public const int STAR_M_R_RED = 218;
    public const int STAR_M_R_PURPLE = 219;
    public const int STAR_M_R_BLUE = 220;

    // 反転光線
    public const int BEAM_R_WHITE = 221;
    public const int BEAM_R_RED = 222;
    public const int BEAM_R_PURPLE = 223;
    public const int BEAM_R_BLUE = 224;

    // 天狗弾
    public const int TENGU = 254;

    // 弾幕裁判弾
    public const int JUDGMENT = 255;
}
