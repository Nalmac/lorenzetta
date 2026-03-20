/*
 *  udp.c
 * */

#include "header.h"
#include "lorenzetta.h"
#include <arpa/inet.h>
#include <stdlib.h>
#include <string.h>

int build_udp4_header(const packet_config_t config, struct udphdr *udph) {
  // For the ports, converting from machine to network
  udph->source = htons(config.src_port);
  udph->dest = htons(config.dest_port);
  udph->len = htons(sizeof(struct udphdr) + config.payload_len);
  udph->check = 0;
  // filling the pseudo header to compute the checksum
  struct pseudo_udp_header psh;
  int source_rc = inet_pton(AF_INET, config.src_ip, &psh.source_address);
  int dest_rc = inet_pton(AF_INET, config.dest_ip, &psh.dest_address);
  if (source_rc != 1 || dest_rc != 1) {
    fprintf(stderr, "Failed to create UDP pseudo-header");
    return -1;
  }
  psh.protocol = IPPROTO_UDP;
  psh.placeholder = 0;
  psh.udp_length = udph->len;

  // Finally time to compute the checksum
  // To do that, let's first create a big enough buffer, and fill it with the
  // data of :
  // 1. The pseudo header
  // 2. The actual header
  // 3. The payload
  char *buffer = malloc(sizeof(struct pseudo_udp_header) +
                        sizeof(struct udphdr) + config.payload_len);

  if (!buffer) {
    fprintf(stderr, "Unable to create temporary buffer;");
    return -1;
  }

  memcpy(buffer, &psh, sizeof(struct pseudo_udp_header));
  memcpy(buffer + sizeof(struct pseudo_udp_header), udph,
         sizeof(struct udphdr));
  memcpy(buffer + sizeof(struct pseudo_udp_header) + sizeof(struct udphdr),
         config.payload, config.payload_len);
  udph->check = checksum((unsigned short *)buffer,
                         sizeof(struct pseudo_udp_header) +
                             sizeof(struct udphdr) + config.payload_len);
  free(buffer);
  return 0;
}

int build_udp6_header(const packet_config_t config, struct udphdr *udph) {
  // Building the header
  udph->dest = htons(config.dest_port);
  udph->source = htons(config.src_port);
  udph->len = htons(sizeof(struct udphdr) + config.payload_len);

  // Pseudo header to compute the checksum
  struct pseudo_udp6_header psh6;
  memset(&psh6, 0, sizeof(psh6));

  if (inet_pton(AF_INET6, config.src_ip, &psh6.source_address) != 1) {
    fprintf(stderr, "Failed to read source address\n");
    return -1;
  }

  if (inet_pton(AF_INET6, config.dest_ip, &psh6.dest_address) != 1) {
    fprintf(stderr, "Failed to read destination address\n");
    return -1;
  }

  psh6.next_header = IPPROTO_UDP;
  psh6.udp_length = htonl(sizeof(struct udphdr) + config.payload_len);

  // Computing the checksum with a buffer
  char *buffer = malloc(sizeof(struct pseudo_udp6_header) +
                        sizeof(struct udphdr) + config.payload_len);

  if (!buffer) {
    fprintf(stderr, "Unable to create temporary buffer;");
    return -1;
  }

  memcpy(buffer, &psh6, sizeof(struct pseudo_udp6_header));
  memcpy(buffer + sizeof(struct pseudo_udp6_header), udph,
         sizeof(struct udphdr));
  memcpy(buffer + sizeof(struct pseudo_udp6_header) + sizeof(struct udphdr),
         config.payload, config.payload_len);
  udph->check = checksum((unsigned short *)buffer,
                         sizeof(struct pseudo_udp6_header) +
                             sizeof(struct udphdr) + config.payload_len);
  free(buffer);

  return 0;
}
