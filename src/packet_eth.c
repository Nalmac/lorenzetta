/*
 *  packet_eth.c
 * */

#include "header.h"
#include "lorenzetta.h"
#include "packet_ip6.h"
#include "socket.h"
#include <arpa/inet.h>
#include <linux/if_packet.h>
#include <linux/neighbour.h>
#include <linux/netlink.h>
#include <linux/rtnetlink.h>
#include <net/if.h>
#include <netinet/icmp6.h>
#include <netinet/in.h>
#include <netinet/ip6.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#define NL_BUF_SIZE                                                            \
  32768 // 32 kB is the size recommanded in the documentation for response
        // buffers while using netlink
/*
 *  WARNING : This makes the code less portable, because it uses *modern* Linux
 * features. So less portability because now the program definitly does not work
 * on Windows, and a recent kernel is required.
 * */
/*
 *  The idea to read from /sys came from Claude
 * */
int get_src_mac(const char *interface, unsigned char mac[ETH_ALEN]) {

  /*Validating the interface, to avoid a file inclusion*/
  if (if_nametoindex(interface) == 0) {
    fprintf(stderr, "Invalid interface !\n");
    return -1;
  }

  /*Building the path to the magic file ! It contains the address for the
   * specified interface*/
  char path[256];
  snprintf(path, 256, "/sys/class/net/%s/address", interface);

  /*Opening the file, which contains the client's mac address*/
  FILE *f = fopen(path, "r");
  if (!f) {
    fprintf(stderr,
            "Unable to read MAC address, IPv6 spoofing will not work.\n");
    return -1;
  }

  /*Parsing the file content, which is aa:bb:cc:dd:ee:ff\n*/
  unsigned int mac_array[ETH_ALEN];
  if (fscanf(f, "%x:%x:%x:%x:%x:%x", &mac_array[0], &mac_array[1],
             &mac_array[2], &mac_array[3], &mac_array[4],
             &mac_array[5]) != ETH_ALEN) {
    fprintf(stderr,
            "Failed to read MAC address, IPv6 spoofing will not work.\n");
    return -1;
  }

  for (int i = 0; i < ETH_ALEN; i++) {
    mac[i] = (unsigned char)mac_array[i];
  }

  fclose(f);
  return 0;
}

/*
 *  The goal for this function is to send a very very simple ping (ICMP packet)
 * to the target, in order to add it to the NDP table, and later retrieve its
 * MAC address from that
 * */
int ping(const char *dest_ip) {
  int sfd = socket(AF_INET6, SOCK_RAW, IPPROTO_ICMPV6);
  if (sfd < 0) {
    fprintf(stderr, "Failed to open socket to ping target. Aborting...\n");
    return -1;
  }

  struct icmp6_hdr ping_hdr = {0};
  ping_hdr.icmp6_type = ICMP6_ECHO_REQUEST;
  // I'm leaving everything else to zero ; we don't really need a fancy ping
  // here, just something to start talking with the target. Most of these things
  // are computed by the kernel anyways

  // Setting up the destination address
  struct sockaddr_in6 dest = {0};
  dest.sin6_family = AF_INET6;
  if (inet_pton(AF_INET6, dest_ip, &dest.sin6_addr) != 1) {
    fprintf(stderr, "Invalid destination IP\n");
    close(sfd);
    return -1;
  }

  // Sending the ping
  if (sendto(sfd, &ping_hdr, sizeof(ping_hdr), 0, (struct sockaddr *)&dest,
             sizeof(dest)) <= 0) {
    fprintf(stderr, "Failed to send ping\n");
    close(sfd);
    return -1;
  }
  close(sfd);
  return 0;
}

