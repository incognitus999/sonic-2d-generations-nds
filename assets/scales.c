#include "level_config.h"
extern const unsigned short s0_pal[256], s0_spal[256]; extern const unsigned char s0_g0[], s0_g1[], s0_g2[], s0_g3[], s0_g4[];
extern const unsigned short s1_pal[256], s1_spal[256]; extern const unsigned char s1_g0[], s1_g1[], s1_g2[], s1_g3[], s1_g4[];
extern const unsigned short s2_pal[256], s2_spal[256]; extern const unsigned char s2_g0[], s2_g1[], s2_g2[], s2_g3[], s2_g4[];
const ScaleInfo scales[NUM_SCALES] = {
  { 4, 6000, 984, 750, 123, s0_pal, s0_spal, {{64,43,55,-22,-34,58,6,7,s0_g0},{16,16,16,-8,-8,8,2,2,s0_g1},{64,37,31,-18,-15,6,5,4,s0_g2},{32,24,28,-12,-12,2,3,4,s0_g3},{64,41,26,-27,-14,4,6,4,s0_g4}} },
  { 3, 4496, 736, 562, 92, s1_pal, s1_spal, {{64,32,41,-16,-26,58,4,6,s1_g0},{16,12,12,-6,-6,8,2,2,s1_g1},{32,28,23,-14,-11,6,4,3,s1_g2},{32,18,21,-9,-9,2,3,3,s1_g3},{64,41,26,-27,-14,4,6,4,s1_g4}} },
  { 2, 3000, 488, 375, 61, s2_pal, s2_spal, {{32,22,27,-11,-17,58,3,4,s2_g0},{16,8,8,-4,-4,8,1,1,s2_g1},{32,18,16,-9,-8,6,3,2,s2_g2},{16,11,14,-6,-6,2,2,2,s2_g3},{32,31,20,-21,-10,4,4,3,s2_g4}} },
};
const int seg_x0[NUM_SEGS] = {0,2900};
const int seg_x1[NUM_SEGS] = {3700,6000};
const int seg_swap[1] = {3300};
