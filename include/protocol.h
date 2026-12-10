#pragma once
#include <stdint.h>

#define MAX_PAYLOAD_SIZE 1400

struct __attribute__((packed)) VideoPacketHeader {
  uint32_t frame_id;                                //Increments by one for each frame
  uint16_t chunk_id;                                //Slice index within the current frame
  uint16_t total_chunks;                            //Total UDP packets making up this frame
  uint16_t payload_size;                            //Valid pixel bytes in data[] (upto 1400)
};

struct __attribute__((packed)) VideoPacket {
  struct VideoPacketHeader header;
  uint8_t data[MAX_PAYLOAD_SIZE];
};