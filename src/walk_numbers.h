/* The walk and the idle of Jason's Look and Lucia's Look (looks_walk.h), one line for each person, by the names in face_numbers.h. Numbers of the game's own files, the same in
   both versions. The next line takes the whole walk out of the build: 1 into 0. */
#ifndef LEONIDA_WALK_NUMBERS_H
#define LEONIDA_WALK_NUMBERS_H
#define LOOKS_WALK 1

/* A switch for this person alone: 1 = the look brings the walk, 0 = Jason or Lucia keep their own. Then the set of clips and the clip in it for the walk, and the two for the
   idle; 0, 0 = none that can be used, the lead's stays. Kent Paul, Kirk, Mandy and Vicki have no walk of their own in the game: it deals them out one of the passers-by's.
   Todd has none either: here he has the general one for heavy men.
   Gallo's idle is the one beside his walk (3971D7D1). His other one (3241675A) is a set of poses without a clip: with it the player gets a T-pose between two movements. */
#define WALK_JASON(X) \
    X("Cal", 1, 0xCFBEF7ADu, 0xCF1168B0u, 0xCFBEF7ADu, 0x71C21326u) \
    X("Brian", 1, 0x0B1E4B40u, 0xCF1168B0u, 0, 0) \
    X("Kent Paul", 0, 0, 0, 0, 0) \
    X("Raul", 1, 0x191836D9u, 0xCF1168B0u, 0x191836D9u, 0x71C21326u) \
    X("Donnie", 1, 0x99379FB7u, 0x83504C9Cu, 0x7C3BDF2Bu, 0x71C21326u) \
    X("Dre'Quan", 1, 0x87B75500u, 0xCF1168B0u, 0x87B75500u, 0x71C21326u) \
    X("Boobie", 1, 0x0706DC03u, 0xCF1168B0u, 0x0706DC03u, 0x71C21326u) \
    X("Skunk Ape", 1, 0x77284A1Du, 0x83504C9Cu, 0, 0) \
    X("Gallo", 1, 0x80822F7Fu, 0xCF1168B0u, 0xAA74B96Cu, 0x71C21326u) \
    X("Todd", 1, 0x0768E2A6u, 0xCF1168B0u, 0xD5F538A1u, 0x71C21326u) \
    X("Kirk", 0, 0, 0, 0, 0) \

#define WALK_LUCIA(X) \
    X("Mandy", 0, 0, 0, 0, 0) \
    X("Vicki", 0, 0, 0, 0, 0) \
    X("Andrea", 1, 0x5EFA1030u, 0xCF1168B0u, 0x47F9BDC8u, 0x71C21326u) \
    X("Roxy", 1, 0x3095160Bu, 0xCF1168B0u, 0xB914BE8Fu, 0x71C21326u) \
    X("Bae-Luxe", 1, 0xB914BE8Fu, 0xCF1168B0u, 0x40BE4BDDu, 0x71C21326u) \

/* Where they stand: the lead's everyday walk and idle in the game's list of motions. Collection, motion, 1 = an idle, which number of it (the motion's own, that of one foot
   position, or what that position is mixed from), the foot position, and the lead's own set and clip.
   Left out: two walks of Jason's (5EF95725/D3D625E3 and /17585A87) and one of Lucia's (83FDD314/7D399112) for going while facing something else, which many passers-by use, and
   the tired walk (B52A33AD/970EFB1A), which is mixed from two and would change by half. These here are not the lead's alone either: 183 kinds of men and 83 of women take Jason's or
   Lucia's walk or idle in a state that has none of their own (low stamina, and a few without a name yet), and have the look's while it is on. */
#define JASON_WALK_SPOTS \
    { 0x5EF95725u, 0x68F2781Bu, 0, WALK_OWN, 0, { 0x0654165Au, 0xCF1168B0u } }, \
    { 0x5EF95725u, 0x68F2781Bu, 0, WALK_FOOT, 2, { 0x0654165Au, 0xCF1168B0u } }, \
    { 0x5EF95725u, 0x68F2781Bu, 0, WALK_MIX, 2, { 0x0654165Au, 0xCF1168B0u } }, \
    { 0x5EF95725u, 0x68F2781Bu, 0, WALK_FOOT, 4, { 0x0654165Au, 0xCF1168B0u } }, \
    { 0x5EF95725u, 0x68F2781Bu, 0, WALK_MIX, 4, { 0x0654165Au, 0xCF1168B0u } }, \
    { 0x5935028Bu, 0x68F2781Bu, 0, WALK_OWN, 0, { 0xFBF865CDu, 0xCF1168B0u } }, \
    { 0x5EF95725u, 0x71C21326u, 1, WALK_OWN, 0, { 0x31532DCEu, 0x71C21326u } }, \
    { 0x5935028Bu, 0x71C21326u, 1, WALK_OWN, 0, { 0xBA7EEE22u, 0x71C21326u } }

#define LUCIA_WALK_SPOTS \
    { 0x83FDD314u, 0x68F2781Bu, 0, WALK_OWN, 0, { 0xD10BE25Au, 0xCF1168B0u } }, \
    { 0x83FDD314u, 0x68F2781Bu, 0, WALK_FOOT, 2, { 0xD10BE25Au, 0xCF1168B0u } }, \
    { 0x83FDD314u, 0x68F2781Bu, 0, WALK_MIX, 2, { 0xD10BE25Au, 0xCF1168B0u } }, \
    { 0x83FDD314u, 0x68F2781Bu, 0, WALK_FOOT, 4, { 0xD10BE25Au, 0xCF1168B0u } }, \
    { 0x83FDD314u, 0x68F2781Bu, 0, WALK_MIX, 4, { 0xD10BE25Au, 0xCF1168B0u } }, \
    { 0x196E15B1u, 0x68F2781Bu, 0, WALK_OWN, 0, { 0xF8AA061Au, 0xCF1168B0u } }, \
    { 0x83FDD314u, 0x71C21326u, 1, WALK_OWN, 0, { 0x214CE0F5u, 0x71C21326u } }

#endif
