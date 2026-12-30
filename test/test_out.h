#pragma once
// Test results and screenshots go to USB, and also over Wi-Fi to whoever connects to TCP port 3333.
#include <cstdarg>
#include <algorithm>
#include <cstdio>
#include "lwip/sockets.h"

inline int test_client = -1;

/// True when someone has just connected; they get everything printed from now on.
inline bool test_connected() {
  static int server = -1;
  if (server < 0) {
    server = lwip_socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(3333);
    if (server < 0 || lwip_bind(server, (sockaddr *) &address, sizeof(address)) < 0 || lwip_listen(server, 1) < 0) {
      if (server >= 0) lwip_close(server);
      server = -1;
      return false;
    }
    lwip_fcntl(server, F_SETFL, O_NONBLOCK);
  }
  const int client = lwip_accept(server, nullptr, nullptr);
  if (client < 0)
    return false;
  char peek;
  if (lwip_recv(client, &peek, 1, MSG_PEEK | MSG_DONTWAIT) == 0) {  // gave up while waiting
    lwip_close(client);
    return false;
  }
  if (test_client >= 0) lwip_close(test_client);
  const timeval wait{3, 0};
  lwip_setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, &wait, sizeof(wait));
  test_client = client;
  return true;
}

inline void test_printf(const char *format, ...) __attribute__((format(printf, 1, 2)));
inline void test_printf(const char *format, ...) {
  static char text[1400];
  va_list args;
  va_start(args, format);
  const int length = std::min<int>(vsnprintf(text, sizeof(text), format, args), sizeof(text) - 1);
  va_end(args);
  fputs(text, stdout);
  for (int sent = 0; test_client >= 0 && sent < length;) {
    const int n = lwip_send(test_client, text + sent, length - sent, 0);
    if (n <= 0) {
      lwip_close(test_client);
      test_client = -1;
      break;
    }
    sent += n;
  }
}
