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
/* mix_effect: strength, radius, threshold of A; of B; w; expected strength, radius, threshold */
static const int mix_effect_vectors[][10] = {
    {4, 1, 0, 0, 0, 0, 30, 3, 1, 0},
    {4, 1, 0, 0, 0, 0, 50, 2, 1, 0},
    {4, 1, 0, 0, 0, 0, 51, 0, 1, 0},
    {1, 2, 2, 0, -2, 0, 49, 1, 2, 2},
    {0, -2, 1, 5, 2, -1, 60, 3, 2, -1},
    {0, -2, 1, 5, 2, -1, 40, 0, 2, -1},
    {2, -2, 2, 4, 2, -2, 50, 3, 0, 0},
    {0, -2, 2, 0, 2, -2, 50, 0, 0, 0},
    {5, 0, 0, 5, 0, 0, 77, 5, 0, 0},
    {3, 1, -1, 1, -1, 1, 25, 2, 0, 0},
};
/* mix_wb: mode A, Kelvin of A (K), mode B, Kelvin of B, w; expected mode, Kelvin (modes: 0 camera's, 1 Auto,
 * 2 Daylight, 3 Shade, 4 Cloudy, 5 Kelvin) */
static const int mix_wb_vectors[][7] = {
    {0, 5400, 3, 5400, 40, 0, 5400},
    {0, 5400, 3, 5400, 60, 3, 5400},
    {1, 5400, 2, 5400, 50, 1, 5400},
    {2, 5400, 3, 5400, 50, 5, 6400},
    {2, 5400, 2, 4000, 90, 2, 4000},
    {5, 3000, 5, 9000, 50, 5, 6000},
    {5, 2000, 4, 5400, 25, 5, 3000},
    {5, 14000, 5, 2000, 10, 5, 13000},
    {5, 3000, 5, 9000, 0, 5, 3000},
    {2, 5400, 3, 5400, 100, 3, 5400},
};
