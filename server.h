#ifndef SERVER_H
#define SERVER_H

#include <fcntl.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 8080
#define BUF_SIZE 4096
#define MAX_PATH 256

// server.c
int server_init(int port);
void server_run(int sockfd);

// handler.c
void handle_client(int client_fd);

// mime.c
const char *get_mime_type(const char *path);

#endif
