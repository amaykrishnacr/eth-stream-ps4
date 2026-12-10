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

  bool running = true;
  SDL_Event event;

  int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
  if(sockfd < 0){
    perror("socket");
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }

  struct timeval tv = { .tv_sec = 0, .tv_usec = 10000}; //10000 us = 10ms
  setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

  struct sockaddr_in addr = {0};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(9000);
  addr.sin_addr.s_addr = INADDR_ANY;

  if(bind(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0){
    perror("bind");
    close(sockfd);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  
  while(running){
    while(SDL_PollEvent(&event)){
      if(event.type == SDL_QUIT){
        running = false;
      }
    }
    struct VideoPacketHeader hdr;
    ssize_t bytes = recvfrom(sockfd, &hdr, sizeof(hdr), 0, NULL, NULL);
    if(bytes > 0){
      fprintf(stdout, "Received frame %u (%zd bytes)\n", hdr.frame_id, bytes);
    }
    else if(bytes < 0){
      if(errno != EAGAIN && errno != EWOULDBLOCK){
        perror("recvfrom");
      }
    }
  }

  SDL_DestroyWindow(window);
  SDL_Quit();
  close(sockfd);
  return 0;

}