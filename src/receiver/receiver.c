#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdbool.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include "protocol.h"



int main(){
  if(SDL_Init(SDL_INIT_VIDEO) < 0){
    fprintf(stderr,"SDL Error: %s\n",SDL_GetError());
    return 1;
  }
  SDL_Window *window = SDL_CreateWindow(
    "eth-stream Receiver",
    SDL_WINDOWPOS_CENTERED,
    SDL_WINDOWPOS_CENTERED,
    640,
    360,
    SDL_WINDOW_SHOWN
  );

  if(!window){
    fprintf(stderr,"SDL Error: %s\n",SDL_GetError());
    SDL_Quit();
    return 1;
  }

  SDL_Renderer  *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
  SDL_Texture *texture = SDL_CreateTexture(
    renderer,
    SDL_PIXELFORMAT_ARGB8888,
    SDL_TEXTUREACCESS_STREAMING,
    FRAME_WIDTH,
    FRAME_HEIGHT
  );

  if(!renderer || !texture){
    fprintf(stderr, "SDL Error: %s\n", SDL_GetError());
    if(texture) SDL_DestroyTexture(texture);
    if(renderer) SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  if(sockfd < 0){
    perror("socket");
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  struct timeval tv = { .tv_sec = 0, .tv_usec = 2000}; //2000 us = 2ms
  setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

  int rcvbuf_size = 4 * 1024 * 1024; // 4MB
  setsockopt(sockfd, SOL_SOCKET, SO_RCVBUF, &rcvbuf_size, sizeof(rcvbuf_size));

  struct sockaddr_in addr = {0};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(9000);
  addr.sin_addr.s_addr = INADDR_ANY;

  if(bind(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0){
    perror("bind");
    close(sockfd);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  bool running = true;
  SDL_Event event;  
  uint8_t frame_buffer[FRAME_SIZE] = {0};

  bool has_frame = false;
  uint32_t current_frame_id = 0;
  uint16_t chunks_received = 0;

  Uint32 last_stat_time = SDL_GetTicks();
  uint32_t frames_rendered = 0;
  uint64_t bytes_received = 0;
  uint64_t packets_received = 0;
  uint64_t packets_dropped = 0;

  while(running){
    while(SDL_PollEvent(&event)){
      if(event.type == SDL_QUIT){
        running = false;
      }
    }

    while(running){
      struct VideoPacket pkt;
      ssize_t bytes = recvfrom(sockfd, &pkt, sizeof(pkt), 0, NULL, NULL);

      if(bytes > 0){
        bytes_received += (uint64_t)bytes;
        packets_received++;

        uint32_t pkt_frame = pkt.header.frame_id;
        uint16_t total_chunks = pkt.header.total_chunks;

        //Detect a new frame or a sender restart (where frame_id resets back to 0)
        bool is_sender_restart = has_frame && (current_frame_id > pkt_frame) && (current_frame_id - pkt_frame > 60);
        if(!has_frame || pkt_frame > current_frame_id || is_sender_restart){
          if(has_frame && chunks_received < total_chunks){
            packets_dropped += (uint64_t)(total_chunks - chunks_received);
          }
          current_frame_id = pkt_frame;
          chunks_received = 0;
          has_frame = true;
        }

        //copy chunk if it belongs to the frame we are currently building
        if(pkt_frame == current_frame_id) {
          size_t offset = (size_t)pkt.header.chunk_id * MAX_PAYLOAD_SIZE;
          if(pkt.header.payload_size <= MAX_PAYLOAD_SIZE && offset + pkt.header.payload_size <= FRAME_SIZE){
            memcpy(frame_buffer + offset, pkt.data, pkt.header.payload_size);
            chunks_received++;
          }

          //render the completed frame, then break out so SDL_PollEvent stays responsive
          if(chunks_received == total_chunks){
            SDL_UpdateTexture(texture, NULL, frame_buffer, FRAME_WIDTH * BYTES_PER_PIXEL);
            SDL_RenderCopy(renderer, texture, NULL, NULL);
            SDL_RenderPresent(renderer);
            frames_rendered++;
            has_frame = false;
            break;
          }
        }
      }
      else{
        if(bytes < 0 && errno != EAGAIN && errno != EWOULDBLOCK){
          perror("recvfrom");
        }
        break;
      }
    }

    Uint32 now = SDL_GetTicks();
    if(now - last_stat_time >= 1000){
      double elapsed_sec = (now - last_stat_time) / 1000.0;
      double fps = frames_rendered / elapsed_sec;
      double mbps = (bytes_received * 8.0) / (elapsed_sec * 1000000.0);

      uint64_t total_expected = packets_received + packets_dropped;
      double loss_pct = (total_expected > 0) ? (100.0 * packets_dropped / total_expected) : 0.0;

      char title[128];
      snprintf(title, sizeof(title),"eth-stream Receiver | %.1f FPS | %.1f Mbps | Loss: %.2f%%",fps,mbps,loss_pct);
      SDL_SetWindowTitle(window,title);

      frames_rendered = 0;
      bytes_received = 0;
      packets_received = 0;
      packets_dropped = 0;
      last_stat_time = now;
    }
  }
  SDL_DestroyTexture(texture);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  close(sockfd);
  return 0;

}