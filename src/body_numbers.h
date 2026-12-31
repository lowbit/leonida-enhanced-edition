/* The bodies of Jason's Look and Lucia's Look (looks_body.h), one line for each person, by the names in face_numbers.h. Numbers of the game's own files, the same in both versions.
   A body is a set of sliders in hundredths, 0 = average. Every person here has the same model and skeleton as Jason or Lucia.
   Two switches, each for this person alone: 1 = the look brings the build (sliders, relief, no muscle pictures), 0 = Jason or Lucia keep their own; and the same for the height.
   To take one out, change its 1 into 0. Then the height in thousandths, relief and material of the upper body and relief and material of the lower body, for Jason's only: his own have the
   muscles in them. Then 12 for fat: back, belly, butt, calf, chest, forearm, hips, one without a name yet, neck, shoulder, thigh, upper arm; 12 for muscle, the same regions;
   and 10 more: chest volume, chest height, breast spacing, hip height, biceps, breast lift, upper thigh width and three without a name.
   Left out, because the lead's preset has no room for them: Cal's muscle at the upper arm (10), Donnie's (20) and ten small ones of Bae-Luxe's. */
#ifndef LEONIDA_BODY_NUMBERS_H
#define LEONIDA_BODY_NUMBERS_H

/* each slider: its number, the bones it moves for more and those for less than average. Which is which goes by the values in the game's presets, not by their order there */
#define BODY_SLIDERS(X) \
    X(0x8D9F6ACFu, 0x722B3991u, 0xE79422CFu) /* fat back */ \
    X(0x3CE443F0u, 0xEFC858C0u, 0x74A5940Eu) /* fat belly */ \
    X(0x7D605FDCu, 0xB65F7951u, 0x1D70BFC2u) /* fat butt */ \
    X(0x04C1466Fu, 0x4C92B04Au, 0xB3925C52u) /* fat calf */ \
    X(0x4C36E931u, 0xFBC18785u, 0x47164EB7u) /* fat chest */ \
    X(0xD58EF471u, 0x7E5F130Bu, 0x49C5AC98u) /* fat forearm */ \
    X(0x15D0A4A8u, 0x0978BF99u, 0x596B89F1u) /* fat hips */ \
    X(0xDE96EAB6u, 0xB0C81E7Fu, 0x9FFEC641u) /* fat ? */ \
    X(0x9CEDFC34u, 0x334633C1u, 0xEFC4DBFFu) /* fat neck */ \
    X(0x4FA37EEAu, 0x6D8264CAu, 0xFB039566u) /* fat shoulder */ \
    X(0x8AB16CDEu, 0x525A6395u, 0x7636CA63u) /* fat thigh */ \
    X(0x488AAFC9u, 0xC8A41369u, 0x5A7029E5u) /* fat upperarm */ \
    X(0x9CE13CA4u, 0x083E8443u, 0x54E52E85u) /* muscle back */ \
    X(0x9E38A73Eu, 0x860A629Au, 0x561A14CCu) /* muscle belly */ \
    X(0x1342F586u, 0x2267FEEBu, 0xC9A021C1u) /* muscle butt */ \
    X(0x38E83680u, 0x798AA11Fu, 0xE6781BB4u) /* muscle calf */ \
    X(0xACC9E540u, 0xF8CA1901u, 0xDBA5F186u) /* muscle chest */ \
    X(0x10E5DBA7u, 0x33C4E1EAu, 0xA4B78DE6u) /* muscle forearm */ \
    X(0x2BAE83F2u, 0xFC1AAED3u, 0xD480A9EEu) /* muscle hips */ \
    X(0x020FBAE0u, 0x3F088CD7u, 0x0CCCE700u) /* muscle ? */ \
    X(0xAF123D68u, 0x97D111CFu, 0x260C5EFDu) /* muscle neck */ \
    X(0xF4992B1Fu, 0xAB82DA7Bu, 0xD986861Du) /* muscle shoulder */ \
    X(0x5E046BF7u, 0x9E37DC2Eu, 0xEE5EFE7Cu) /* muscle thigh */ \
    X(0x7F76781Du, 0x37657A6Bu, 0x7C25E2B8u) /* muscle upperarm */ \
    X(0x70B0D600u, 0x377B0101u, 0x48F90678u) /* chest volume */ \
    X(0xBD1A803Cu, 0xA064C82Bu, 0x9B89A2B0u) /* chest height */ \
    X(0x2651EB30u, 0xB3E7142Fu, 0x36C800C8u) /* breast spacing */ \
    X(0x6D8AC802u, 0xA64A2B22u, 0xEE16A69Cu) /* hip height */ \
    X(0xC88F0058u, 0xC0FD5915u, 0x6DB5E9A1u) /* biceps volume */ \
    X(0xB51B08C2u, 0xF9BC636Eu, 0x12B6DD5Fu) /* breast lift */ \
    X(0x70810061u, 0x6C83D62Bu, 0x5FEE9DBEu) /* upper thigh width */ \
    X(0x6771D74Bu, 0x5A502AE2u, 0xCCD04271u) /* 6771D74B */ \
    X(0x0C638D39u, 0xA981E727u, 0x0D3E1127u) /* 0C638D39 */ \
    X(0xB0EAE798u, 0x8A7D0C78u, 0xB2EFCB7Fu) /* B0EAE798 */ \

