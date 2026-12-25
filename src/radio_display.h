/* Radio wheel text only. Never use the presentation delay to decide whether
 * to tune, skip or play. The stall detector documents an On flag retained
 * in a silent vehicle with no emitter (radio_stall.h). */
#ifndef LEONIDA_RADIO_DISPLAY_H
#define LEONIDA_RADIO_DISPLAY_H

#include <stdint.h>
#include <string.h>

enum radio_signal { RADIO_UNKNOWN, RADIO_OFF, RADIO_NO_EMITTER, RADIO_ACTIVE };
struct radio_display {
    enum radio_signal candidate;
    int64_t since;
    int show_song;
};

static inline enum radio_signal radio_signal(int power, int emitter) {
    if (!power) return RADIO_OFF;
    if (power != 1 || emitter < 0) return RADIO_UNKNOWN;
    return emitter ? RADIO_ACTIVE : RADIO_NO_EMITTER;
}

/* Keep the half-second window for a new title or a transient emitter gap.
 * A confirmed Off can clear sooner. A failed read breaks the observation
 * interval without inventing an Off transition. */
static inline void radio_observe(struct radio_display *s, enum radio_signal in, int64_t now) {
    if (s->candidate != in) {
        s->candidate = in;
        s->since = now;
    }
    if (in != RADIO_UNKNOWN && now - s->since >= (in == RADIO_OFF ? 200 : 500))
        s->show_song = in == RADIO_ACTIVE;
}

enum radio_refresh { REFRESH_NONE, REFRESH_SONG, REFRESH_STATION };

/* A station-only redraw is a same-entry focus, never a neighbour hop.
 * Missing metadata with a playing emitter does not imply the radio is off. */
static inline enum radio_refresh radio_refresh_for(const struct radio_display *s,
        int mode, uint32_t wheel, const char *before, const char *after) {
    if (!mode || !*before || !strcmp(before, after)) return REFRESH_NONE;
    int had = strstr(before, "~n~") != NULL;
    if (strstr(after, "~n~"))
        return had || mode == 2 ? REFRESH_SONG : REFRESH_NONE;
    if (mode == 2 && wheel && had && !s->show_song &&
        (s->candidate == RADIO_OFF || s->candidate == RADIO_NO_EMITTER))
        return REFRESH_STATION;
    return REFRESH_NONE;
}

static inline int radio_station_focus(uint32_t requested, uint32_t current,
        int highlighted, enum radio_signal signal) {
    return requested && requested == current && highlighted &&
           (signal == RADIO_OFF || signal == RADIO_NO_EMITTER);
}
#endif
