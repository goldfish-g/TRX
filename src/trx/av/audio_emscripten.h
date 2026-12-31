#pragma once

// How many samples the audio device asks for at a time. A browser fills the
// buffer between two frames of the page, so it has to last longer than a slow
// frame. WebAudio only takes powers of two.
#define AUDIO_SAMPLES 2048
