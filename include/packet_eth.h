/*
 * packet_eth.h
 * */
#ifndef PACKET_ETH_H
#define PACKET_ETH_H

#include "header.h"
#include "lorenzetta.h"
#include <stddef.h>
int build_eth_header(packet_config_t config, struct ethhdr *);
int build_eth_packet(packet_config_t config, char packet[], size_t packet_size);
int send_eth_packet(packet_config_t config, char packet[], size_t packet_size,
                    int sfd);
#endif // !PACKET_ETH_H
