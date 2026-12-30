#include "circuit_groovebox.h"
#include <stdlib.h>
#include <string.h>

extern void FMini_BridgeNoteOn(uint8_t track, uint8_t note, uint8_t vel);
extern void FMini_BridgeNoteOff(uint8_t track, uint8_t note);
extern void FMini_BridgeDrumTrigger(uint8_t drum_id, uint8_t vel);

static CG_Project_t proj;
static CG_PadView_t current_view = CG_VIEW_STEP;
static uint8_t selected_track = 0;
static uint8_t selected_drum = 0;
static bool is_playing = false;

static uint8_t chain[CG_NUM_TRACKS][CG_MAX_CHAIN_LEN];
static uint8_t chain_len[CG_NUM_TRACKS] = {1, 1, 1, 1};
static uint8_t chain_idx[CG_NUM_TRACKS] = {0, 0, 0, 0};
static uint8_t step_pos[CG_NUM_TRACKS]  = {0, 0, 0, 0};
static uint8_t tick_accum[CG_NUM_TRACKS] = {0, 0, 0, 0};

static int8_t held_pad = -1;
static bool pad_edited_by_key = false;
static uint8_t last_chord[CG_MAX_POLY] = {60, 0, 0, 0};
static uint8_t held_keys = 0;
static uint8_t held_pat_pads[CG_NUM_TRACKS] = {0};

static bool mixer_fader_mode = false;
static bool fader_picked_up[4] = {false};
static uint32_t mix_btn_down_ms = 0;

static const uint32_t TRACK_COLORS[CG_NUM_TRACKS] = {
    0x0088FF, // Track 1: Niebieski
    0x00FF44, // Track 2: Zielony
    0xFF00AA, // Track 3: Magenta
    0xFF8800  // Track 4 (Drum): Pomarańczowy
};

void CG_Init(void) {
    memset(&proj, 0, sizeof(proj));
    proj.bpm = 120;
    for (int t = 0; t < CG_NUM_TRACKS; t++) {
        proj.track_volume[t] = 100;
        for (int p = 0; p < CG_PATTERNS_PER_TRK; p++) {
            proj.patterns[t][p].start_step = 0;
            proj.patterns[t][p].end_step = 15;
        }
    }
}

void CG_SetPlaying(bool play) {
    is_playing = play;
    if (play) {
        for (int t = 0; t < CG_NUM_TRACKS; t++) {
            uint8_t pat = chain[t][chain_idx[t]];
            step_pos[t] = proj.patterns[t][pat].start_step;
            tick_accum[t] = 0;
        }
    }
}

bool CG_IsPlaying(void) {
    return is_playing;
}

void CG_SetView(CG_PadView_t view) {
    current_view = view;
    held_pad = -1;
}

void CG_OnMixButtonDown(uint32_t now_ms) {
    mix_btn_down_ms = now_ms;
    mixer_fader_mode = !mixer_fader_mode;
    for (int i = 0; i < 4; i++) fader_picked_up[i] = false;
}

void CG_OnMixButtonUp(uint32_t now_ms) {
    if ((now_ms - mix_btn_down_ms) > 250 && mixer_fader_mode) {
        mixer_fader_mode = false;
    }
}

bool CG_HandleFader(uint8_t fader_idx, uint8_t val_0_127) {
    if (!mixer_fader_mode || fader_idx >= 4) return false;

    if (!fader_picked_up[fader_idx]) {
        if (abs((int)val_0_127 - (int)proj.track_volume[fader_idx]) <= 3) {
            fader_picked_up[fader_idx] = true;
        } else {
            return true;
        }
    }
    proj.track_volume[fader_idx] = val_0_127;
    return true;
}

int32_t CG_GetTrackGainQ15(uint8_t track_idx) {
    int32_t norm = proj.track_volume[track_idx] * 258;
    return (norm * norm) >> 15;
}

static void CG_TriggerTrackStep(uint8_t t, uint8_t step) {
    uint8_t pat = chain[t][chain_idx[t]];
    if (t < 3) {
        CG_SynthStep_t *st = &proj.patterns[t][pat].synth[step];
        for (int i = 0; i < CG_MAX_POLY; i++) {
            if (st->notes[i] > 0) {
                FMini_BridgeNoteOn(t, st->notes[i], st->velocity);
            }
        }
    } else {
        CG_DrumStep_t *dst = &proj.patterns[3][pat].drum[step];
        for (uint8_t d = 0; d < 4; d++) {
            if (dst->drum_mask & (1 << d)) {
                FMini_BridgeDrumTrigger(d, dst->velocity);
            }
        }
    }
}

