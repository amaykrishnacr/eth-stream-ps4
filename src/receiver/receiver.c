#define _POSIX_C_SOURCE 200809L
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdbool.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <stdlib.h>
#include "protocol.h"


static void render_frame(SDL_Renderer *renderer, SDL_Texture *texture, const uint8_t *buffer, uint16_t width, uint32_t *frames_rendered){
  SDL_UpdateTexture(texture, NULL, buffer, width * BYTES_PER_PIXEL);
  SDL_RenderCopy(renderer, texture, NULL, NULL);
  SDL_RenderPresent(renderer);
  (*frames_rendered)++;
}

int main(int argc, char *argv[]){
  int port = DEFAULT_PORT;
  int opt;
  while((opt = getopt(argc, argv, "p:")) != -1){
    switch(opt){
      case 'p' : port = atoi(optarg); break;
      default:
      fprintf(stderr, "Usage: %s [-p port]\n", argv[0]);
      return 1;
    }
  }
  if(port <= 0 || port > 65535){
    fprintf(stderr, "Invalid port: must be 1-65535\n");
    return 1;
  }

  if(SDL_Init(SDL_INIT_VIDEO) < 0){
    fprintf(stderr,"SDL Error: %s\n",SDL_GetError());
    return 1;
  }
  SDL_Window *window = SDL_CreateWindow(
    "eth-stream Receiver",
    SDL_WINDOWPOS_CENTERED,
    SDL_WINDOWPOS_CENTERED,
    DEFAULT_WIDTH,
    DEFAULT_HEIGHT,
    SDL_WINDOW_SHOWN
  );

  if(!window){
    fprintf(stderr,"SDL Error: %s\n",SDL_GetError());
    SDL_Quit();
    return 1;
  }

  SDL_Renderer  *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
  if(!renderer){
    perror(SDL_GetError());
    return 1;
  }
  SDL_Texture *texture = SDL_CreateTexture(
    renderer,
    SDL_PIXELFORMAT_ARGB8888,
    SDL_TEXTUREACCESS_STREAMING,
    DEFAULT_WIDTH,
    DEFAULT_HEIGHT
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
  addr.sin_port = htons((uint16_t)port);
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
  
  uint16_t active_width = DEFAULT_WIDTH;
  uint16_t active_height = DEFAULT_HEIGHT;
  size_t active_frame_size = (size_t)active_width * active_height * BYTES_PER_PIXEL;
  uint8_t *frame_buffer = calloc(1, active_frame_size);
  if(!frame_buffer){
    perror("calloc");
    close(sockfd);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  bool tracking_frame = false;
  bool frame_rendered = false;
  uint32_t current_frame_id = 0;
  uint16_t current_total_chunks = 0;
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
        if((size_t)bytes < sizeof(pkt.header)){
          continue;
        }
        uint16_t pkt_w = pkt.header.width;
        uint16_t pkt_h = pkt.header.height;
        uint16_t total_chunks = pkt.header.total_chunks;
        if(pkt_w == 0 || pkt_w > MAX_FRAME_WIDTH || pkt_h == 0 || pkt_h > MAX_FRAME_HEIGHT || total_chunks == 0 || pkt.header.payload_size > MAX_PAYLOAD_SIZE || sizeof(pkt.header) + pkt.header.payload_size > (size_t)bytes){
          continue;
        }
        bytes_received += (uint64_t)bytes;
        packets_received++;

        if(pkt_w != active_width || pkt_h != active_height){
          size_t new_size = (size_t)pkt_w * pkt_h * BYTES_PER_PIXEL;
          uint8_t *new_buf = calloc(1, new_size);
          SDL_Texture *new_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, pkt_w, pkt_h);
          if(new_buf && new_tex){
            free(frame_buffer);
            SDL_DestroyTexture(texture);
            frame_buffer = new_buf;
            texture = new_tex;
            active_width = pkt_w;
            active_height = pkt_h;
            active_frame_size = new_size;
            SDL_SetWindowSize(window, active_width, active_height);
            tracking_frame = false;
            frame_rendered = false;
            current_total_chunks = 0;
          }
          else{
            free(new_buf);
            if(new_tex) SDL_DestroyTexture(new_tex);
            continue;
          }
        }

        uint32_t pkt_frame = pkt.header.frame_id;
        bool should_break = false;

        //Detect a new frame or a sender restart (where frame_id resets back to 0)
        bool is_sender_restart = tracking_frame && (current_frame_id > pkt_frame) && (current_frame_id - pkt_frame > 5);
        if(!tracking_frame || pkt_frame > current_frame_id || is_sender_restart){
          if(tracking_frame && current_total_chunks > 0){
            if(chunks_received < current_total_chunks){
              packets_dropped += (uint64_t)(current_total_chunks - chunks_received);
            }
            if(!is_sender_restart && pkt_frame > current_frame_id + 1){
              packets_dropped += (uint64_t)(pkt_frame - current_frame_id - 1) * current_total_chunks;
            }
            double completion = (100.0 * chunks_received) / current_total_chunks;
            if(!frame_rendered && completion >= MIN_COMPLETION_PCT){
              render_frame(renderer, texture, frame_buffer, active_width, &frames_rendered);
            }
            if(!frame_rendered){
              should_break = true;
            }
          }
          current_frame_id = pkt_frame;
          current_total_chunks = total_chunks;
          chunks_received = 0;
          tracking_frame = true;
          frame_rendered = false;
        }

        //copy chunk into frame buffer if it belongs to the frame we are currently building
        if(pkt_frame == current_frame_id) {
          size_t offset = (size_t)pkt.header.chunk_id * MAX_PAYLOAD_SIZE;
          if(pkt.header.payload_size <= MAX_PAYLOAD_SIZE && offset + pkt.header.payload_size <= active_frame_size){
            memcpy(frame_buffer + offset, pkt.data, pkt.header.payload_size);
            chunks_received++;
          }

          //render immediately once 100% of chunks arrive
          if(!frame_rendered && chunks_received == current_total_chunks){
            render_frame(renderer, texture, frame_buffer, active_width, &frames_rendered);
            frame_rendered = true;
            should_break = true;
          }
        }
        if(should_break){
          break;
        }
      }
      else{
        if(bytes < 0 && errno != EAGAIN && errno != EWOULDBLOCK){
          perror("recvfrom");
        }

        //Flush an almost complete frame if the socket goes idle (For example, last packet dropped)
        if(tracking_frame && !frame_rendered && current_total_chunks > 0){
          double completion = (100.0 * chunks_received) / current_total_chunks;
          if(completion >= MIN_COMPLETION_PCT){
            render_frame(renderer, texture, frame_buffer, active_width, &frames_rendered);
            frame_rendered = true;
          }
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
      snprintf(title, sizeof(title),"eth-stream Receiver(%ux%u) | %.1f FPS | %.1f Mbps | Loss: %.2f%%",active_width,active_height,fps,mbps,loss_pct);
      SDL_SetWindowTitle(window,title);

      frames_rendered = 0;
      bytes_received = 0;
      packets_received = 0;
      packets_dropped = 0;
      last_stat_time = now;
    }
  }
  free(frame_buffer);
  SDL_DestroyTexture(texture);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  close(sockfd);
  return 0;

}