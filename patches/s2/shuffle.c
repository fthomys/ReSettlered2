/* The MIDI songs take turns in random order (P_MUSIC_SHUFFLE, GitHub
 * issue #22).
 *
 * The game starts song 1 with the main menu and repeats it for good; only
 * the player changes the song, in the music window. Audio CDs have a random
 * mode (0x41419c), the MIDI songs have none.
 *
 * A song repeats in two ways. Its notes hold a loop of their own (XMIDI
 * controller 116 after the intro, 117 before the end) with the count 0,
 * for ever, so the song never reaches its end. Songs 7 and 14 have no
 * closing 117: they do reach it, and AIL starts them again because the
 * game gives every sequence the loop count 0.
 *
 * AIL keeps up to four open loops of a song at sequence +0x84 and the
 * sequence's own count at +0x2c. The patch sets the first loop to the
 * rounds the player chose and the count to 1: the song then runs through
 * its loop that often, goes on to its end, and AIL reports it done (status
 * 2 at +4). Each jump back runs the 116 again, which opens the same loop
 * a second time, for ever and on top of the counted one; the patch closes
 * those again. A song that ended without closing its loop is started again
 * until it has had its rounds.
 * Then the game plays another, through FN_MIDI_SONG as the music window's
 * buttons do. Every song has its turn before one comes again. */
#include "features.h"
#include "host.h"
#include "patchlist.h"

#define SONGS       14      /* SNG_0001 to SNG_0014; the music window (0x44d399) has as many buttons */
#define SEQ_STATUS  4
#define SEQ_COUNT   0x2c    /* times to play the sequence, 0: for ever */
#define SEQ_LOOP    0x84    /* 4 dwords: rounds of an open loop of the song, 0: for ever, -1: not open */
#define SEQ_LOOPS   4
#define SEQ_DONE    2
#define NO_LOOP     0xffffffffu

static bool counting;       /* the playing song has counts from us */
static int song_counted;    /* which one */
static int ends;            /* how often it reached its end */
static uint8_t left[SONGS]; /* the songs that have not had their turn */
static int nleft;
static uint32_t seed;

static int next_song(int playing)
{
    /* a song the player chose by hand has had its turn */
    for (int i = 0; i < nleft; i++)
        if (left[i] == playing)
            left[i--] = left[--nleft];
    /* a new round starts without the last song, so it never follows itself */
    if (!nleft)
        for (int song = 1; song <= SONGS; song++)
            if (song != playing)
                left[nleft++] = (uint8_t)song;
    if (!seed)
        seed = (uint32_t)host_time_us() | 1;
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    int k = (int)(seed % (uint32_t)nleft);
    int song = left[k];
    left[k] = left[--nleft];
    return song;
}

static void play(int song)
{
    CPU saved = cpu;
    EAX = (uint32_t)song;
    MOD_CALL(FN_MIDI_SONG);
    cpu = saved;
}

void shuffle_frame(void)
{
    if (RW(MUSIC_MODE) != 1 || !RB(SONG_PLAYING))
        return;
    uint32_t seq = RD(SONG_SEQUENCE);
    if (!seq)
        return;
    int song = RW(SONG_NUMBER);
    int rounds = patch_get(P_SHUFFLE_ROUNDS);
    if (rounds < 1)
        rounds = 1;
    bool done = counting && RD(seq + SEQ_STATUS) == SEQ_DONE;
    if (!patch_on(P_MUSIC_SHUFFLE)) {
        /* switched off: the song repeats for ever again, and one that just
         * ended starts again instead of leaving silence */
        if (done) {
            play(song);
        } else if (counting) {
            WD(seq + SEQ_COUNT, 0);
            if (RD(seq + SEQ_LOOP) != NO_LOOP)
                WD(seq + SEQ_LOOP, 0);
        }
        counting = false;
    } else if (done) {
        counting = false;
        ends++;
        /* a song that closed its loop has had all its rounds; one that
         * left it open has no closing 117, and this was one round of it */
        if (RD(seq + SEQ_LOOP) == NO_LOOP || ends >= rounds)
            song = next_song(song);
        DEBUG("shuffle: song %d", song);
        play(song);
    } else {
        if (RD(seq + SEQ_COUNT) == 0) {
            /* 0 is how the game starts every song, so this one is new */
            WD(seq + SEQ_COUNT, 1);
            counting = true;
            if (song != song_counted)
                ends = 0;
            song_counted = song;
        }
        /* the loop opens after the intro, up to a minute into the song */
        if (counting && RD(seq + SEQ_LOOP) == 0)
            WD(seq + SEQ_LOOP, (uint32_t)rounds);
        /* the same loop, opened again by the jump back */
        for (int i = 1; counting && i < SEQ_LOOPS; i++)
            if (RD(seq + SEQ_LOOP + 4 * i) == 0)
                WD(seq + SEQ_LOOP + 4 * i, NO_LOOP);
    }
}

MOD("shuffle", NULL);
