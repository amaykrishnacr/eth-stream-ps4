#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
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

  struct VideoPacketHeader hdr = {0};
  hdr.frame_id = 0;
  hdr.chunk_id = 0;
  hdr.total_chunks = 1;
  hdr.payload_size = 0;

  while(true){
    if(sendto(sockfd, &hdr, sizeof(hdr), 0, (struct sockaddr *)&dest_addr, sizeof(dest_addr)) < 0){
      perror("sendto");
    }
    else{
    fprintf(stdout, "Sent frame %u\n", hdr.frame_id);
    }
    hdr.frame_id++;
    sleep(1);
  }
  close(sockfd);
  return 0;
}