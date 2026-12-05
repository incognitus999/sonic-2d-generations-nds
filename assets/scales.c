#include "level_config.h"
extern const unsigned short s0_pal[256], s0_map[], s0_spal[256]; extern const unsigned char s0_tiles[], s0_sframes[];
extern const unsigned short s1_pal[256], s1_map[], s1_spal[256]; extern const unsigned char s1_tiles[], s1_sframes[];
extern const unsigned short s2_pal[256], s2_map[], s2_spal[256]; extern const unsigned char s2_tiles[], s2_sframes[];
const ScaleInfo scales[NUM_SCALES] = {
  { 4, 4504, 1000, 563, 125, 1024, 0, 64, 41, 41, -22, -26, s0_pal, s0_tiles, s0_map, s0_spal, s0_sframes },
  { 3, 3376, 744, 422, 93, 1024, 0, 32, 31, 31, -16, -20, s1_pal, s1_tiles, s1_map, s1_spal, s1_sframes },
  { 2, 2248, 496, 281, 62, 797, 101, 32, 21, 20, -11, -13, s2_pal, s2_tiles, s2_map, s2_spal, s2_sframes },
};
