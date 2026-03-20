#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>

/*Usable whenever the user uses the wrong syntax with the program*/
void print_syntax_reminder(char *file_name) {
  fprintf(stderr,
          "Invalid syntax. Expected : \n%s <DEST_IP> <DEST_PORT> "
          "[<SRC_IP>] [<SRC_PORT>] [<PAYLOAD>] [<INTERFACE>]\n ",
          file_name);
}

/*A small utility function to guess the ip version for a string*/
int guess_ip_version(char *ip_string) {
  /*Finding ':' hints that the address might be IPv6*/
  if (strchr(ip_string, ':')) {
    /*The whole trick is now checking whether the v6 address is actually valid*/
    struct sockaddr_in6 test_container;
    int is_actually_v6 = inet_pton(AF_INET6, ip_string, &test_container);
    if (is_actually_v6 > 0) {
      return 6;
    }
  } else {
    /*Now we check if the address is a valid IPv4 address*/
    struct sockaddr_in test_container;
    int is_actually_v4 = inet_pton(AF_INET, ip_string, &test_container);
    if (is_actually_v4 > 0) {
      return 4;
    }
  }

  /*The address was neither a proper IPv6 address nor a proper IPv4 one*/
  return -1;
}
