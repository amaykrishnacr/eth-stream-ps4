#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdbool.h>

#define TARGET_FPS 60
#define FRAME_DELAY_MS (1000 / TARGET_FPS)


int main(int argc, char* argv[]){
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

  while(running){
    while(SDL_PollEvent(&event)){
      if(event.type == SDL_QUIT){
        running = false;
      }
    }
    SDL_Delay(FRAME_DELAY_MS);
  }

  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;

}