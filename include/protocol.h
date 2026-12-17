#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

#define MAX_PAYLOAD_SIZE 1400
#define BYTES_PER_PIXEL 4

#define DEFAULT_IP "127.0.0.1"
#define DEFAULT_PORT 9000
#define DEFAULT_WIDTH 640
#define DEFAULT_HEIGHT 360
#define DEFAULT_FPS 60

#define MAX_FRAME_WIDTH 1920
#define MAX_FRAME_HEIGHT 1080

#define MIN_COMPLETION_PCT 95.0

struct __attribute__((packed)) VideoPacketHeader{
  uint32_t frame_id;
  uint16_t chunk_id;
  uint16_t total_chunks;
  uint16_t payload_size;
  uint16_t width;
  uint16_t height;
};

struct __attribute__((packed)) VideoPacket{
  struct VideoPacketHeader header;
  uint8_t data[MAX_PAYLOAD_SIZE];
};

#endif