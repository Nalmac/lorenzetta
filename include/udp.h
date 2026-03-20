/*
 *  udp.h
 * */

#include "header.h"
#include "lorenzetta.h"
int build_udp4_header(const packet_config_t config, struct udphdr *udph);
int build_udp6_header(const packet_config_t config, struct udphdr *udph);
