/*
 *  packet_ip6.h
 * */

#include "lorenzetta.h"
#include <netinet/ip6.h>
#include <stddef.h>

int build_ip6_header(const packet_config_t config, struct ip6_hdr *ip6h);
int build_ip6_packet(const packet_config_t config, char packet[],
                     size_t packet_size);
long send_packet_v6(const packet_config_t config, char packet[],
                    size_t packet_size, size_t sock_fd);
