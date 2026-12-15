#ifndef DL_H264_H
#define DL_H264_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef struct { const uint8_t *data; size_t size; unsigned type; } dl_nal;
typedef struct { unsigned width,height,coded_width,coded_height,profile,level,refs,chroma,bit_depth; bool progressive; } dl_sps;
bool dl_next_nal(const uint8_t *data,size_t len,size_t *cursor,dl_nal *out);
bool dl_parse_sps(const uint8_t *nal,size_t len,dl_sps *out);
#endif
