#pragma once
// Adapted from ESP32WifiPhisher scanner.c, MIT; see docs/third-party/esp32wifiphisher.
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#ifdef ARDUINO
#include <lwip/sockets.h>
#include <lwip/inet.h>
#include <unistd.h>
#else
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <unistd.h>
#endif

namespace tcp_connect_scan {
enum class Result { Open, NotOpen, Error };
// target is an IPv4 address in network byte order. Closed and filtered ports
// are intentionally grouped; a timeout does not prove that a port is closed.
inline Result probe(uint32_t target, uint16_t port, uint32_t timeoutMs) {
  if (!port || timeoutMs == 0 || timeoutMs > 5000) return Result::Error;
  const int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (sock < 0) return Result::Error;
  const int flags = fcntl(sock, F_GETFL, 0);
  if (flags < 0 || fcntl(sock, F_SETFL, flags | O_NONBLOCK) < 0 || sock >= FD_SETSIZE) {
    close(sock);
    return Result::Error;
  }
  struct sockaddr_in address = {};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = target;
  address.sin_port = htons(port);
  int rc = connect(sock, reinterpret_cast<struct sockaddr*>(&address), sizeof(address));
  Result result = Result::NotOpen;
  if (rc == 0) {
    result = Result::Open;
  } else if (errno == EINPROGRESS || errno == EWOULDBLOCK) {
    fd_set writable;
    FD_ZERO(&writable);
    FD_SET(sock, &writable);
    struct timeval timeout = {static_cast<long>(timeoutMs / 1000),
                              static_cast<long>((timeoutMs % 1000) * 1000)};
    rc = select(sock + 1, nullptr, &writable, nullptr, &timeout);
    if (rc > 0) {
      int error = 0;
      socklen_t size = sizeof(error);
      if (getsockopt(sock, SOL_SOCKET, SO_ERROR, &error, &size) < 0) result = Result::Error;
      else result = error == 0 ? Result::Open : Result::NotOpen;
    } else if (rc < 0) result = Result::Error;
  } else if (errno != ECONNREFUSED && errno != ETIMEDOUT && errno != EHOSTUNREACH && errno != ENETUNREACH) {
    result = Result::Error;
  }
  close(sock);
  return result;
}
} // namespace tcp_connect_scan
