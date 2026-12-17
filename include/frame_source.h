#ifndef FRAME_SOURCE_H
#define FRAME_SOURCE_H
#include <stdint.h>
enum FrameStatus{
    FRAME_ERR = -1,
    FRAME_SKIP = 0,
    FRAME_OK = 1
};

struct FrameSource{
    void *ctx;
    uint16_t width;
    uint16_t height;
    int(*get_frame)(void *ctx, uint32_t frame_id, const uint8_t **out_frame);
    void(*release_frame)(void *ctx);
    void(*destroy)(void *ctx);
};
#endif