void CG_OnTick24PPQN(void) {
    if (!is_playing) return;

    for (uint8_t t = 0; t < CG_NUM_TRACKS; t++) {
        uint8_t pat_idx = chain[t][chain_idx[t]];
        CG_Pattern_t *pat = &proj.patterns[t][pat_idx];

        if (tick_accum[t] == 0) {
            CG_TriggerTrackStep(t, step_pos[t]);
        }

        tick_accum[t]++;
        if (tick_accum[t] >= 6) {
            tick_accum[t] = 0;
            step_pos[t]++;
            if (step_pos[t] > pat->end_step) {
                step_pos[t] = pat->start_step;
                if (chain_len[t] > 1) {
                    chain_idx[t] = (chain_idx[t] + 1) % chain_len[t];
                }
            }
        }
    }
}

void CG_OnPadDown(uint8_t pad_idx, uint8_t vel) {
    if (pad_idx >= 16) return;

    if (current_view == CG_VIEW_STEP) {
        held_pad = pad_idx;
        pad_edited_by_key = false;
    } else if (current_view == CG_VIEW_PATTERNS) {
        uint8_t t = pad_idx / 4;
        uint8_t p = pad_idx % 4;
        selected_track = t;
        if (held_pat_pads[t] == 0) {
            chain[t][0] = p;
            chain_len[t] = 1;
            chain_idx[t] = 0;
        } else if (chain_len[t] < CG_MAX_CHAIN_LEN) {
            chain[t][chain_len[t]++] = p;
        }
        held_pat_pads[t] |= (1 << p);
    }
}

void CG_OnPadUp(uint8_t pad_idx) {
    if (pad_idx >= 16) return;

    if (current_view == CG_VIEW_STEP && held_pad == pad_idx && !pad_edited_by_key) {
        uint8_t t = selected_track;
        uint8_t pat = chain[t][chain_idx[t]];

        if (t < 3) {
            CG_SynthStep_t *st = &proj.patterns[t][pat].synth[pad_idx];
            if (st->notes[0] > 0) {
                memset(st->notes, 0, CG_MAX_POLY);
            } else {
                memcpy(st->notes, last_chord, CG_MAX_POLY);
                st->velocity = 100;
                st->gate_ticks = 6;
            }
        } else {
            uint8_t bit = (1 << selected_drum);
            proj.patterns[3][pat].drum[pad_idx].drum_mask ^= bit;
            proj.patterns[3][pat].drum[pad_idx].velocity = 110;
        }
    } else if (current_view == CG_VIEW_PATTERNS) {
        held_pat_pads[pad_idx / 4] &= ~(1 << (pad_idx % 4));
    }

    if (held_pad == pad_idx) held_pad = -1;
}

void CG_OnKeyDown(uint8_t midi_note, uint8_t vel) {
    uint8_t t = selected_track;
    if (t < 3) {
        FMini_BridgeNoteOn(t, midi_note, vel);
    } else {
        selected_drum = midi_note % 4;
        FMini_BridgeDrumTrigger(selected_drum, vel);
    }

    if (held_keys == 0) {
        memset(last_chord, 0, CG_MAX_POLY);
        last_chord[0] = midi_note;
    } else if (held_keys < CG_MAX_POLY) {
        last_chord[held_keys] = midi_note;
    }
    held_keys++;

    if (current_view == CG_VIEW_STEP && held_pad >= 0 && t < 3) {
        uint8_t pat = chain[t][chain_idx[t]];
        CG_SynthStep_t *st = &proj.patterns[t][pat].synth[held_pad];
        if (!pad_edited_by_key) {
            memset(st->notes, 0, CG_MAX_POLY);
            pad_edited_by_key = true;
        }
        for (int i = 0; i < CG_MAX_POLY; i++) {
            if (st->notes[i] == 0) {
                st->notes[i] = midi_note;
                st->velocity = vel;
                st->gate_ticks = 6;
                break;
            }
        }
    }
}

void CG_OnKeyUp(uint8_t midi_note) {
    if (selected_track < 3) FMini_BridgeNoteOff(selected_track, midi_note);
    if (held_keys > 0) held_keys--;
}

void CG_RenderPadLEDs(uint32_t led_rgb[16]) {
    for (uint8_t i = 0; i < 16; i++) {
        uint32_t col = 0x000000;
        if (current_view == CG_VIEW_STEP) {
            uint8_t t = selected_track;
            uint8_t pat = chain[t][chain_idx[t]];
            bool active = (t < 3)
                ? (proj.patterns[t][pat].synth[i].notes[0] > 0)
                : ((proj.patterns[3][pat].drum[i].drum_mask & (1 << selected_drum)) != 0);
            if (active) col = TRACK_COLORS[t];
            if (is_playing && i == step_pos[t]) col = 0xFFFFFF;
        } else if (current_view == CG_VIEW_PATTERNS) {
            uint8_t t = i / 4;
            uint8_t p = i % 4;
            col = (chain[t][chain_idx[t]] == p) ? TRACK_COLORS[t] : 0x111111;
        }
        led_rgb[i] = col;
    }
}
