/* Recipe mixing vectors (recipemix.h): the C test (test_recipemix.c) and the browser's (tools/profile-studio/mix.test.mjs,
 * which reads this file) both check them. One row per line, plain integers */
/* mix_value: a, b, w, lo, hi, expected */
static const int mix_value_vectors[][6] = {
    {0, 7, 50, -7, 7, 4},
    {0, -7, 50, -7, 7, -4},
    {-3, 3, 50, -7, 7, 0},
    {-5, 5, 33, -7, 7, -2},
    {2, -2, 25, -7, 7, 1},
    {1, 2, 50, -7, 7, 2},
    {-1, -2, 50, -7, 7, -2},
    {-2, 1, 50, -7, 7, 0},
    {5, 5, 73, -7, 7, 5},
    {0, 10, 0, 0, 10, 0},
    {0, 10, 100, 0, 10, 10},
    {-7, 7, 100, -7, 7, 7},
    {4, -6, 10, -7, 7, 3},
    {0, 1, 49, -7, 7, 0},
    {0, 1, 50, -7, 7, 1},
    {0, -1, 50, -7, 7, -1},
    {-5, 2, 60, -5, 2, -1},
};
/* mix_tint: colour A, strength A, colour B, strength B, w, expected colour, expected strength */
static const int mix_tint_vectors[][7] = {
    {11, 4, 1, 4, 50, 0, 4},
    {0, 6, 6, 6, 50, 3, 6},
    {6, 6, 0, 6, 50, 9, 6},
    {3, 5, 9, 0, 50, 3, 2},
    {3, 0, 9, 8, 25, 9, 2},
    {3, 0, 9, 0, 50, 3, 0},
    {2, 10, 10, 2, 50, 0, 6},
    {10, 3, 1, 9, 75, 0, 8},
    {0, 1, 11, 1, 50, 11, 1},
};
