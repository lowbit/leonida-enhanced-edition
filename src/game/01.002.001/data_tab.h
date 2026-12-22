/* GTA VI 01.002.001: the LEONIDA tab. All addresses are RVAs. */
#ifndef LEONIDA_DATA_TAB_H
#define LEONIDA_DATA_TAB_H
#include "shared.h"

/* The rows' places are ours: titles in the own block, values in the bss tail. The tab's records are not in yet. */
static const struct pline g_names[] = LEFT_OUT;
#define OWNTOG_TITLE_0 0xE8061C0u   /* rowrec title word of toggle row 0 */
#define OWNTOG_TITLE_1 0xE806210u   /* rowrec title word of toggle row 1 */
#define OWNTOG_TITLE_2 0xE806260u   /* rowrec title word of toggle row 2 */
#define OWNTOG_TITLE_3 0xE8062B0u   /* rowrec title word of toggle row 3 */
#define OWNTOG_TITLE_4 0xE806300u   /* rowrec title word of toggle row 4 (former Uncensored, inert "Unused" row: nothing reads it, do not reuse the slot) */
#define OWNTOG_TITLE_5 0xE806350u   /* rowrec title word of toggle row 5 */
#define OWNTOG_TITLE_6 0xE8063A0u   /* rowrec title word of toggle row 6 */
#define OWNTOG_TITLE_7 0xE8056E0u   /* rowrec title word of toggle row 7 */
#define OWNTOG_TITLE_8 0xE805730u   /* rowrec title word of toggle row 8 */
#define OWNTOG_TITLE_9 0xE805780u   /* rowrec title word of toggle row 9 */
#define OWNTOG_VAL_0 0xE7C7D00u
#define OWNTOG_VAL_1 0xE7C7D04u
#define OWNTOG_VAL_2 0xE7C7D08u
#define OWNTOG_VAL_3 0xE7C7D0Cu
#define OWNTOG_VAL_4 0xE7C7D10u     /* row 4 value: inert, see OWNTOG_TITLE_4 */
#define OWNTOG_VAL_5 0xE7C7D14u
#define OWNTOG_VAL_6 0xE7C7D18u
#define OWNTOG_VAL_7 0xE7C7D1Cu
#define OWNTOG_VAL_8 0xE7C7D20u
#define OWNTOG_VAL_9 0xE7C7D24u
#define OWNTOG_TITLE_10 0xE8057D0u   /* rowrec title word of toggle row 10 */
#define OWNTOG_VAL_10 0xE7C7D28u
#define OWN_VAL_8B8B0024 0xE7C7D00u   /* u32 value of row 8b8b0024 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_A26156E5 0xE7C7D04u   /* u32 value of row a26156e5 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_B07BEF41 0xE7C7D08u   /* u32 value of row b07bef41 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_234B47F2 0xE7C7D0Cu   /* u32 value of row 234b47f2 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_BAF22D65 0xE7C7D10u   /* u32 value of row baf22d65 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_4183F04F 0xE7C7D14u   /* u32 value of row 4183f04f (uint 0..2), bss, never saved by the game */
#define OWN_VAL_F456E802 0xE7C7D18u   /* u32 value of row f456e802 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_875C11E4 0xE7C7D1Cu   /* u32 value of row 875c11e4 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_067998D2 0xE7C7D20u   /* u32 value of row 067998d2 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_CE60E3D0 0xE7C7D24u   /* u32 value of row ce60e3d0 (uint 0..74), bss, never saved by the game */
#define OWN_VAL_948A2432 0xE7C7D28u   /* u32 value of row 948a2432 (uint 0..10), bss, never saved by the game */
#define OWNTOG_TITLE_11 0xE805820u   /* rowrec title word of toggle row 11 */
#define OWNTOG_TITLE_12 0xE805870u   /* rowrec title word of toggle row 12 */
#define OWNTOG_TITLE_13 0xE8058C0u   /* rowrec title word of toggle row 13 */
#define OWNTOG_TITLE_14 0xE805910u   /* rowrec title word of toggle row 14 */
#define OWNTOG_TITLE_15 0xE805960u   /* rowrec title word of toggle row 15 */
#define OWNTOG_TITLE_16 0xE8059B0u   /* rowrec title word of toggle row 16 */
#define OWNTOG_VAL_11 0xE7C7D2Cu
#define OWNTOG_VAL_12 0xE7C7D30u
#define OWNTOG_VAL_13 0xE7C7D34u
#define OWNTOG_VAL_14 0xE7C7D38u
#define OWNTOG_VAL_15 0xE7C7D3Cu
#define OWNTOG_VAL_16 0xE7C7D40u
#define OWN_VAL_A9D5ACF6 0xE7C7D2Cu   /* u32 value of row a9d5acf6 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_94EE7B37 0xE7C7D30u   /* u32 value of row 94ee7b37 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_69E0111F 0xE7C7D34u   /* u32 value of row 69e0111f (bool 0..1), bss, never saved by the game */
#define OWN_VAL_9C011DBD 0xE7C7D38u   /* u32 value of row 9c011dbd (uint 1..30), bss, never saved by the game */
#define OWN_VAL_57841D64 0xE7C7D3Cu   /* u32 value of row 57841d64 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_09EA822E 0xE7C7D40u   /* u32 value of row 09ea822e (bool 0..1), bss, never saved by the game */
#define OWN_VAL_24619EA2 0xE7C7D3Cu   /* u32 value of row 24619ea2 (uint 0..11), bss, never saved by the game */
#define OWN_VAL_9CE56C7B 0xE7C7D40u   /* u32 value of row 9ce56c7b (uint 0..10), bss, never saved by the game */
#define OWNTOG_TITLE_17 0xE805A00u   /* rowrec title word of toggle row 17 */
#define OWNTOG_VAL_17 0xE7C7D44u
#define OWN_VAL_9AFAEFD2 0xE7C7D44u   /* u32 value of row 9afaefd2 (bool 0..1), bss, never saved by the game */
#define OWNTOG_TITLE_18 0xE805A50u   /* rowrec title word of toggle row 18 */
#define OWNTOG_VAL_18 0xE7C7D48u
#define OWN_VAL_DE138BE8 0xE7C7D48u   /* u32 value of row de138be8 (uint 1..30), bss, never saved by the game */
#define OWNTOG_TITLE_19 0xE805AA0u   /* rowrec title word of toggle row 19 */
#define OWNTOG_TITLE_20 0xE805AF0u   /* rowrec title word of toggle row 20 */
#define OWNTOG_VAL_19 0xE7C7D4Cu
#define OWNTOG_VAL_20 0xE7C7D50u
#define OWN_VAL_06B41B53 0xE7C7D4Cu   /* u32 value of row 06b41b53 (bool 0..1), bss, never saved by the game */
#define OWN_VAL_3B948517 0xE7C7D50u   /* u32 value of row 3b948517 (bool 0..1), bss, never saved by the game */
#define OWNTOG_TITLE_23 0xE80A010u
#define OWNTOG_TITLE_24 0xE80A060u
#define OWNTOG_TITLE_25 0xE80A0B0u
#define OWNTOG_TITLE_26 0xE80A100u
#define OWNTOG_TITLE_27 0xE80A150u
#define OWNTOG_TITLE_28 0xE80A1A0u
#define OWNTOG_TITLE_29 0xE80A1F0u
#define OWNTOG_TITLE_30 0xE80A240u
#define OWNTOG_TITLE_31 0xE80A290u
#define OWNTOG_TITLE_32 0xE80A2E0u
#define OWNTOG_TITLE_33 0xE80A380u
#define OWNTOG_TITLE_34 0xE80A3D0u
#define OWNTOG_TITLE_35 0xE80A470u
#define OWNTOG_TITLE_36 0xE80A4C0u
#define OWNTOG_TITLE_37 0xE80A510u
#define OWNTOG_TITLE_38 0xE80A560u
#define OWNTOG_TITLE_39 0xE80A5B0u
#define OWNTOG_TITLE_40 0xE80A600u
#define OWNTOG_TITLE_41 0xE80A7E0u
#define OWNTOG_VAL_23 0xE7C7D5Cu
#define OWNTOG_VAL_24 0xE7C7D60u
#define OWNTOG_VAL_25 0xE7C7D64u
#define OWNTOG_VAL_26 0xE7C7D68u
#define OWNTOG_VAL_27 0xE7C7D6Cu
#define OWNTOG_VAL_28 0xE7C7D70u
#define OWNTOG_VAL_29 0xE7C7D74u
#define OWNTOG_VAL_30 0xE7C7D78u
#define OWNTOG_VAL_31 0xE7C7D7Cu
#define OWNTOG_VAL_32 0xE7C7D80u
#define OWNTOG_VAL_33 0xE7C7D84u
#define OWNTOG_VAL_34 0xE7C7D88u
#define OWNTOG_VAL_35 0xE7C7D8Cu
#define OWNTOG_VAL_36 0xE7C7D90u
#define OWNTOG_VAL_37 0xE7C7D94u
#define OWNTOG_VAL_38 0xE7C7D98u
#define OWNTOG_VAL_39 0xE7C7D9Cu
#define OWNTOG_VAL_40 0xE7C7DA0u
#define OWNTOG_VAL_41 0xE7C7DA4u
#define OWNTOG_TITLE_42 0xE80A650u
#define OWNTOG_TITLE_43 0xE80A6A0u
#define OWNTOG_TITLE_44 0xE80A6F0u
#define OWNTOG_TITLE_45 0xE80A740u
#define OWNTOG_VAL_42 0xE7C7DA8u
#define OWNTOG_VAL_43 0xE7C7DACu
#define OWNTOG_VAL_44 0xE7C7DB0u
#define OWNTOG_VAL_45 0xE7C7DB4u
#define OWNTOG_TITLE_46 0xE80A830u
#define OWNTOG_TITLE_47 0xE80A880u
#define OWNTOG_VAL_46 0xE7C7DB8u
#define OWNTOG_VAL_47 0xE7C7DBCu
#define OWNTOG_TITLE_49 0xE80A330u
#define OWNTOG_VAL_49 0xE7C7DC4u
#define OWNTOG_TITLE_50 0xE80A790u
#define OWNTOG_VAL_50 0xE7C7DC8u
#define OWNTOG_TITLE_51 0xE80A420u
#define OWNTOG_VAL_51 0xE7C7DCCu
#endif
