/* GTA VI 01.003.001: Custom radio and the menu music radio. All addresses are RVAs. */
#ifndef LEONIDA_DATA_RADIO_H
#define LEONIDA_DATA_RADIO_H
#include "shared.h"

#define HAS_RADIO 1

#define RADIO_CLONE        0xE6E2000u   /* station at +0, asset at +0x700 */
#define RADIO_SONG         0xE6E2CC0u   /* title, 192 bytes */
#define RADIO_STATE        0xE6E2E00u   /* shared player state */
#define NOTRACK_SITE       0xF9C0B0u
#define CAP_SITE           0x1E19C40u
#define RI_ICONHOOK        0x8ECAE70u   /* stays in the eboot cave: moved to the own block, the game closed when the wheel was scrolled (console 2026-12-02); it starts a game thread (icon_worker) */
#define CAP_RES            0xE6E3180u
#define RW_CB_VT           0xA24A5E8u   /* vtable of a callback entry */
#define RW_CB_FN           0x10A7B8u   /* wheel script reference (01.002.001: 0x0010A92E); console 2026-12-21: the
                                                 radio wheel's only callback, none in the weapon wheel */
#define SCR_HEAPS          0xAB193F8u   /* the three script heap contexts */
#define SCR_DELEGATE       0xA209120u   /* type descriptor of a script delegate */
#define RI_BLANK_ST        0xE6E2E78u   /* station word of the blank and stay caves (ri_song keeps it) */
#define RI_VT              0xA2F1688u
#define RI_GENF            0x5CC5E0u
#define RI_FX_REF          0x20283Cu   /* the hidden station's effect reference (asset +0x2C), same in every version */
#define RI_STAY_SLOT       0xA2AD0B0u
#define RI_STAY_ORIG       0x189CA20u
#define LV_EVENTS          0xE684FF0u
#define RI_IC              0xE6E2E50u   /* {u32 req, u32 done, u64 img, u64 tm, u64 pthread_create, u64 tex} 0x28 B */
#define RI_HAL_A           0xAEE73D0u   /* bss pointers to the two UI HALs; HAL +0x9E80 = texture manager */
#define RI_HAL_B           0xAEE73D8u
#define RI_TM_VT           0xA341A98u   /* texture manager vtable (RVA) */
#define RI_TEX_VT          0xA341D40u   /* UI texture vtable (RVA; VA 0xA741D40) */
#define IP_SITE            0x37154B0u
#define RC_RANDOM_HITS     0xE6E2F3Cu   /* u32 counters of asm/radio_station.asm */
#define RC_SKIP_HITS       0xE6E2F50u
#define OFF_SITE           0x8386FF6u
#define OFF_CAVE_AT        0x8ECB700u
#define OFF_REQP           0xE6E2F00u
#define OFF_REQV           0xE6E2F08u
#define OFF_DONE           0xE6E2F0Cu
#define OFF_COUNT          0xE6E2F10u
#define SKIP_SITE          0x65B7F6Au
#define SKIP_CAVE_AT       0x8ECB780u
#define SKIP_ON            0xE6E2F20u
#define SKIP_HITS          0xE6E2F24u
#define RVA_GAME_MS        0xACEF23Cu
#define RI_AUDIO_GLOBALS   0xE6D7F80u
#define RI_MIXER_OUT       0xDC5F198u
#define RI_IMAGE_CREATE    0x8E418B0u
#define RI_IMAGE_TEXTURE   0x8E51250u
#define RI_ICONHOOK_END    0x8ECAFE0u   /* caves:ignore: exclusive upper bound */
#define MR_RADIO_DISABLED  0xD66BBB8u
#define MR_LEVEL_BACK      0x65B8587u
#define MR_BY_HANDLE       0x11C9340u
#define MR_PAUSE_MENU      0xE6B5E20u
#define MR_TIMER3_BACK     0x18998C6u
#define MR_WORLD_PAUSED    0xE6BF620u
#define MR_PAUSE_OTHER     0xE674DB2u
#define MR_FRONTEND        0xD61BA08u
#define MR_MENU_OPEN       0xE3A8A0u
#define MR_PAUSE_ALWAYS    0xE6B5E21u
#define MR_UPDATE_BACK     0x6596E55u
#define MR_SOUND_BACK      0x6CE169u
#define MR_SOUND_WAS_PAUSED 0x6D0E2Bu
#define MR_SOUND_PAUSE     0x6D0E09u
#define RS_COUNTS          0xE6E2F30u
#define RS_RETUNE_CUSTOM   0x118541Eu
#define RS_RETUNE_BACK     0x1185395u
#define RS_PRIORITY1_BACK  0x5466F5u
#define RS_PRIORITY2_BACK  0x547690u
#define RS_RANDOM_BACK     0x69F31C8u
#define RS_TRACK_BACK      0xF9C0B7u
#define RS_NEXT_BACK       0x1185B91u
#define RS_NEXT_SKIP       0x1185BB1u
#define OFF_NEXT           0x8386FFDu
#define OFF_RDIP           0xDF813D0u
#define SKIP_UPD           0x545860u
#define SKIP_BACK          0x65B7F72u

