#include "server.h"

static void send_404(int clientfd) {
  const char *response = "HTTP/1.1 404 Not Found\r\n"
                         "Content-Type: text/html\r\n"
                         "Content-Length: 48\r\n"
                         "Connection: close\r\n"
                         "\r\n"
                         "<html><body><h1>404 Not Found</h1></body></html>";

  send(clientfd, response, strlen(response), 0);
}

static void send_400(int clientfd) {
  const char *response = "HTTP/1.1 400 Bad Request\r\n"
                         "Content-Type: text/html\r\n"
                         "Content-Length: 52\r\n"
                         "Connection: close\r\n"
                         "\r\n"
                         "<html><body><h1>400 Bad Request</h1></body></html>";

  send(clientfd, response, strlen(response), 0);
}

void handle_client(int clientfd) {
  char buf[BUF_SIZE];
  memset(buf, 0, sizeof(buf));

  int total = 0;
  while (total < BUF_SIZE - 1) {
    int bytes = recv(clientfd, buf + total, BUF_SIZE - 1 - total, 0);
    if (bytes <= 0)
      break;
    total += bytes;
    if (strstr(buf, "\r\n\r\n"))
      break;
  }

  char method[16], path[MAX_PATH];
  if (sscanf(buf, "%15s %255s", method, path) != 2) {
    send_400(clientfd);
    return;
  }

  if (strcmp(method, "GET") != 0) {
    send_400(clientfd);
    return;
  }

  if (strcmp(path, "/") == 0) {
    strcpy(path, "/index.html");
  }

  char filepath[MAX_PATH + 4];
  snprintf(filepath, sizeof(filepath), "www%s", path);

  FILE *fp = fopen(filepath, "rb");
  if (!fp) {
    send_404(clientfd);
    return;
  }

  fseek(fp, 0, SEEK_END);
  long size = ftell(fp);
  fseek(fp, 0, SEEK_SET);

  char *content = malloc(size);
  if (!content) {
    fclose(fp);
    send_404(clientfd);
    return;
  }
  fread(content, 1, size, fp);
  fclose(fp);

  const char *mime = get_mime_type(filepath);

  char header[512];
  snprintf(header, sizeof(header),
           "HTTP/1.1 200 OK\r\n"
           "Content-Type: %s\r\n"
           "Content-Length: %ld\r\n"
           "Connection: close\r\n"
           "\r\n",
           mime, size);

  send(clientfd, header, strlen(header), 0);
  send(clientfd, content, size, 0);

  free(content);
}
