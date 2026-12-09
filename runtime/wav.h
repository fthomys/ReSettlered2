#ifndef S2R_WAV_H
#define S2R_WAV_H

#include <stddef.h>

typedef struct Wav Wav;

Wav *wav_open(const char *path, int rate, int channels, int bits);
/* Only takes effect before the first sample was written. */
void wav_set_format(Wav *w, int rate, int channels, int bits);
void wav_write(Wav *w, const void *data, size_t n);
void wav_close(Wav *w);
/* With --wav PATH the music's own recording, PATH.music.wav, 16 bits;
 * NULL without --wav (sound.c) */
Wav *wav_open_music(int rate, int channels);

#endif
