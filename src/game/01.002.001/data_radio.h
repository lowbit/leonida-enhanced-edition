/* GTA VI 01.002.001: Custom radio and the menu music radio. All addresses are RVAs. The station, track, name, icon and player
   addresses and the caves of the radio itself are 1.2.0's, which ran on this version. */
#ifndef LEONIDA_DATA_RADIO_H
#define LEONIDA_DATA_RADIO_H
#include "shared.h"

#define HAS_RADIO 1

#define RADIO_CLONE        0xE7C6000u   /* station at +0, asset at +0x700 */
#define RADIO_SONG         0xE7C6CC0u   /* title, 192 bytes */
#define RADIO_STATE        0xE7C6E00u   /* shared player state */
#define NOTRACK_SITE       0x1B482B0u
#define CAP_SITE           0x1F6B340u
#define RI_ICONHOOK        0x8F6AE70u   /* stays in the eboot cave: moved to the own block, the game closed when the wheel was scrolled (console 2026-12-02); it starts a game thread (icon_worker) */
#define CAP_RES            0xE7C7180u
#define RW_CB_VT           0xA2EE5A8u   /* vtable of a callback entry */
#define RW_CB_FN           0x10A92Eu   /* wheel script reference (console 2026-12-04) */
#define SCR_HEAPS          0xABC28B8u   /* the three script heap contexts */
#define SCR_DELEGATE       0xA2AD150u   /* type descriptor of a script delegate */
#define RI_BLANK_ST        0xE7C6E78u   /* station word of the blank and stay caves (ri_song keeps it) */
#define RI_VT              0xA395598u
#define RI_GENF            0x6049F0u
#define RI_FX_REF          0x20283Cu   /* the hidden station's effect reference (asset +0x2C), same in every version */
#define RI_STAY_SLOT       0xA350FC0u
#define RI_STAY_ORIG       0x1715B40u
#define LV_EVENTS          0xE7688E0u
#define RI_IC              0xE7C6E50u   /* {u32 req, u32 done, u64 img, u64 tm, u64 pthread_create, u64 tex} 0x28 B */
#define RI_HAL_A           0xAF8D9F0u   /* bss pointers to the two UI HALs; HAL +0x9E80 = texture manager */
#define RI_HAL_B           0xAF8D9F8u
#define RI_TM_VT           0xA3E59A8u   /* texture manager vtable (RVA) */
#define RI_TEX_VT          0xA3E5C50u   /* UI texture vtable (RVA; VA 0xA7E5C50) */
#define IP_SITE            0x2402FB0u
#define RC_RANDOM_HITS     0xE7C6F3Cu   /* u32 counters of asm/radio_station.asm */
#define RC_SKIP_HITS       0xE7C6F50u
#define OFF_SITE           0x840F896u
#define OFF_CAVE_AT        0x8F6B700u
#define OFF_REQP           0xE7C6F00u
#define OFF_REQV           0xE7C6F08u
#define OFF_DONE           0xE7C6F0Cu
#define OFF_COUNT          0xE7C6F10u
#define SKIP_SITE          0x669FC2Au
#define SKIP_CAVE_AT       0x8F6B780u
#define SKIP_ON            0xE7C6F20u
#define SKIP_HITS          0xE7C6F24u
#define RVA_GAME_MS        0xAD9857Cu
#define RI_AUDIO_GLOBALS   0xE7BB860u
#define RI_MIXER_OUT       0xDD42B98u
#define RI_IMAGE_CREATE    0x8EE1900u
#define RI_IMAGE_TEXTURE   0x8EF1290u
#define RI_ICONHOOK_END    0x8F6AFE0u   /* caves:ignore: exclusive upper bound */
#define MR_RADIO_DISABLED  0xD750178u
#define MR_LEVEL_BACK      0x66A024Bu
#define MR_BY_HANDLE       0xE66EE0u
#define MR_PAUSE_MENU      0xE799700u
#define MR_TIMER3_BACK     0x1642196u
#define MR_WORLD_PAUSED    0xE7A2F00u
#define MR_PAUSE_OTHER     0xE7586B2u
#define MR_FRONTEND        0xD7000C8u
#define MR_MENU_OPEN       0xD25220u
#define MR_PAUSE_ALWAYS    0xE799701u
#define MR_UPDATE_BACK     0x667FEF5u
#define MR_SOUND_BACK      0x7E6546u
#define MR_SOUND_WAS_PAUSED 0x7E98FCu
#define MR_SOUND_PAUSE     0x7E98D6u
#define MR_SOUND_R12       0x58u        /* only here: the sound's time in r12 is stored at [rbx + this] right behind the hook */
#define RS_COUNTS          0xE7C6F30u
#define RS_PRIORITY_R12    0x1u         /* only here: the priority loops keep the station in r12, not in r15 */
#define RS_RETUNE_CUSTOM   0xE43A0Cu
#define RS_RETUNE_BACK     0xE43983u
#define RS_PRIORITY1_BACK  0x6D9D15u
#define RS_PRIORITY2_BACK  0x6DACC0u
#define RS_RANDOM_BACK     0x6AD1388u
#define RS_TRACK_BACK      0x1B482B7u
#define RS_NEXT_BACK       0xE44177u
#define RS_NEXT_SKIP       0xE44197u
#define OFF_NEXT           0x840F89Du
#define OFF_RDIP           0xE064D50u
#define SKIP_UPD           0x6D8E80u
#define SKIP_BACK          0x669FC32u