/* 01.003.001 station selection, priority and track text (asm/radio_station.asm). */
static const struct pline gCRG[] = {
  {0xe802000, 44, "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "4c8ba548efffff50488d05f1ffedff4939c4587512ff05150feeff448abd97efffffe9f73398f2e9693398f2"},
  {0x118538e, 7, "4c8ba548efffff", "e96dcc670d9090"},
  {0xe8020b0, 34, "00000000000000000000000000000000000000000000000000000000000000000000", "4c8bbd60fdffff50488d0541ffedff4939c758750831dbff05670eeeffe92346d4f1"},
  {0xe8020e0, 34, "00000000000000000000000000000000000000000000000000000000000000000000", "4c8bbd60fdffff50488d0511ffedff4939c758750831dbff053b0eeeffe98e55d4f1"},
  {0x5466ee, 7, "4c8bbd60fdffff", "e9bdb92b0e9090"},
  {0x547689, 7, "4c8bbd60fdffff", "e952aa2b0e9090"},
  {0xe802120, 67, "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "415041514c6381640900004183f8027c234c8d0dc8feedff4e394cc138751541ffc841f7f8ff05f10deeff41594158e974101ff841594158f7b964090000e965101ff8"},
  {0x69f31c2, 6, "f7b964090000", "e959efe00790"},
  {0xe802170, 33, "000000000000000000000000000000000000000000000000000000000000000000", "488d0589feedff4839c77509ff05be0deeff31c0c3554889e5415653e9269f79f2"},
  {0xf9c0b0, 7, "554889e5415653", "e9bb60860d9090"},
  {0xe802200, 40, "00000000000000000000000000000000000000000000000000000000000000000000000000000000", "488b44d7404c8d1df4fdedff4c39d8740c488b9068030000e9743998f2ff052d0deeffe9893998f2"},
  {0x1185b85, 12, "488b44d740488b9068030000", "e976c6670d90909090909090"},
};
/* Menu music radio (asm/menu_radio.asm): the player's radio plays on in the pause menu and on the map. Hooks: the
   player's playing emitter in the radio update, the menu test of audio timer 3, the paused state of audio timer 2, and
   the sound update, where the player's own station sounds are neither updated nor paused while timer 2 runs.
   The Menu Music row puts gMM in with it (vipatch.c mm_set), so the menu's own music never plays over the radio. */
static const struct pline gMR[] = {
  {0xe824000, 415, "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "c4c17a598fd40f0000c5f97ec185c97e35833da07be4fe007f2c4c8d0de70100004c8d8040030000e81e0000004983c030e8150000004983c008e80c000000c605ba01000008e93c45d9f7418b38410fb77004e8e8529af2498701493901740c4885c07407c60596010000084983c108c3cccccccccccccccccccccccccccccc89d84409d82401880574010000803d8c1de9ff00e92d5807f3cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc803d3b010000007407f0fe0d32010000803d2901000000745efe0d210100008a053bb5e9ff0a05351de9ff0a05c10ce5ff7509c6050a01000004eb28488b050579dffe833802742fe8936761f20a05ee00000075de803de8000000007419fe0de0000000c605d8000000010fb635ef1ce9ffe91e2dd7f7c605c500000000be01000000e90d2dd7f7cccccccccccccccc0fb6440f2084c074244c3b1da800000074204c3b1da700000074174c3b1da6000000740e803d87000000007518e9e79feaf1803d7a00000000740a807f60000f8496cceaf14c8d740f08e96acceaf1"},
  {0x65b857e, 9, "c4c17a598fd40f0000", "e97dba260890909090"},
  {0x18998bf, 7, "803d5ac5e10c00", "e9bca7f80c9090"},
  {0x6596e50, 5, "be01000000", "e96bd22808"},
  {0x6ce164, 5, "0fb6440f20", "e9e75f150e"},
};

/* Code the payload writes itself, not a settings group. The name capture (CAP_CAVE, 179 B) has no source here. */
static const char CAP_HEX[] = "81fe864409fd7405e9f36401004883ec08e8900000004883c408ff05680eeeff488905590eeeff4885c07479515231c9488b140850488d05540eeeff488914085883c10883f93072e7488b1031c950488b040a52488d15650eeeff4889040a5a5883c10883f94072e5488d0da01ab1fb483908752e488b50084885d2742531c9803c0a00741dffc183f90772f3c7024375737466c742046f6dc6420600ff05e90deeff5a59c3554889e541574156e9957861f3";
/* asm/blank2.asm, asm/ri_stay.asm */
static const uint8_t RI_BLANK_CODE[37] = { 0x48, 0x8b, 0x05, 0x71, 0x0a, 0xee, 0xff, 0x48, 0x39, 0xc7, 0x74, 0x11, 0x48, 0x8b, 0x05, 0x25,
    0x00, 0x00, 0x00, 0x48, 0x85, 0xc0, 0x74, 0x08, 0x48, 0x39, 0xc7, 0x75, 0x03, 0x31, 0xc0, 0xc3,
    0xe9, 0x4b, 0xfd, 0xff, 0xff };
static const uint8_t RI_STAY_CODE[50] = { 0x55, 0x48, 0x89, 0xe5, 0x53, 0x50, 0x48, 0x89, 0xf3, 0xe8, 0x92, 0xa5, 0x09, 0xf3, 0x84, 0xc0,
    0x74, 0x19, 0x48, 0x8b, 0x0d, 0xdf, 0x09, 0xee, 0xff, 0x48, 0x85, 0xc9, 0x74, 0x0d, 0x48, 0x39,
    0xcb, 0x75, 0x08, 0xff, 0x05, 0x0f, 0x00, 0x00, 0x00, 0x31, 0xc0, 0x48, 0x83, 0xc4, 0x08, 0x5b,
    0x5d, 0xc3 };
/* iconpick v2 cave (runs/iconhold/iconpick2.s, check_iconpick2.py ALL OK): code at RVA 0xE802D00 (own block), 0x73 B;
   data +0x80..+0xC0, entries {grc, img, uitex} x 16 at +0xC0..+0x240 (whole block 0xE802D00..0xE802F40) */
#define IP2_CAVE_LEN 0x73
#define IP2_CAVE_HEX "488b314885f67466f0ff05890000004c89258a0000004c3b25630000007548f0ff056a000000488b055b0000004885c07435488b5008488b5210483b50107520488b004885c07418668378460272114889c6f0ff053b00000031d2e95827f1f4f0ff053500000031d2e94a27f1f4e96d27f1f4"
#endif
