/*
 *  packet_ipv4.h
 * */
#include "header.h"
#include "lorenzetta.h"
#include <netinet/ip6.h>
#include <stddef.h>
int build_ip4_header(const packet_config_t config, struct iphdr *iph);
int build_ip4_packet(const packet_config_t config, char packet[],
                     size_t packet_size);
long send_packet_v4(const packet_config_t config, char packet[],
                    size_t packet_len, int sock_fd);
