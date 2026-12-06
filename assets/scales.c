#include "level_config.h"
extern const unsigned short s0_pal[256], s0_map[], s0_spal[256]; extern const unsigned char s0_tiles[], s0_g0[], s0_g1[], s0_g2[], s0_g3[];
extern const unsigned short s1_pal[256], s1_map[], s1_spal[256]; extern const unsigned char s1_tiles[], s1_g0[], s1_g1[], s1_g2[], s1_g3[];
extern const unsigned short s2_pal[256], s2_map[], s2_spal[256]; extern const unsigned char s2_tiles[], s2_g0[], s2_g1[], s2_g2[], s2_g3[];
const ScaleInfo scales[NUM_SCALES] = {
  { 4, 6000, 984, 750, 123, 1024, 149, s0_pal, s0_tiles, s0_map, s0_spal, {{64,41,41,-22,-26,35,s0_g0},{16,16,16,-8,-8,8,s0_g1},{64,37,31,-18,-15,6,s0_g2},{32,24,28,-12,-12,2,s0_g3}} },
  { 3, 4496, 736, 562, 92, 1024, 181, s1_pal, s1_tiles, s1_map, s1_spal, {{32,31,31,-16,-20,35,s1_g0},{16,12,12,-6,-6,8,s1_g1},{32,28,23,-14,-11,6,s1_g2},{32,18,21,-9,-9,2,s1_g3}} },
  { 2, 3000, 488, 375, 61, 1024, 153, s2_pal, s2_tiles, s2_map, s2_spal, {{32,21,20,-11,-13,35,s2_g0},{16,8,8,-4,-4,8,s2_g1},{32,18,16,-9,-8,6,s2_g2},{16,11,14,-6,-6,2,s2_g3}} },
};
