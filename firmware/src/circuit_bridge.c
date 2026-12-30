#include "circuit_groovebox.h"

static const uint8_t CG_DRUM_GM_NOTES[4] = { 36, 38, 42, 46 };

void FMini_BridgeNoteOn(uint8_t track, uint8_t note, uint8_t velocity)
{
    if (track >= NTRK) return;
    track_t *t = &trk[track];
    t->p[P_MUTE] = 0;
    trk_note_on(t, note, velocity);
}

void FMini_BridgeNoteOff(uint8_t track, uint8_t note)
{
    if (track >= NTRK) return;
    track_t *t = &trk[track];
    trk_note_off(t, note);
}

void FMini_BridgeDrumTrigger(uint8_t drum_idx, uint8_t velocity)
{
    track_t *t = &trk[3];
    t->p[P_MUTE] = 0;
    uint8_t gm_note = CG_DRUM_GM_NOTES[drum_idx & 3u];
    trk_note_on(t, gm_note, velocity);
}

void circuit_bridge_init(void)
{
    CG_Init();
    for (uint8_t i = 0; i < NTRK; i++) {
        trk[i].p[P_MUTE] = 0;
    }
}

void circuit_bridge_pads(uint32_t hits)
{
    for (uint8_t p = 0; p < 16; p++) {
        if ((hits >> p) & 1u) {
            CG_OnPadDown(p, 110);
            CG_OnPadUp(p);
        }
    }
}

void circuit_bridge_tick(uint32_t now_ms, uint16_t bpm)
{
    static uint32_t last_tick_ms = 0;
    if (bpm < 40) bpm = 120;
    uint32_t tick_interval_ms = 60000u / ((uint32_t)bpm * 24u);
    if (tick_interval_ms == 0) tick_interval_ms = 1;

    while ((now_ms - last_tick_ms) >= tick_interval_ms) {
        last_tick_ms += tick_interval_ms;
        CG_OnTick24PPQN();
    }

    for (uint8_t i = 0; i < NTRK; i++) {
        uint16_t gain_q15 = CG_GetTrackGainQ15(i);
        trk[i].p[P_VOICE] = (int16_t)((gain_q15 * 127u) >> 15);
    }
}
