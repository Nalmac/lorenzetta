/*
 *  packet_ip4.c
 * */
#include "header.h"
#include "lorenzetta.h"
#include "udp.h"
#include <arpa/inet.h>
#include <sodium.h>
#include <stddef.h>
#include <string.h>
#define IP_DF 0x4000 // Don't fragment flag

int build_ip4_header(const packet_config_t config, struct iphdr *iph) {
  if (!iph) {
    fprintf(stderr, "Undefined pointer to IP header\n");
    return -1;
  }

  /*Default values*/
  iph->version = 4;
  iph->ihl = 5;

  /*Type of service to 0 : best effort*/
  iph->tos = 0;

  /*Creating a random identification number for our packet*/
  /*the id has to be 16bits, so using this rather than the default
   * randombytes*/
  randombytes_buf(&iph->id, sizeof(iph->id));

  /*Fragmentation Offset : using Don't Fragment flag, and subsenquently, 0
   * offset, we just transform the whole thing to network format with htons*/
  iph->frag_off = htons(IP_DF);

  /*TTL : 64 => 64 jumps before dropping the packet*/
  iph->ttl = 64;

  /*As for protocol, using UDP*/
  iph->protocol = IPPROTO_UDP;

  /*Placeholder for the checksum ; we need to compute it once all the other
   * fields are filled*/
  iph->check = 0;

  /* !! Here goes the fun part : assigning the fake address/port to our packet
   * !!*/
  int src_addr_rc = inet_pton(AF_INET, config.src_ip, &iph->saddr);
  if (src_addr_rc != 1) {
    return -1;
  }

  /*Destination address : target*/
  int dest_addr_rc = inet_pton(AF_INET, config.dest_ip, &iph->daddr);
  if (dest_addr_rc != 1) {
    return -1;
  }

  /*Then let's fill the total length of the IP header*/
  iph->tot_len =
      htons(sizeof(struct iphdr) + sizeof(struct udphdr) + config.payload_len);

  /*No options here, so no padding neither ; let's compute the checksum and
   * wrap up the IP header*/
  iph->check = checksum((unsigned short *)iph, sizeof(struct iphdr));
  return 0;
}

int build_ip4_packet(const packet_config_t config, char packet[],
                     size_t packet_size) {
  size_t min_size =
      sizeof(struct iphdr) + sizeof(struct udphdr) + config.payload_len;
  if (packet_size < min_size) {
    fprintf(stderr, "Not enough space to build packet !\n");
    return EXIT_FAILURE;
  }

  struct iphdr *iph;
  struct udphdr *udph;
  char *data;
  iph = (struct iphdr *)packet;
  udph = (struct udphdr *)(packet + sizeof(struct iphdr));
  data = (char *)(packet + sizeof(struct iphdr) + sizeof(struct udphdr));
  // Writing the payload in data (remember that we made sure there was enough
  // space at the beginning of this function)
  memcpy(data, config.payload, config.payload_len);

  int ip_build_rc = build_ip4_header(config, iph);
  if (ip_build_rc == -1) {
    fprintf(stderr, "Failed to forge IP header\n");
    return -1;
  }
  int udp_header_build_rc = build_udp4_header(config, udph);
  if (udp_header_build_rc == -1) {
    fprintf(stderr, "Failed to forge UDP header\n");
    return -1;
  }

  return 0;
}

int send_packet_v4(const packet_config_t config, char *packet,
                   size_t packet_len, int sock_fd) {
  struct sockaddr_in dest_addr = {0};
  dest_addr.sin_family = AF_INET;
  dest_addr.sin_port = htons(config.dest_port);
  int ip_parse_rc =
      inet_pton(AF_INET, config.dest_ip, &dest_addr.sin_addr.s_addr);
  if (ip_parse_rc != 1) {
    fprintf(stderr, "Failed to read target IP. Please make sure you are using "
                    "a valid IPv4 address !\n");
    return -1;
  }
  struct sockaddr *dest = (struct sockaddr *)&dest_addr;
  socklen_t addrlen = sizeof(*dest);

  return sendto(sock_fd, packet, packet_len, 0, dest, addrlen);
}