/* Station selection, priority and track text (asm/radio_station.asm). */
static const struct pline gCRG[] = {
  {0xe802000, 44, "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "4c8ba548efffff50488d05f13ffcff4939c4587512ff05154ffcff448abd97efffffe9e51964f2e9571964f2"},
  {0xe4397c, 7, "4c8ba548efffff", "e97fe69b0d9090"},
  {0xe8020b0, 34, "00000000000000000000000000000000000000000000000000000000000000000000", "4c8ba560fdffff50488d05413ffcff4939c458750831dbff05674efcffe9437cedf1"},
  {0xe8020e0, 34, "00000000000000000000000000000000000000000000000000000000000000000000", "4c8ba560fdffff50488d05113ffcff4939c458750831dbff053b4efcffe9be8bedf1"},
  {0x6d9d0e, 7, "4c8ba560fdffff", "e99d83120e9090"},
  {0x6dacb9, 7, "4c8ba560fdffff", "e92274120e9090"},
  {0xe802120, 67, "00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "415041514c6381640900004183f8027c234c8d0dc83efcff4e394cc138751541ffc841f7f8ff05f14dfcff41594158e934f22cf841594158f7b964090000e925f22cf8"},
  {0x6ad1382, 6, "f7b964090000", "e9990dd30790"},
  {0xe802170, 33, "000000000000000000000000000000000000000000000000000000000000000000", "488d05893efcff4839c77509ff05be4dfcff31c0c3554889e5415653e9266134f3"},
  {0x1b482b0, 7, "554889e5415653", "e9bb9ecb0c9090"},
  {0xe802200, 40, "00000000000000000000000000000000000000000000000000000000000000000000000000000000", "488b44d7404c8d1df43dfcff4c39d8740c488b9068030000e95a1f64f2ff052d4dfcffe96f1f64f2"},
  {0xe4416b, 12, "488b44d740488b9068030000", "e990e09b0d90909090909090"},
};
/* Menu music radio (asm/menu_radio.asm): the player's radio plays on in the pause menu and on the map. Hooks: the
   player's playing emitter in the radio update, the menu test of audio timer 3, the paused state of audio timer 2, and
   the sound update, where the player's own station sounds are neither updated nor paused while timer 2 runs.
   The Menu Music row puts gMM in with it (vipatch.c mm_set), so the menu's own music never plays over the radio. */
static const struct pline gMR[] = {
  {0xe824000, 419, "0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000", "c4c17a598fd40f0000c5f97ec185c97e35833d60c1f2fe007f2c4c8d0de70100004c8d8040030000e81e0000004983c030e8150000004983c008e80c000000c605ba01000008e900c2e7f7418b38410fb77004e8882e64f2498701493901740c4885c07407c60596010000084983c108c3cccccccccccccccccccccccccccccc89d84409d82401880574010000803d6c56f7ff00e9fde0e1f2cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc803d3b010000007407f0fe0d32010000803d2901000000745efe0d210100008a051beef7ff0a051556f7ff0a05c145f3ff7509c6050a01000004eb28488b05c5bfedfe833802742fe8131150f20a05ee00000075de803de8000000007419fe0de0000000c605d8000000010fb635cf55f7ffe9bebde5f7c605c500000000be01000000e9adbde5f7cccccccccccccccc0fb6440f204c89635884c074244c3b1da400000074204c3b1da300000074174c3b1da2000000740e803d83000000007518e9c023fcf1803d7600000000740a807f60000f846357fcf14c8d740f08e93357fcf1"},
  {0x66a0242, 9, "c4c17a598fd40f0000", "e9b93d180890909090"},
  {0x164218f, 7, "803d6a75150d00", "e9ec1e1e0d9090"},
  {0x667fef0, 5, "be01000000", "e9cb411a08"},
  {0x7e6541, 5, "0fb6440f20", "e90adc030e"},
};

/* Code the payload writes itself, not a settings group. The name capture (CAP_CAVE, 179 B) has no source here. */
static const char CAP_HEX[] = "81fe864409fd7405e9f36401004883ec08e8900000004883c408ff05684efcff488905594efcff4885c07479515231c9488b140850488d05544efcff488914085883c10883f93072e7488b1031c950488b040a52488d15654efcff4889040a5a5883c10883f94072e5488d0db059bbfb483908752e488b50084885d2742531c9803c0a00741dffc183f90772f3c7024375737466c742046f6dc6420600ff05e94dfcff5a59c3554889e541574156e9958f76f3";
/* asm/blank2.asm, asm/ri_stay.asm */
static const uint8_t RI_BLANK_CODE[37] = { 0x48, 0x8b, 0x05, 0x71, 0x4a, 0xfc, 0xff, 0x48, 0x39, 0xc7, 0x74, 0x11, 0x48, 0x8b, 0x05,
                                           0x25, 0x00, 0x00, 0x00, 0x48, 0x85, 0xc0, 0x74, 0x08, 0x48, 0x39, 0xc7, 0x75, 0x03, 0x31,
                                           0xc0, 0xc3, 0xe9, 0x4b, 0xfd, 0xff, 0xff };
static const uint8_t RI_STAY_CODE[50] = { 0x55, 0x48, 0x89, 0xe5, 0x53, 0x50, 0x48, 0x89, 0xf3, 0xe8, 0xb2, 0x36, 0xf1, 0xf2, 0x84,
                                          0xc0, 0x74, 0x19, 0x48, 0x8b, 0x0d, 0xdf, 0x49, 0xfc, 0xff, 0x48, 0x85, 0xc9, 0x74, 0x0d,
                                          0x48, 0x39, 0xcb, 0x75, 0x08, 0xff, 0x05, 0x0f, 0x00, 0x00, 0x00, 0x31, 0xc0, 0x48, 0x83,
                                          0xc4, 0x08, 0x5b, 0x5d, 0xc3 };
/* iconpick v2 cave (runs/iconhold/iconpick2.s, check_iconpick2.py ALL OK): code at RVA 0xE802D00 (own block), 0x73 B;
   data +0x80..+0xC0, entries {grc, img, uitex} x 16 at +0xC0..+0x240 (whole block 0xE802D00..0xE802F40) */
#define IP2_CAVE_LEN 0x73u   /* same in every version */
#define IP2_CAVE_HEX "488b314885f67466f0ff05890000004c89258a0000004c3b25630000007548f0ff056a000000488b055b0000004885c07435488b5008488b5210483b50107520488b004885c07418668378460272114889c6f0ff053b00000031d2e95802c0f3f0ff053500000031d2e94a02c0f3e96d02c0f3"
#endif
