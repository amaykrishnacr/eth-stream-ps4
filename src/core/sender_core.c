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
#include "sender_core.h"

static void send_frame(int sockfd, const struct sockaddr_in *dest_addr, const uint8_t *raw_bytes, size_t frame_size, uint16_t total_chunks, uint32_t frame_id, uint16_t width, uint16_t height, int drop_pct, uint16_t pace_batch, long pace_ns){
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
            sendto(sockfd, &pkt, sizeof(pkt.header) + payload_size, 0, (const struct sockaddr *)dest_addr, sizeof(*dest_addr));
        }

        if(pace_ns > 0 && (chunk + 1) % pace_batch == 0){
            struct timespec pace = {.tv_sec = 0, .tv_nsec = pace_ns};
            nanosleep(&pace, NULL);
        }
    }
}

int sender_core_run(const struct SenderConfig *cfg, struct FrameSource *source){
    if(!cfg || !source || !source -> get_frame || !cfg -> dest_ip){
        return -1;
    }
    if(source -> width == 0 || source -> width > MAX_FRAME_WIDTH || source -> height == 0 || source -> height > MAX_FRAME_HEIGHT || cfg -> target_fps <= 0 || cfg -> target_fps > 240 || cfg -> port <= 0 || cfg -> port > 65535 || cfg -> drop_pct < 0 || cfg -> drop_pct >= 100){
        fprintf(stderr, "Invalid arguments: max resolution %dx%d, FPS 1-240, port 1-65535, drop 0-99%%\n", MAX_FRAME_WIDTH, MAX_FRAME_HEIGHT);
        return -1;
    }

    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if(sockfd < 0){
        perror("socket");
        return -1;
    }

    struct sockaddr_in dest_addr = {0};
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons((uint16_t)cfg -> port);
    if(inet_pton(AF_INET, cfg -> dest_ip, &dest_addr.sin_addr) <= 0){
        fprintf(stderr, "Invalid IP address: %s\n", cfg -> dest_ip);
        close(sockfd);
        return -1;
    }

    uint32_t frame_id = 0;
    size_t frame_size = (size_t)source -> width * (size_t)source -> height * BYTES_PER_PIXEL;
    uint16_t total_chunks = (uint16_t)((frame_size + MAX_PAYLOAD_SIZE - 1) / MAX_PAYLOAD_SIZE);

    srand((unsigned int)time(NULL));
    long target_ns = 1000000000L / cfg -> target_fps;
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

        const uint8_t *raw_bytes = NULL;
        int status = source -> get_frame(source -> ctx, frame_id, &raw_bytes);
        if(status == FRAME_ERR){
            break;
        }
        if(status == FRAME_OK && raw_bytes != NULL){
            send_frame(sockfd, &dest_addr, raw_bytes, frame_size, total_chunks, frame_id, source -> width, source -> height, cfg -> drop_pct, pace_batch, pace_ns);
            if(source -> release_frame){
                source -> release_frame(source -> ctx);
            }
            frame_id++;
        }

        clock_gettime(CLOCK_MONOTONIC, &end);
        long elapsed_ns = (end.tv_sec - start.tv_sec) * 1000000000L + (end.tv_nsec - start.tv_nsec);
        if(elapsed_ns < target_ns){
        long rem_ns = target_ns - elapsed_ns;
        struct timespec req = { .tv_sec = rem_ns / 1000000000L, .tv_nsec = rem_ns % 1000000000L};
        nanosleep(&req, NULL);
        }
}

close(sockfd);
return 0;
}
