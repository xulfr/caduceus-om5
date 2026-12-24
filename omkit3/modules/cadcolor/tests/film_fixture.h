/* A preset file made here (no preset's data in the tests): docs/formats/isp.md's header and directory, one ISPB section
 * with all five parts - identity matrix, a square-root-like gamma, a straight tone ending at 1000, a Colour Profile's
 * sector windows with a chroma addition of 100 on a flat half weight */
#ifndef FILM_FIXTURE_H
#define FILM_FIXTURE_H
#define FILM_FILE_SIZE (64 + 16 + OMK_ISPB_SIZE)
static void ff16(u8 *p, int v) { p[0] = (u8)v; p[1] = (u8)((unsigned)v >> 8); }
static void ff32(u8 *p, u32 v) { ff16(p, (int)(v & 0xffff)); ff16(p + 2, (int)(v >> 16)); }
static void film_crc(u8 *f)
{
    static u8 head[80];
    ff32(f + 64 + 12, looks_crc32(f + 80, OMK_ISPB_SIZE));
    memcpy(head, f, 80);
    memset(head + 28, 0, 4);
    ff32(f + 28, looks_crc32(head, 80));
}
static void film_make(u8 *f, int chroma)
{
    static const short mid[12] = {155, 112, 62, 356, 292, 221, 134, 89, 24, 318, 265, 196};
    u8 *b = f + 80;
    memset(f, 0, FILM_FILE_SIZE);
    memcpy(f, "OISP", 4); ff16(f + 4, 1); memcpy(f + 8, "OM5M2", 5); ff16(f + 16, 1);
    ff32(f + 20, FILM_FILE_SIZE); ff32(f + 24, 64); memcpy(f + 32, "Test film", 9);
    memcpy(f + 64, "ISPB", 4); ff32(f + 68, 80); ff32(f + 72, OMK_ISPB_SIZE);
    ff16(b, 1); ff16(b + 2, 31); ff16(b + 4, 2);
    for (int i = 0; i < 3; i++) ff16(b + 8 + 8 * i, 128);
    ff16(b + 28, 133); ff16(b + 30, 168);
    for (int c = 0; c < 3; c++) for (int i = 0; i < 256; i++) ff16(b + 32 + 512 * c + 2 * i, 4095 - (255 - i) * (255 - i) * 4095 / 65025);
    for (int i = 0; i < 256; i++) ff16(b + 1568 + 2 * i, i * 1000 / 255);
    ff16(b + 2080, 0xfff);
    for (int r = 0; r < 12; r++) {
        u8 *e = b + 2088 + 24 * r;
        int w = 60 * 32768 / 360;
        ff16(e, (mid[r] * 32768 / 360 + 32768 - w / 2) % 32768); ff16(e + 2, w); ff16(e + 6, 1023); ff16(e + 10, 1023);
        ff16(e + 18, 0); ff16(e + 20, chroma); ff16(e + 22, 0);
        for (int p = 0; p < 7; p++) for (int n = 0; n < 16; n++) ff16(b + 2376 + 224 * r + 32 * p + 2 * n, 8192);
    }
    film_crc(f);
}
#endif
