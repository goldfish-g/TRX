#pragma once

// How many samples the mixer makes at a time. A thread of its own makes them,
// just before the browser plays them. SDL rounds every step down to whole
// samples as it converts it to the rate of the device, and collects steps of
// less than 512. This one it takes as it is, and makes exactly 640 of it at
// 48000 Hz.
#define AUDIO_SAMPLES 588