#define BODY_PLAIN 0x1095FF70B2EA1BA2ull, 0x79A6A00EABDB393Eull, 0x9F2705ECD6184AACull, 0x65208491DF9004AEull      /* what most men have */
#define BODY_HER   0, 0, 0, 0                          /* Lucia keeps her own, it is a plain one */
#define BODY_JASON(X) \
    X("Cal", 1, 1, 945, 0x5060910982F20A4Bull, 0x79A6A00EABDB393Eull, 0xFC6DF32530C78DF0ull, 0x65208491DF9004AEull, 70, 100, 60, 80, 80, 30, 60, 70, 30, -10, 50, 60,   10, 10, 10, 20, 10, 10, 10, 10, 10, 10, 20, 0,   10, 40, -20, 100, 0, 0, 0, 0, 0, 0) \
    X("Brian", 1, 1, 1000, 0x031C5836EC63A4AAull, 0x79A6A00EABDB393Eull, 0xF236E5ECE8EBA7C3ull, 0x65208491DF9004AEull, 100, 80, 50, 60, 70, 30, 70, 60, 30, 80, 40, 90,   20, 0, 0, 0, 20, 40, 0, 100, 40, 0, 0, 0,   0, -20, -40, 80, 0, 0, 0, 0, 0, 0) \
    X("Kent Paul", 1, 1, 1000, 0x2841806E37AC937Eull, 0x79A6A00EABDB393Eull, 0x9F2705ECD6184AACull, 0x65208491DF9004AEull, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0) \
    X("Raul", 1, 1, 1000, 0x3A317F793BD25121ull, 0x79A6A00EABDB393Eull, 0x3CDD7B81DA4CE050ull, 0x65208491DF9004AEull, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0) \
    X("Donnie", 1, 1, 973, BODY_PLAIN, -100, -80, -100, -100, -50, -70, -100, -60, -60, -90, -70, -80,   30, 40, 30, 30, 40, 30, 40, 40, 30, 30, 30, 0,   0, 0, 40, -20, 40, 0, 0, 0, 20, 0) \
    X("Dre'Quan", 1, 1, 1000, BODY_PLAIN, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60, 60,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0) \
    X("Boobie", 1, 1, 1082, BODY_PLAIN, 70, 50, 60, 30, 60, 60, 60, 50, 60, 60, 40, 50,   20, 0, 0, 0, 40, 0, 0, 0, 0, 0, 0, 20,   -20, -20, 0, 40, 20, 0, 0, 0, 0, 0) \
    X("Skunk Ape", 1, 1, 1130, 0xE3671B0EE5C88CBAull, 0x425049866B2F815Bull, 0x3DC09307092D4D03ull, 0xFBCC9AF2B657BA38ull, 50, 30, 0, 20, 40, 80, 50, 30, 20, 0, 0, 40,   100, 80, 100, 100, 80, 60, 100, 100, 100, 100, 100, 100,   -10, 0, 60, 40, 100, 0, 0, 50, 0, 0) \
    X("Gallo", 1, 1, 945, 0x031C5836EC63A4AAull, 0x79A6A00EABDB393Eull, 0xF236E5ECE8EBA7C3ull, 0x65208491DF9004AEull, 50, 80, 0, 0, 60, 30, 100, 40, 40, -30, -20, 20,   0, 0, 80, 40, 40, 0, 80, 0, 0, 20, 60, 0,   -20, 80, 0, 40, 100, -40, 0, 0, 0, 0) \
    X("Todd", 1, 1, 1000, 0x031C5836EC63A4AAull, 0x79A6A00EABDB393Eull, 0xF236E5ECE8EBA7C3ull, 0x65208491DF9004AEull, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40, 40,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0) \
    X("Kirk", 1, 1, 1000, 0x11400CF030070D8Bull, 0x79A6A00EABDB393Eull, 0x511ABE6CF550E580ull, 0x65208491DF9004AEull, -60, -60, -60, -60, -60, -60, -60, -60, -60, -60, -60, -60,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0) \

