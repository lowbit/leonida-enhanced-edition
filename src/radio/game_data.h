#ifndef LEONIDA_RADIO_GAME_DATA_H
#define LEONIDA_RADIO_GAME_DATA_H

/* Shared by the player, station helper and payload. The addresses are the build's (game/<version>). */
#include "data_radio.h"

/* The 16 wheel icon entries and the station asset fit their existing reservations. */
#define RADIO_MAX_FOLDERS 16
#define RADIO_SONG_SIZE   192
#define RADIO_ASSET_OFF   0x700u
#define RADIO_ASSET_SIZE  0x400u

#endif
