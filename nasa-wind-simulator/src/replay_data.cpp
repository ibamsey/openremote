#include "replay_data.h"

// First 30 sentences from fixtures/mwv-healthy-aug21.txt (OpenPlotter skserver-raw Aug 2026)
const char* const REPLAY_SENTENCES[] = {
    "$WIMWV,246,R,5.6,N,A*3E",
    "$WIMWV,246,R,5.7,N,A*3F",
    "$WIMWV,246,R,5.7,N,A*3F",
    "$WIMWV,246,R,5.8,N,A*30",
    "$WIMWV,246,R,5.8,N,A*30",
    "$WIMWV,246,R,5.9,N,A*31",
    "$WIMWV,248,R,5.9,N,A*3F",
    "$WIMWV,249,R,5.9,N,A*3E",
    "$WIMWV,251,R,5.9,N,A*37",
    "$WIMWV,251,R,5.9,N,A*37",
    "$WIMWV,251,R,5.9,N,A*37",
    "$WIMWV,251,R,5.9,N,A*37",
    "$WIMWV,250,R,5.9,N,A*36",
    "$WIMWV,249,R,5.9,N,A*3E",
    "$WIMWV,248,R,5.9,N,A*3F",
    "$WIMWV,248,R,5.9,N,A*3F",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
    "$WIMWV,247,R,5.9,N,A*30",
};

const size_t REPLAY_SENTENCE_COUNT = sizeof(REPLAY_SENTENCES) / sizeof(REPLAY_SENTENCES[0]);
