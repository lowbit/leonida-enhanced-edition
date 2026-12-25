/* Host test for wheel power and redraw decisions. */
#include <assert.h>
#include <stdio.h>
#include "radio_display.h"

int main(void) {
    struct radio_display d = {0};
    const char *name = "MyTunes", *a = "MyTunes~n~A~n~Artist", *b = "MyTunes~n~B";
    assert(radio_signal(-1, 0) == RADIO_UNKNOWN);
    assert(radio_signal(1, -1) == RADIO_UNKNOWN);
    radio_observe(&d, radio_signal(1, 1), 0);
    radio_observe(&d, RADIO_ACTIVE, 499);
    assert(!d.show_song);
    radio_observe(&d, RADIO_ACTIVE, 500);
    assert(d.show_song);
    assert(radio_refresh_for(&d, 2, 7, name, a) == REFRESH_SONG);
    assert(radio_refresh_for(&d, 2, 7, a, b) == REFRESH_SONG);
    assert(radio_refresh_for(&d, 2, 7, a, name) == REFRESH_NONE); /* title loading */
    assert(radio_refresh_for(&d, 1, 7, name, a) == REFRESH_NONE);
    assert(radio_refresh_for(&d, 1, 7, a, b) == REFRESH_SONG);
    assert(radio_refresh_for(&d, 0, 7, a, b) == REFRESH_NONE);

    /* Neither a short source switch nor an unreadable sample is Off. */
    radio_observe(&d, radio_signal(1, 0), 600);
    radio_observe(&d, RADIO_NO_EMITTER, 1099);
    assert(d.show_song);
    radio_observe(&d, RADIO_ACTIVE, 1100);
    radio_observe(&d, RADIO_OFF, 1200);
    radio_observe(&d, RADIO_UNKNOWN, 1300);
    radio_observe(&d, radio_signal(0, 1), 1450);
    radio_observe(&d, RADIO_OFF, 1649);
    assert(d.show_song);
    radio_observe(&d, RADIO_OFF, 1650);
    assert(!d.show_song);
    assert(radio_refresh_for(&d, 2, 7, a, name) == REFRESH_STATION);
    assert(radio_refresh_for(&d, 2, 7, name, name) == REFRESH_NONE);
    assert(radio_refresh_for(&d, 2, 0, a, name) == REFRESH_NONE);
    assert(radio_refresh_for(&d, 1, 7, a, name) == REFRESH_NONE);
    assert(radio_refresh_for(&d, 0, 7, a, name) == REFRESH_NONE);
    assert(radio_station_focus(7, 7, 1, RADIO_OFF));
    assert(!radio_station_focus(7, 8, 1, RADIO_OFF));  /* reopened */
    assert(!radio_station_focus(7, 7, 0, RADIO_OFF));  /* changed station */
    assert(!radio_station_focus(7, 7, 1, RADIO_ACTIVE));
    assert(!radio_station_focus(7, 7, 1, RADIO_UNKNOWN));
    assert(!radio_station_focus(0, 0, 1, RADIO_OFF));

    radio_observe(&d, RADIO_ACTIVE, 1700);
    radio_observe(&d, RADIO_ACTIVE, 2200);
    assert(d.show_song && radio_refresh_for(&d, 2, 8, name, a) == REFRESH_SONG);
    radio_observe(&d, RADIO_NO_EMITTER, 2300);
    radio_observe(&d, RADIO_NO_EMITTER, 2800);
    assert(!d.show_song && radio_refresh_for(&d, 2, 8, a, name) == REFRESH_STATION);
    assert(radio_station_focus(8, 8, 1, RADIO_NO_EMITTER));
    radio_observe(&d, RADIO_NO_EMITTER, 5800); /* reopened, old metadata still present */
    assert(!d.show_song);
    radio_observe(&d, RADIO_ACTIVE, 5900);
    radio_observe(&d, RADIO_ACTIVE, 6400);
    assert(d.show_song);
    puts("radio display tests passed");
}
