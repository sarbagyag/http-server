#include "server.h"
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>

int server_init(int port) {
  int sockfd = socket(AF_INET, SOCK_STREAM, 0);

  if (sockfd < 0) {
    perror("socket");
    exit(1);
  }

  int opt = 1;

  setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

  struct sockaddr_in addr;

  memset(&addr, 0, sizeof(addr));

  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
  addr.sin_addr.s_addr = INADDR_ANY;

  if (bind(sockfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    perror("bind");
    exit(1);
  }

  if (listen(sockfd, 10) < 0) {
    perror("listen");
    exit(1);
  }

  printf("server listening in port %d\n", port);

  return sockfd;
}

void server_run(int sockfd) {
  while (1) {
    int clientfd = accept(sockfd, NULL, NULL);
    if (clientfd < 0) {
      perror("accept");
      continue;
    }

    handle_client(clientfd);
    close(clientfd);
  }
}