#define BODY_LUCIA(X) \
    X("Mandy", 1, 1, 1000, BODY_HER, 0, 0, 20, 20, 0, 0, 20, 0, 0, 0, 40, 0,   20, 20, 40, 0, 20, 20, 20, 20, 20, 20, 0, 20,   40, -60, 0, 0, 0, -40, 60, 0, 0, 0) \
    X("Vicki", 1, 1, 1000, BODY_HER, 0, 0, 40, 0, 0, -20, -40, -40, 0, 0, 0, -20,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   70, -40, 20, 0, 0, 0, 0, 0, 0, 20) \
    X("Andrea", 1, 1, 971, BODY_HER, -20, -20, -20, -20, -20, -20, -20, -20, -20, -20, -20, -20,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0) \
    X("Roxy", 1, 1, 942, BODY_HER, 10, 40, 60, 40, -10, 10, 30, 20, 40, -20, 50, 40,   0, 0, 0, 0, 0, 0, 0, 0, 0, 40, 20, 0,   50, -60, -60, 20, 0, 20, 30, 20, 0, 50) \
    X("Bae-Luxe", 1, 1, 1029, BODY_HER, 0, 20, 30, 0, 20, -50, 0, 0, -20, 0, 40, 0,   40, 40, 40, 60, 40, 40, 40, 40, 40, 40, 0, 40,   0, -40, 60, 0, 0, 80, 0, 40, 0, 20) \

/* Jason and Lucia themselves. The training puts one piece on them that draws nothing and says a body preset and the name of a set of muscle pictures: the piece, its preset, its name */
#define JASON_STATES { 0x3D95302Fu, 0x9E9BF050u, 0x07A6CB53u }, { 0xD88FE72Du, 0xDA23F843u, 0x452795E0u }, { 0xBE8672B5u, 0x1482AB9Du, 0x14EF97DAu }, { 0xAC77002Eu, 0x22E99B30u, 0x4D52E4C1u }, { 0xBE097CA3u, 0xC641BBD3u, 0x5B2C9644u }, { 0x01B58F25u, 0x6BD43B17u, 0xB81FA1E0u }, { 0x154286CDu, 0x4FF4C8C7u, 0x16E84506u }, { 0x8595C4C1u, 0xDBB85268u, 0xAD22B2C5u }, { 0xD6304F1Eu, 0xECCBFBF0u, 0x68FC27FBu }
#define LUCIA_STATES { 0x4EEC8703u, 0x7D3E30DAu, 0x0B4D677Au }, { 0x60B2AA8Fu, 0x71D41A06u, 0x88B37D85u }, { 0x9D40F390u, 0x63C708E9u, 0x07A6CB53u }, { 0x29A6278Bu, 0x5E18BE56u, 0x452795E0u }, { 0x0493F95Du, 0x31167F3Du, 0x14EF97DAu }, { 0x22A15897u, 0x95072AC5u, 0x4D52E4C1u }, { 0xD3DD051Du, 0x6B0CA890u, 0x5B2C9644u }, { 0x4F23A9D1u, 0x11F4B2BDu, 0xB81FA1E0u }, { 0xE3213548u, 0x328E127Bu, 0x16E84506u }, { 0x595DFCFCu, 0x9E4709A0u, 0xAD22B2C5u }, { 0x7A9CF563u, 0xB869946Cu, 0x68FC27FBu }, { 0xC7AC1E45u, 0x89F3DD1Du, 0x07A6CB53u }
/* the one of these presets the looks are written into, because only they have it and it has the most places: its number, its sliders (which one of BODY_SLIDERS, hundredths) and its bones
   (which slider, 1 = the name for less) in the order of the file */
