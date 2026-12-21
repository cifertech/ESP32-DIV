#include "TcpConnectScan.h"
#include <arpa/inet.h>
#include <cassert>
#include <cstdio>
using tcp_connect_scan::Result;
int main() {
  int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  assert(listener >= 0);
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  assert(bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
  assert(listen(listener, 2) == 0);
  socklen_t len = sizeof(address);
  assert(getsockname(listener, reinterpret_cast<sockaddr*>(&address), &len) == 0);
  const auto port = ntohs(address.sin_port);
  assert(tcp_connect_scan::probe(address.sin_addr.s_addr, port, 250) == Result::Open);
  assert(tcp_connect_scan::probe(address.sin_addr.s_addr, 0, 250) == Result::Error);
  assert(tcp_connect_scan::probe(address.sin_addr.s_addr, port, 0) == Result::Error);
  assert(tcp_connect_scan::probe(address.sin_addr.s_addr, port, 5001) == Result::Error);
  close(listener);
  assert(tcp_connect_scan::probe(address.sin_addr.s_addr, port, 250) == Result::NotOpen);
  puts("TCP connect: loopback open, closed and parameter checks passed");
}
