#define abs(x) ((x) < 0 ? -(x) : (x))
#ifndef CIRCUIT_GROOVEBOX_H
#define CIRCUIT_GROOVEBOX_H

#include <stdint.h>
#include <stdbool.h>

#define CG_NUM_TRACKS       4
#define CG_PATTERNS_PER_TRK 4
#define CG_MAX_CHAIN_LEN    8
#define CG_STEPS_PER_PAT    16
#define CG_MAX_POLY         4
#define CG_NUM_PROJECTS     16

typedef enum {
    CG_VIEW_STEP = 0,
    CG_VIEW_PATTERNS,
    CG_VIEW_PROJECTS
} CG_PadView_t;

typedef struct {
    uint8_t notes[CG_MAX_POLY];
    uint8_t velocity;
    uint8_t gate_ticks;
    uint8_t micro_step;
    uint8_t probability;
    int8_t  p_lock_cutoff;
} CG_SynthStep_t;

typedef struct {
    uint8_t drum_mask;
    uint8_t velocity;
} CG_DrumStep_t;

typedef struct {
    union {
        CG_SynthStep_t synth[CG_STEPS_PER_PAT];
        CG_DrumStep_t  drum[CG_STEPS_PER_PAT];
    };
    uint8_t start_step;
    uint8_t end_step;
} CG_Pattern_t;

typedef struct {
    uint16_t bpm;
    CG_Pattern_t patterns[CG_NUM_TRACKS][CG_PATTERNS_PER_TRK];
    uint8_t track_volume[CG_NUM_TRACKS];
} CG_Project_t;

void CG_Init(void);
void CG_SetPlaying(bool play);
bool CG_IsPlaying(void);
void CG_SetView(CG_PadView_t view);
void CG_OnTick24PPQN(void);

void CG_OnPadDown(uint8_t pad_idx, uint8_t vel);
void CG_OnPadUp(uint8_t pad_idx);
void CG_OnKeyDown(uint8_t midi_note, uint8_t vel);
void CG_OnKeyUp(uint8_t midi_note);

void CG_OnMixButtonDown(uint32_t now_ms);
void CG_OnMixButtonUp(uint32_t now_ms);
bool CG_HandleFader(uint8_t fader_idx, uint8_t val_0_127);
int32_t CG_GetTrackGainQ15(uint8_t track_idx);
void CG_RenderPadLEDs(uint32_t led_rgb[16]);

#endif
