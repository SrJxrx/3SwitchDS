#ifndef DL_PAD_H
#define DL_PAD_H
#include <stdint.h>
/* Rescale after a dead zone rather than jumping straight to 16% output.
 * Separate thresholds: C-stick is more prone to small pressure offsets. */
static inline int32_t dl_axis(int value, int dead) {
    if(value > 150) value=150;
    if(value < -150) value=-150;
    if(value >= -dead && value <= dead) return 0;
    int sign=value<0?-1:1;
    int mag=value*sign;
    return sign*((mag-dead)*32767/(150-dead));
}
#endif
