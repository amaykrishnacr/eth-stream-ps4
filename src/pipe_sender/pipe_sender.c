#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdint.h>
#include <unistd.h>
#include <stdlib.h>
#include "protocol.h"
#include "frame_source.h"
#include "sender_core.h"

struct PipeSourceCtx{
  uint8_t *buf;
  size_t frame_size;
};

static int pipe_get_frame(void *ctx, uint32_t frame_id, const uint8_t **out_frame){
    (void)frame_id;
    struct PipeSourceCtx *p = ctx;
    size_t n = fread(p -> buf, 1, p -> frame_size, stdin);
    if(n != p -> frame_size){
        return FRAME_ERR; //EOF or short read ends sender_core_run cleanly
    }
    *out_frame = p -> buf;
    return FRAME_OK;
}

static void pipe_destroy(void *ctx){
  struct PipeSourceCtx *p = ctx;
  free(p -> buf);
}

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

  size_t frame_size = (size_t)width * (size_t)height * BYTES_PER_PIXEL;
  struct PipeSourceCtx ctx = {
    .buf = malloc(frame_size),
    .frame_size = frame_size
  };
  if(!ctx.buf){
    perror("malloc");
    return 1;
  }

  struct FrameSource source = {
    .ctx = &ctx,
    .width = (uint16_t)width,
    .height = (uint16_t)height,
    .get_frame = pipe_get_frame,
    .release_frame = NULL,
    .destroy = pipe_destroy
  };
  
  struct SenderConfig cfg = {
    .dest_ip = dest_ip,
    .port = port,
    .target_fps = target_fps,
    .drop_pct = drop_pct
  };

  int rc = sender_core_run(&cfg, &source);
  if(source.destroy){
    source.destroy(source.ctx);
  }
  return (rc == 0) ? 0 : 1;
}