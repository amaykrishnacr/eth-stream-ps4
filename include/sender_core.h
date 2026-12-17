#ifndef SENDER_CORE_H
#define SENDER_CORE_H
#include "frame_source.h"

struct SenderConfig{
    const char *dest_ip;
    int port;
    int target_fps;
    int drop_pct;
};

//Runs capture packetize send loop until source returns FRAME_ERR
//Returns 0 on clean stream end, or -1 on setup/argument failure
int sender_core_run(const struct SenderConfig *cfg, struct FrameSource *source);

#endif