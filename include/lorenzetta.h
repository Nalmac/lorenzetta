#ifndef LORENZETTA_H
#define LORENZETTA_H

/*Defaults (for lazy people)*/
#include <netinet/in.h>
#include <sys/types.h>
#define DEFAULT_SRC_IP "192.168.1.67"
#define DEFAULT_SRC_PORT 6767
#define DEFAULT_PAYLOAD "Spoofed !"
#define DEFAULT_IFACE "wlan0"

typedef struct packet_config_t {
  int ip_version; // 4 or 6
  char *iface;
  char src_ip[INET6_ADDRSTRLEN];
  char dest_ip[INET6_ADDRSTRLEN];
  u_int16_t src_port;
  u_int16_t dest_port;
  char *payload;
  size_t payload_len;
} packet_config_t;

#endif // LORENZETTA_H
