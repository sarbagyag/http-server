#include "server.h"

const char *get_mime_type(const char *path) {
  if (strstr(path, ".html"))
    return "text/html";
  if (strstr(path, ".css"))
    return "text/css";
  if (strstr(path, ".js"))
    return "application/javascript";
  if (strstr(path, ".png"))
    return "image/png";
  if (strstr(path, ".jpg"))
    return "image/jpeg";
  if (strstr(path, ".ico"))
    return "image/x-icon";
  if (strstr(path, ".txt"))
    return "text/plain";
  return "application/octet-stream";
}
