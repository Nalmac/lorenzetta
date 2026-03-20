/*
 *  packet_ip6.c
 * */

#include "header.h"
#include "lorenzetta.h"
#include "udp.h"
#include <arpa/inet.h>
#include <netinet/ip6.h>
#include <stdio.h>
#include <string.h>

int build_ip6_header(const packet_config_t config, struct ip6_hdr *ip6h) {
  ip6h->ip6_ctlun.ip6_un1.ip6_un1_flow = htonl(0);
  ip6h->ip6_ctlun.ip6_un1.ip6_un1_nxt = IPPROTO_UDP;
  ip6h->ip6_ctlun.ip6_un1.ip6_un1_hlim = 64;
  ip6h->ip6_ctlun.ip6_un1.ip6_un1_plen =
      htons(config.payload_len + sizeof(struct udphdr));
  int src_rc = inet_pton(AF_INET6, config.src_ip, &ip6h->ip6_src);
  int dest_rc = inet_pton(AF_INET6, config.dest_ip, &ip6h->ip6_dst);
  if (src_rc != 1 || dest_rc != 1) {
    fprintf(stderr, "Failed to build IPv6 header : unable to read addresses\n");
    return -1;
  }
  ip6h->ip6_ctlun.ip6_un2_vfc =
      0x60; // version 6 and traffic class 0 ; vfc is an 8bit number,
            // with the first 4 bits for version and the last 4 bits for
            // the top bits of traffic class

  return 0;
}

int build_ip6_packet(packet_config_t config, char packet[],
                     size_t packet_size) {
  size_t min_size =
      sizeof(struct ip6_hdr) + sizeof(struct udphdr) + config.payload_len;
  if (packet_size < min_size) {
    fprintf(stderr, "Buffer too small !\n");
    return -1;
  }

  struct ip6_hdr *ip6h;
  struct udphdr *udph;
  char *data;
  ip6h = (struct ip6_hdr *)packet;
  udph = (struct udphdr *)(packet + sizeof(struct ip6_hdr));
  data = (char *)(packet + sizeof(struct ip6_hdr) + sizeof(struct udphdr));

  memcpy(data, config.payload, config.payload_len);

  if (build_ip6_header(config, ip6h) == -1) {
    fprintf(stderr, "Failed to forge IPv6 header\n");
    return -1;
  }

  if (build_udp6_header(config, udph) == -1) {
    fprintf(stderr, "Failed to build UDP header for IPv6\n");
    return -1;
  }

  return 0;
}

long send_packet_v6(packet_config_t config, char packet[], size_t packet_len,
                    int sock_fd) {
  struct sockaddr_in6 dest_addr = {0};
  dest_addr.sin6_family = AF_INET6;
  dest_addr.sin6_port = 0; // htons(config.dest_port);
  if (inet_pton(AF_INET6, config.dest_ip, &dest_addr.sin6_addr) != 1) {
    fprintf(stderr, "Failed to read IPv6 address\n");
    return -1;
  }
  struct sockaddr *dest = (struct sockaddr *)&dest_addr;
  socklen_t addrlen = sizeof(*dest);
  int send_rc = sendto(sock_fd, packet, packet_len, 0, dest, addrlen);
  if (send_rc == -1) {
    perror("sendto");
  }
  return send_rc;
}
