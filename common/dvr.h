#ifndef DL_DVR_H
#define DL_DVR_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define DL_DVR_PORT 9911
#define DL_DVR_CAP 0x54000u
typedef struct { uint32_t length; uint64_t usec; uint8_t kind; } dl_dvr_header;
int dl_dvr_negotiate(int fd); /* returns 2 or 3, -1 on failure */
bool dl_dvr_parse_header(const uint8_t h[18],dl_dvr_header *out);
int dl_dvr_read(int fd,dl_dvr_header *out,uint8_t *data,size_t capacity);
#endif
