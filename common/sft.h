#ifndef DL_SFT_H
#define DL_SFT_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
/* Switch Frame Tap's SFTR v2 wire format, independently implemented.
 * Reference: TomasUribe/switch-frame-tap, android-tv/.../SftProtocol.java. */
#define DL_SFT_PORT 9950
#define DL_SFT_HEADER 32
#define DL_SFT_CAP (2u*1024u*1024u)
#define DL_SFT_VIDEO 2u
#define DL_SFT_KEY 4u
#define DL_SFT_AUDIO 8u
#define DL_SFT_STATUS 16u
#define DL_SFT_CROP 32u
#define DL_SFT_MID 64u
#define DL_SFT_INPUT 128u
#define DL_SFT_REPORT 256u
typedef struct {
    uint16_t flags;
    uint32_t width,height,age_us,length,sequence;
} dl_sft_packet;
bool dl_sft_parse(const uint8_t h[DL_SFT_HEADER],dl_sft_packet *out);
int dl_sft_read(int fd,dl_sft_packet *out,uint8_t *data,size_t capacity);
int dl_sft_keyframe(int fd);
void dl_sft_pad(uint8_t data[32],bool active,uint64_t buttons,int32_t lx,int32_t ly,int32_t rx,int32_t ry);
#endif
