/*
 *  socket.c
 *
 *  wrapping all the socket logic
 * */

#include "header.h"
#include "lorenzetta.h"
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

/*Building the raw socket to send packets*/
int build_raw_socket(packet_config_t config) {
  int fd;

  if (config.ip_version == 4) {
    fd = socket(AF_INET, SOCK_RAW, IPPROTO_RAW);
  } else {
    // To spoof IPv6, we go down to the Ethernet layer
    fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_IPV6));
  }

  if (fd == -1) {
    fprintf(stderr, "Socket opening failed\n");
    return -1;
  }

  int hincl = 1; /* 1 = on, 0 = off */
  int opt_rc;
  if (config.ip_version == 4) {
    opt_rc = setsockopt(fd, IPPROTO_IP, IP_HDRINCL, &hincl, sizeof(hincl));

    if (opt_rc == -1) {
      fprintf(stderr, "Socket options setting failed (HDRINCL)\n");
      close(fd);
      return -1;
    }
  }

  return fd;
}