int get_dest_mac(packet_config_t config, unsigned char mac[ETH_ALEN]) {
  // Checking that the interface is actually a valid interface
  if (if_nametoindex(config.iface) == 0) {
    fprintf(stderr, "Invalid interface\n");
    return -1;
  }

  //  Pinging the target, to add it to the NDP table
  if (ping(config.dest_ip) == -1) {
    fprintf(stderr, "Ping failed, aborting...\n");
    return -1;
  }

  // Sleeping, to wait for the NDP table to be filled
  usleep(100000);

  /*
   *  To make this work, I spent a fair amount of time on :
   *  https://en.wikipedia.org/wiki/Netlink
   *  https://github.com/torvalds/linux/blob/master/include/uapi/linux/rtnetlink.h
   *  https://github.com/torvalds/linux/blob/master/include/uapi/linux/netlink.h
   *  https://github.com/torvalds/linux/blob/master/include/uapi/linux/neighbour.h
   *  https://docs.kernel.org/userspace-api/netlink
   *  As well as asked a great amount of questions to both Perplexity and
   * Claude.
   * */

  int fd = socket(AF_NETLINK, SOCK_RAW, NETLINK_ROUTE);

  if (fd == -1) {
    fprintf(stderr, "Unable to contact kernel. Aborting\n");
    return -1;
  }

  // Building the Netlink request
  struct {
    struct nlmsghdr hdr;
    struct ndmsg ndm;
  } req;

  req.hdr.nlmsg_type =
      RTM_GETNEIGH; // Get neighbours : we want the mac of a neighbour.
  req.hdr.nlmsg_len = NLMSG_LENGTH(sizeof(struct ndmsg));
  req.hdr.nlmsg_flags =
      NLM_F_REQUEST | NLM_F_DUMP; // Asking for the whole SDP table

  req.ndm.ndm_family = AF_INET6; // We want it for IPv6
  req.ndm.ndm_ifindex = if_nametoindex(config.iface);

  // Setting up the address
  struct sockaddr_nl netlink_dest = {0};
  netlink_dest.nl_family = AF_NETLINK;
  netlink_dest.nl_pid = 0;    // Talking to the kernel
  netlink_dest.nl_groups = 0; // No groups (no multicast)

  // Sending the request
  if (sendto(fd, &req, sizeof(req), 0, (struct sockaddr *)&netlink_dest,
             sizeof(netlink_dest)) <= 0) {
    fprintf(stderr, "Failed to send netlink request to kernel\n");
    close(fd);
    return -1;
  }

  // Reading the response
  char buf[NL_BUF_SIZE];
  struct sockaddr_nl sender;
  socklen_t sender_len = sizeof(sender);
  int len;

  /*Storing the target IPv6 address, for later comparison*/
  struct in6_addr target;
  if (inet_pton(AF_INET6, config.dest_ip, &target) != 1) {
    fprintf(stderr, "Failed to parse input IP !\n");
    close(fd);
    return -1;
  }

  int target_hit = 0;

  while ((len = recvfrom(fd, buf, NL_BUF_SIZE, 0, (struct sockaddr *)&sender,
                         &sender_len)) > 0) {
    // Parsing the received response ; But it can contain many Netlink messages,
    // so we have to work over those
    struct nlmsghdr *nlmsgh = (struct nlmsghdr *)buf;

    for (; NLMSG_OK(nlmsgh, len); nlmsgh = NLMSG_NEXT(nlmsgh, len)) {
      // Now let us concern ourselves over the Netlink message at hand
      if (nlmsgh->nlmsg_type == NLMSG_DONE) {
        // This means the table has been fully iterated over, and that we have
        // not found the address we were looking for ; so aborting
        close(fd);
        return -1;
      }

      if (nlmsgh->nlmsg_type != RTM_NEWNEIGH) {
        // If the message is neither MSG_DONE nor a new neighbour, we just
        // ignore it
        continue;
      }

      // Using a macro to simply slide the pointer to right after the netlink
      // header
      struct ndmsg *msg = (struct ndmsg *)NLMSG_DATA(nlmsgh);

      if (msg->ndm_family != AF_INET6) {
        // Remember that we are doing all of that to get IPv6 related entries of
        // the NDP table, and specifically one that matches the IPv6 the user
        // gives
        continue;
      }

      // Sliding the pointer to the first rtattribrute of the message
      struct rtattr *rta = RTM_RTA(msg);
      int rta_len = RTM_PAYLOAD(nlmsgh);

      // Now we look through all the rattributes of the message in order to
      // check whether the target is in the NDP table
      unsigned char tmp_mac[ETH_ALEN] = {0};
      for (; RTA_OK(rta, rta_len); rta = RTA_NEXT(rta, rta_len)) {
        // The message is of type RTM_NEWNEIGH, so we use the macros from
        // neighbour.h
        if (rta->rta_type == NDA_DST) {
          if (memcmp(RTA_DATA(rta), &target, sizeof(target)) == 0) {
            /*That's a hit !*/
            target_hit = 1;
          }
        }
        if (rta->rta_type == NDA_LLADDR) {
          /*That's our mac address*/
          memcpy(tmp_mac, RTA_DATA(rta), sizeof(tmp_mac));
        }
      }
      if (target_hit) {
        memcpy(mac, tmp_mac, ETH_ALEN);
        break;
      }
    }
    if (target_hit) {
      break;
    }
  }

  close(fd);
  return 0;
}

