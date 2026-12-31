#pragma once

// How many samples the audio device asks for at a time. A small buffer keeps
// the latency down, as the device fills it from its own thread.
#define AUDIO_SAMPLES 500

// How much of a stream is decoded ahead, a power of two. The mixer must never
// wait for the decoder, and a seek must never discard audible audio. 0.37 s of
// stereo sits comfortably between the two.
#define RING_FLOATS (1 << 15)
