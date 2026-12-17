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
#include <stdlib.h>
#include "protocol.h"

int main(int argc, char *argv[]){
  const char *dest_ip = DEFAULT_IP;
  int port = DEFAULT_PORT;
  int width = DEFAULT_WIDTH;
  int height = DEFAULT_HEIGHT;
  int target_fps = DEFAULT_FPS;
  int drop_pct = 0;

  int opt;
  while((opt = getopt(argc,argv,"i:p:w:h:f:d:")) != -1){
    switch(opt){
      case 'i' : dest_ip = optarg; break;
      case 'p' : port = atoi(optarg); break;
      case 'w' : width = atoi(optarg); break;
      case 'h' : height = atoi(optarg); break;
      case 'f' : target_fps = atoi(optarg); break;
      case 'd' : drop_pct = atoi(optarg); break;
      default:
      fprintf(stderr, "Usage: %s [-i ip] [-p port] [-w width] [-h height] [-f fps] [-d drop_pct]\n", argv[0]);
      return 1;
    }
  }

  if(width <= 0 || width > MAX_FRAME_WIDTH || height <= 0 || height > MAX_FRAME_HEIGHT || target_fps <= 0 || target_fps > 240 || port <= 0 || port > 65535 || drop_pct < 0 || drop_pct >= 100){
    fprintf(stderr, "Invalid arguments: max resolution %dx%d, FPS 1-240, port 1-65535, drop 0-99%%\n", MAX_FRAME_WIDTH, MAX_FRAME_HEIGHT);
    return 1;
  }

  int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  if(sockfd < 0){
    perror("socket");
    return 1;
  }

  struct sockaddr_in dest_addr = {0};
  dest_addr.sin_family = AF_INET;
  dest_addr.sin_port = htons((uint16_t)port);
  if(inet_pton(AF_INET, dest_ip, &dest_addr.sin_addr) <= 0){
    fprintf(stderr, "Invalid IP address: %s\n", dest_ip);
    close(sockfd);
    return 1;
  }

  uint32_t frame_id = 0;
  size_t frame_size = (size_t)width * (size_t)height * BYTES_PER_PIXEL;
  uint32_t *pixels = malloc(frame_size);
  if(!pixels){
    perror("malloc");
    close(sockfd);
    return 1;
  }
  uint16_t total_chunks = (uint16_t)((frame_size + MAX_PAYLOAD_SIZE - 1) / MAX_PAYLOAD_SIZE);
  uint8_t *raw_bytes = (uint8_t *)pixels;

  srand((unsigned int)time(NULL));

  long target_ns = 1000000000L / target_fps;
  uint16_t pace_batch = total_chunks / 16;
  if(pace_batch < 32){
    pace_batch = 32;
  }
  uint16_t num_pauses = total_chunks / pace_batch;
  long pace_ns = (num_pauses > 0) ? (((target_ns / 100L) * 30L) / num_pauses) : 0;
  if(pace_ns > 150000L){
    pace_ns = 150000L;
  }

  while(true){
    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);

    for(int y = 0; y < height; y++){
      for(int x = 0; x < width; x++){
        uint8_t r = (uint8_t)(x + frame_id * 4);
        uint8_t g = (uint8_t)(y + frame_id * 2);
        uint8_t b = 128;
        pixels[y * width + x] = (0xFFu << 24) | (r << 16) | (g << 8) | b;
      }
    }
    
    for(uint16_t chunk = 0; chunk < total_chunks; chunk++){
      size_t offset = (size_t)chunk * MAX_PAYLOAD_SIZE;
      uint16_t payload_size = (frame_size - offset > MAX_PAYLOAD_SIZE) ? MAX_PAYLOAD_SIZE : (uint16_t)(frame_size - offset);

      struct VideoPacket pkt;
      pkt.header.frame_id = frame_id;
      pkt.header.chunk_id = chunk;
      pkt.header.total_chunks = total_chunks;
      pkt.header.payload_size = payload_size;
      pkt.header.width = (uint16_t)width;
      pkt.header.height = (uint16_t)height;

      memcpy(pkt.data, raw_bytes + offset, payload_size);
      
      if(drop_pct == 0 || (rand() % 100) >= drop_pct){
        sendto(sockfd, &pkt, sizeof(pkt.header) + payload_size, 0, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
      }

      if(pace_ns > 0 && (chunk + 1) % pace_batch == 0){
        struct timespec pace = {.tv_sec = 0, .tv_nsec = pace_ns};
        nanosleep(&pace, NULL);
      }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    long elapsed_ns = (end.tv_sec - start.tv_sec) * 1000000000L + (end.tv_nsec - start.tv_nsec);
    if(elapsed_ns < target_ns){
      long rem_ns = target_ns - elapsed_ns;
      struct timespec req = { .tv_sec = rem_ns / 1000000000L, .tv_nsec = rem_ns % 1000000000L};
      nanosleep(&req, NULL);
    }

    frame_id++;
  }
  
  free(pixels);
  close(sockfd);
  return 0;
}