int build_eth_header(const packet_config_t config, struct ethhdr *ethhdr) {
  /*
   *  There are a few things to do to build the ethernet header. The main
   * difficulty is that we have to grab the MAC addresses ; IP addresses are not
   * enough
   * */

  // Reading source MAC
  if (get_src_mac(config.iface, ethhdr->h_source) == -1) {
    fprintf(stderr, "Error while reading source MAC address ! Aborting...\n");
    return -1;
  }

  // Now we have to decide where we will send the packet. A first observation is
  // that this program will likely not work if we are not on the same network as
  // the target. So we will commit to that and assume that we are on the same
  // network as the target. The added benefit to that is that we can just ping
  // the target, add it to the NDP table and read from that
  if (get_dest_mac(config, ethhdr->h_dest) == -1) {
    fprintf(stderr, "Unable to read destination MAC address !\n");
    return -1;
  }

  // Now to setup h_proto
  ethhdr->h_proto = htons(ETH_P_IPV6);

  return 0;
}

int build_eth_packet(const packet_config_t config, char packet[],
                     size_t packet_size) {
  size_t min_size = sizeof(struct ethhdr) + sizeof(struct ip6_hdr) +
                    sizeof(struct udphdr) + config.payload_len;
  if (packet_size < min_size) {
    fprintf(stderr, "Packet buffer is too small !\n");
    return -1;
  }

  // We build the header at the beginning of the packet, and then give what's
  // left to build_ip6_packet
  struct ethhdr *ethh;
  ethh = (struct ethhdr *)packet;
  if (build_eth_header(config, ethh) == -1) {
    fprintf(stderr, "Failed to build Ethernet header\n");
    return -1;
  }

  // Building the IPv6 part of the packet
  if (build_ip6_packet(config, packet + sizeof(struct ethhdr),
                       packet_size - sizeof(struct ethhdr)) == -1) {
    fprintf(stderr, "Failed to build IPv6 packet\n");
    return -1;
  }

  return 0;
}

int send_eth_packet(const packet_config_t config, char packet[],
                    size_t packet_size, int sfd) {

  if (packet_size < sizeof(struct ethhdr)) {
    fprintf(stderr, "Packet is way too short ! Unable to send\n");
    return -1;
  }

  // Définition de l'addresse de destination
  struct ethhdr *ethh = (struct ethhdr *)packet;
  struct sockaddr_ll dest = {0};

  dest.sll_family = AF_PACKET;
  dest.sll_ifindex = if_nametoindex(config.iface);
  dest.sll_halen = ETH_ALEN;
  dest.sll_protocol = htons(ETH_P_IPV6);
  memcpy(&dest.sll_addr, ethh->h_dest, ETH_ALEN);

  long sent_bytes = sendto(sfd, packet, packet_size, 0,
                           (struct sockaddr *)&dest, sizeof(dest));
  if (sent_bytes <= 0) {
    fprintf(stderr, "Failed to send Ethernet frame\n");
    return -1;
  }

  return sent_bytes;
}