#define JASON_PRESET 0xDA23F843u
#define JASON_SLIDERS { 31, 20 }, { 29, 15 }, { 26, -5 }, { 24, 100 }, { 25, -10 }, { 0, 30 }, { 1, 30 }, { 2, 30 }, { 4, 5 }, { 5, 17 }, { 7, 26 }, { 11, 70 }, { 12, 20 }, { 13, 20 }, { 16, 8 }, { 20, 50 }, { 21, 37 }, { 22, 0 }, { 23, 0 }, { 28, 0 }, { 10, 13 }, { 17, 20 }, { 32, -100 }, { 6, 44 }, { 9, 40 }, { 15, 30 }, { 8, 31 }
#define JASON_BONES { 12, 0 }, { 13, 0 }, { 16, 0 }, { 20, 0 }, { 21, 0 }, { 22, 1 }, { 23, 1 }, { 28, 1 }, { 17, 0 }, { 32, 1 }, { 15, 0 }, { 0, 0 }, { 1, 0 }, { 2, 0 }, { 4, 0 }, { 5, 0 }, { 7, 0 }, { 11, 0 }, { 10, 0 }, { 6, 0 }, { 9, 0 }, { 8, 0 }, { 31, 0 }, { 29, 0 }, { 26, 1 }, { 24, 0 }, { 25, 1 }
#define LUCIA_PRESET 0x6B0CA890u
#define LUCIA_SLIDERS { 0, 13 }, { 29, -6 }, { 1, 20 }, { 2, 46 }, { 3, 13 }, { 4, 6 }, { 5, 10 }, { 6, 40 }, { 7, 13 }, { 8, 10 }, { 9, 0 }, { 10, 36 }, { 11, 20 }, { 14, 6 }, { 12, 30 }, { 28, 10 }, { 17, 20 }, { 19, 10 }, { 20, 20 }, { 21, 20 }, { 32, 10 }, { 23, 10 }
#define LUCIA_BONES { 0, 0 }, { 29, 1 }, { 1, 0 }, { 2, 0 }, { 3, 0 }, { 4, 0 }, { 5, 0 }, { 6, 0 }, { 7, 0 }, { 8, 0 }, { 9, 0 }, { 10, 0 }, { 11, 0 }, { 14, 0 }, { 12, 0 }, { 28, 0 }, { 17, 0 }, { 19, 0 }, { 20, 0 }, { 21, 0 }, { 32, 0 }, { 23, 0 }
/* the sets of clothes only they have that say a height, which wins over the person's own; and that height in thousandths */
#define JASON_SETS_HEIGHT 1027
#define JASON_HEIGHT_SETS 0xB2DBF11Fu, 0xB2985E12u, 0xC0EEFABFu, 0x4C8591EEu, 0x6A1CCD1Cu, 0xE7EB48B7u, 0x76ECF0D2u, 0xCC393AF0u, 0xD9D8598Eu, 0x8F7DC3AEu, 0x41BB282Au, 0x6FF08494u, 0x9E9761E1u, 0x05993367u, 0xA749F6CAu, 0x3A8AA171u
#define LUCIA_SETS_HEIGHT 942
#define LUCIA_HEIGHT_SETS 0x3A30A5F3u, 0xAABD9193u, 0x1A8EFDCCu, 0xD5A7889Fu, 0x8F649793u, 0x04AE0608u, 0xF13A5F21u, 0xFA57715Bu
/* how many sliders, training pieces and sets of clothes that is */
#define JASON_COUNTS 27, 9, 16
#define LUCIA_COUNTS 22, 12, 8

#endif
