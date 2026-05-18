#include "server.h"

int main(void) {
  int sockfd = server_init(PORT);
  server_run(sockfd);
  return 0;
}
