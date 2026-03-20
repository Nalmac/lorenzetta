#include "header.h"
#include "lorenzetta.h"
#include "packet_eth.h"
#include "packet_ip4.h"
#include "socket.h"
#include "utils.h"
#include <netinet/ip6.h>
#include <sodium.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char *argv[]) {

  /*Initializing libsodium for random number generation (IP packet
   * identifier)*/
  if (sodium_init() == -1) {
    fprintf(stderr, "Error while initializing libsodium !");
    return EXIT_FAILURE;
  }
  packet_config_t config;

  strncpy(config.src_ip, DEFAULT_SRC_IP, INET6_ADDRSTRLEN - 1);
  config.src_ip[INET6_ADDRSTRLEN - 1] = '\0';
  config.src_port = DEFAULT_SRC_PORT;
  config.payload = DEFAULT_PAYLOAD;
  config.payload_len = strlen(DEFAULT_PAYLOAD);
  config.iface = DEFAULT_IFACE;
  int src_ip_version = 4;

  /*-----------------Parsing the script arguments -------------*/
  if (argc < 3) {
    print_syntax_reminder(argv[0]);
    return EXIT_FAILURE;
  }
  if (argc >= 4) {
    strncpy(config.src_ip, argv[3], INET6_ADDRSTRLEN - 1);
    config.src_ip[INET6_ADDRSTRLEN - 1] = '\0';
    src_ip_version = guess_ip_version(argv[3]);
  }

  if (argc >= 5) {
    /*Grabbing the port number*/
    int tmp_port;
    int port_parsing = sscanf(argv[4], "%d", &tmp_port);
    if (port_parsing <= 0 || tmp_port > 65535 || tmp_port < 1) {
      print_syntax_reminder(argv[0]);
      return EXIT_FAILURE;
    }
    config.src_port = (u_int16_t)tmp_port;
  }

  if (argc >= 6) {
    config.payload = argv[5];
    config.payload_len = strlen(config.payload);
  }

  strncpy(config.dest_ip, argv[1], INET6_ADDRSTRLEN - 1);
  config.dest_ip[INET6_ADDRSTRLEN - 1] = '\0';
  int dest_ip_version = guess_ip_version(argv[1]);

  int tmp_port;
  int dest_port_parsing = sscanf(argv[2], "%d", &tmp_port);
  if (dest_port_parsing <= 0 || tmp_port > 65535 || tmp_port < 1) {
    print_syntax_reminder(argv[0]);
    return EXIT_FAILURE;
  }
  config.dest_port = (u_int16_t)tmp_port;

  if (dest_ip_version == src_ip_version) {
    config.ip_version = dest_ip_version;
  } else {
    fprintf(stderr,
            "Incoherent address types between source and destination ! \n");
    return EXIT_FAILURE;
  }

  if (argc >= 7) {
    config.iface = argv[6];
  } else if (config.ip_version == 6) {
    fprintf(stderr, "Using IPv6 requires specifying an interface !\n");
    print_syntax_reminder(argv[0]);
    return -1;
  }

  int fd = build_raw_socket(config);

  if (fd == -1) {
    fprintf(stderr, "Unable to properly set up socket !");
    return EXIT_FAILURE;
  }

  char packet[65536];
  memset(packet, 0, 65536);

  if (config.ip_version == 4) {
    if (build_ip4_packet(config, packet, sizeof(packet)) == -1) {
      fprintf(stderr, "Failed to build packet !");
      return EXIT_FAILURE;
    }
  } else {
    if (build_eth_packet(config, packet, sizeof(packet)) == -1) {
      fprintf(stderr, "Failed to build packet !");
      return EXIT_FAILURE;
    }
  }

  long sent_bytes;
  if (config.ip_version == 4) {
    sent_bytes = send_packet_v4(
        config, packet,
        sizeof(struct iphdr) + sizeof(struct udphdr) + config.payload_len, fd);
  } else {
    sent_bytes =
        send_eth_packet(config, packet,
                        sizeof(struct ethhdr) + sizeof(struct ip6_hdr) +
                            sizeof(struct udphdr) + config.payload_len,
                        fd);
  }
  if (sent_bytes == -1) {
    fprintf(stderr, "Error while sending payload\n");
    close(fd);
    return EXIT_FAILURE;
  }

  printf("Sent %ld bytes of payload \"%s\" to %s:%d\n", sent_bytes,
         config.payload, config.dest_ip, config.dest_port);

  close(fd);
  return 0;
}
