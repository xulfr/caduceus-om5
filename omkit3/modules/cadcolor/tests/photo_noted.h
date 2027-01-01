/* The fixture (photo_fixture.h) with a UserComment as the camera writes it: its EXIF directory again at the end of the
 * segment with one entry more, the comment behind it, and the preview's place moved on */
#define NOTED_MAX (2 * sizeof(photo_file) + 512)
static u32 le_get(const u8 *b, u32 n) { u32 v = 0; while (n--) v = v << 8 | b[n]; return v; }
static void le_put(u8 *b, u32 v, u32 n) { for (; n--; v >>= 8) *b++ = (u8)v; }
static u32 photo_noted(u8 *to, const char *text, int mode)
{
    const u32 seg = photo_file[4] * 256u + photo_file[5], end = 4 + seg, tiff = 12, more = 2 + 36 + 4 + 126;
    u32 ifd = 0, at, n = (u32)strlen(text);
    u8 *p;

    memcpy(to, photo_file, end);
    memset(to + end, 0, more);
    memcpy(to + end + more, photo_file + end, sizeof(photo_file) - end);
    to[4] = (u8)((seg + more) >> 8);
    to[5] = (u8)(seg + more);
    for (at = tiff + 10; at < tiff + 34; at += 12)
        if (le_get(to + at, 2) == 0x8769) {
            ifd = le_get(to + at + 8, 4);
            le_put(to + at + 8, end - tiff, 4);
        }
    p = to + end;
    le_put(p, 3, 2);
    memcpy(p + 2, to + tiff + ifd + 2, 24);
    le_put(p + 26, 0x9286, 2);
    le_put(p + 28, 7, 2);
    le_put(p + 30, 125, 4);
    le_put(p + 34, end - tiff + 42, 4);
    p += 42;
    memcpy(p, "ASCII\0\0", 8);
    memset(p + 8, ' ', 117);
    memcpy(p + 8, text, n < 117 ? n : 117);
    for (at = tiff; at < end - 12; at += 2) {       /* the notes' entries: the preview's start; the mode */
        if (le_get(to + at, 4) == 0x40101 && le_get(to + at + 4, 4) == 1)
            le_put(to + at + 8, le_get(to + at + 8, 4) + more, 4);
        if (le_get(to + at, 4) == 0x30520 && mode)
            le_put(to + at + (le_get(to + at + 4, 4) <= 2 ? 8 : 0), (u32)mode, 2);
    }
    return (u32)sizeof(photo_file) + more;
}
/* The fixture with a thumbnail: behind its first directory one more, which names the preview's own JPEG, `pic` bytes, put there */
static __attribute__((unused)) u32 photo_thumbed(u8 *to, u32 pic)
{
    const u32 seg = photo_file[4] * 256u + photo_file[5], end = 4 + seg, tiff = 12, head = 2 + 2 * 12 + 4, more = (head + pic + 1) & ~1u;
    u32 at;
    u8 *p = to + end;

    memcpy(to, photo_file, end);
    memset(p, 0, more);
    memcpy(p + more, photo_file + end, sizeof(photo_file) - end);
    to[4] = (u8)((seg + more) >> 8);
    to[5] = (u8)(seg + more);
    at = tiff + 8;
    le_put(to + at + 2 + 12 * le_get(to + at, 2), end - tiff, 4);
    le_put(p, 2, 2);
    le_put(p + 2, 0x40201, 4); le_put(p + 6, 1, 4); le_put(p + 10, end - tiff + head, 4);
    le_put(p + 14, 0x40202, 4); le_put(p + 18, 1, 4); le_put(p + 22, pic, 4);
    memcpy(p + head, photo_file + sizeof(photo_file) - pic, pic);
    for (at = tiff; at < end - 12; at += 2)
        if (le_get(to + at, 4) == 0x40101 && le_get(to + at + 4, 4) == 1)
            le_put(to + at + 8, le_get(to + at + 8, 4) + more, 4);
    return (u32)sizeof(photo_file) + more;
}
