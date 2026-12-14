#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <time.h>
#include "protocol.h"

int main(){
  int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  if(sockfd < 0){
    perror("socket");
    return 1;
  }

  struct sockaddr_in dest_addr;
  memset(&dest_addr, 0, sizeof(dest_addr)); //wipes every byte to zero

  dest_addr.sin_family = AF_INET;
  dest_addr.sin_port = htons(9000);
  inet_pton(AF_INET, "127.0.0.1", &dest_addr.sin_addr);

  uint32_t frame_id = 0;

  uint32_t pixels[FRAME_WIDTH * FRAME_HEIGHT];
  uint16_t total_chunks = (FRAME_SIZE + MAX_PAYLOAD_SIZE - 1) / MAX_PAYLOAD_SIZE;
  uint8_t *raw_bytes = (uint8_t *)pixels;

  while(true){
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for(int y = 0; y < FRAME_HEIGHT; y++){
      for(int x = 0; x < FRAME_WIDTH; x++){
        uint8_t r = (uint8_t)(x + frame_id * 4);
        uint8_t g = (uint8_t)(y + frame_id * 2);
        uint8_t b = 128;
        pixels[y * FRAME_WIDTH + x] = (0xFFu << 24) | (r << 16) | (g << 8) | b;
      }
    }
    
    for(uint16_t chunk = 0; chunk < total_chunks; chunk++){
      size_t offset = (size_t)chunk * MAX_PAYLOAD_SIZE;
      uint16_t payload_size = (FRAME_SIZE - offset > MAX_PAYLOAD_SIZE) ? MAX_PAYLOAD_SIZE : (uint16_t)(FRAME_SIZE - offset);

      struct VideoPacket pkt;
      pkt.header.frame_id = frame_id;
      pkt.header.chunk_id = chunk;
      pkt.header.total_chunks = total_chunks;
      pkt.header.payload_size = payload_size;
      memcpy(pkt.data, raw_bytes + offset, payload_size);

      sendto(sockfd, &pkt, sizeof(pkt.header) + payload_size, 0, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
      
      if((chunk + 1) % 32 == 0){
        struct timespec pace = { .tv_sec = 0, .tv_nsec = 300000L};
        nanosleep(&pace, NULL);
      }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    long elapsed_ns = (end.tv_sec - start.tv_sec) * 1000000000L + (end.tv_nsec - start.tv_nsec);
    long target_ns = 1000000000L / 60;
    if(elapsed_ns < target_ns){
      struct timespec req = { .tv_sec = 0, .tv_nsec = target_ns - elapsed_ns };
      nanosleep(&req, NULL);
    }

    frame_id++;
  }
  
  close(sockfd);
  return 0;
}