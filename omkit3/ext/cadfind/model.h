/* The detectors on the card: OMKIT\CADFIND\NAME.BIN with NAME.DSP (tools/nn/package.py), one a kind of subject. A new kind
 * needs no new code: its file's name is its name on the screen, but for the ones below. Host-tested (tests/test_find.c) */
#ifndef MODEL_H
#define MODEL_H

#include "cadfind.h"

#define MODELS 8u
#define TRIAL_LINE 17u
#define TRIAL_BYTES ((MODELS + 2u) * TRIAL_LINE)

typedef struct {
    char file[9];                           /* without its extension */
    char label[CADFIND_NAME];
} model_name;

static inline int model_same(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

/* "BIRD.BIN" to the file's name and the label. 0; -1 not a detector's name */
static inline int model_label(const char *bin, model_name *m)
{
    static const char known[][2][CADFIND_NAME] = {
        {"BIRD", "Birds"}, {"ANIMAL", "Animals"}, {"CAR", "Cars"}, {"MOTOR", "Motorsports"}, {"PLANE", "Aircraft"},
        {"TRAIN", "Trains"}, {"PERSON", "People"},
    };
    u32 i, k;

    for (i = 0; bin[i] && bin[i] != '.' && i < 8; i++)
        m->file[i] = bin[i];
    m->file[i] = 0;
    if (!i || bin[i] != '.')
        return -1;
    for (k = 0; k < sizeof(known) / sizeof(known[0]); k++) {
        if (model_same(m->file, known[k][0])) {
            for (i = 0; i < CADFIND_NAME; i++)
                m->label[i] = known[k][1][i];
            return 0;
        }
    }
    for (i = 0; m->file[i]; i++)            /* DOG: Dog */
        m->label[i] = (char)(i && m->file[i] >= 'A' && m->file[i] <= 'Z' ? m->file[i] + 32 : m->file[i]);
    m->label[i] = 0;
    return 0;
}

/* The choice of a file's name among them: 1..n, 0 none */
static inline u32 model_find(const model_name *m, u32 n, const char *file)
{
    u32 i;

    for (i = 0; i < n; i++)
        if (model_same(m[i].file, file))
            return i + 1;
    return 0;
}

/* TRIAL.TXT: "passed" and a crc for each detector that has worked on this camera, and while one is tried "trying" with its crc
 * and "number" with the trial's. A line is 17 bytes: a word of six letters, a space, eight digits, CR LF */
typedef struct {
    u32 passed[MODELS], n;
    u32 trying, crc, number;
} model_trial;


static inline void trial_line(char *out, const char *word, u32 crc)
{
    static const char hex[] = "0123456789abcdef";
    u32 i;

    for (i = 0; i < 6; i++)
        out[i] = word[i];
    out[6] = ' ';
    for (i = 0; i < 8; i++)
        out[7 + i] = hex[crc >> (28 - 4 * i) & 15];
    out[15] = '\r', out[16] = '\n';
}

/* 1 - the line has this word; its crc then (0: not wanted) */
static inline int trial_is(const char *line, const char *word, u32 *crc)
{
    u32 i, v = 0;

    for (i = 0; i < 6; i++)
        if (line[i] != word[i])
            return 0;
    for (i = 7; i < 15; i++) {
        char c = line[i];

        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
            return 0;
        v = v << 4 | (u32)(c <= '9' ? c - '0' : c - 'a' + 10);
    }
    if (crc)
        *crc = v;
    return 1;
}

static inline int trial_passed(const model_trial *t, u32 crc)
{
    u32 i;

    for (i = 0; i < t->n; i++)
        if (t->passed[i] == crc)
            return 1;
    return 0;
}

/* The oldest goes when there are too many: detectors no longer on the card */
static inline void trial_pass(model_trial *t, u32 crc, int good)
{
    u32 i, k = 0, skip = good && !trial_passed(t, crc) && t->n == MODELS;

    for (i = skip; i < t->n; i++)
        if (t->passed[i] != crc)
            t->passed[k++] = t->passed[i];
    if (good)
        t->passed[k++] = crc;
    t->n = k;
}

/* out: TRIAL_BYTES. Its length */
static inline u32 trial_text(const model_trial *t, char *out)
{
    u32 i;

    for (i = 0; i < t->n; i++)
        trial_line(out + i * TRIAL_LINE, "passed", t->passed[i]);
    if (t->trying) {
        trial_line(out + i++ * TRIAL_LINE, "trying", t->crc);
        trial_line(out + i++ * TRIAL_LINE, "number", t->number);
    }
    return i * TRIAL_LINE;
}

static inline void trial_parse(model_trial *t, const char *text, u32 bytes)
{
    u32 crc;

    t->n = t->trying = t->crc = t->number = 0;
    for (; bytes >= TRIAL_LINE; text += TRIAL_LINE, bytes -= TRIAL_LINE)
        if (trial_is(text, "passed", &crc))
            trial_pass(t, crc, 1);
        else if (trial_is(text, "trying", &t->crc))
            t->trying = 1;
        else
            trial_is(text, "number", &t->number);
}

/* At a switch-off: the number of the trial that it ends, for the store; 0 none. stop: the detector failed in this run. One that
 * never worked on this camera then stays off at the next start; one that did is tried again, the engine's tests first */
static inline u32 trial_ended(const model_trial *t, u32 stop, u32 worked)
{
    return t->trying && (!stop || worked) ? t->number : 0;
}

/* At the next start: 1 - no switch-off ended the trial, so the camera went down in it (or a detector that never worked failed) */
static inline int trial_went_down(const model_trial *t, u32 ended)
{
    return t->trying && !(t->number && t->number == ended);
}

/* The CRC-32 of a file's blob (zlib's), four bits at a time: the memory is past the cache, read by words */
static inline u32 model_crc(const volatile u32 *p, u32 words)
{
    static const u32 half[16] = {
        0x00000000, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158, 0x5005713c,
        0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c,
    };
    u32 c = ~0u, k;

    while (words--) {
        c ^= *p++;
        for (k = 0; k < 8; k++)
            c = c >> 4 ^ half[c & 15];
    }
    return ~c;
}

#endif
