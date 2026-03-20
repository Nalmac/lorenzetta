# IP Spoofing tool

This program has been designed to provide an IP spoofing toolkit for both IPv4 and IPv6. Before using, please check compatibility : this program heavily relies on Linux-only features.

```bash
sudo ./bin/main <DEST-IP> <DEST-PORT> <SRC-IP> <SRC-PORT> <PAYLOAD> <INTERFACE>
```

## IPv4 spoofing

The IPv4 part of the spoofing process is actually the easiest. You only need to provide the target address and port to send a spoofed packet. For better usage, you can specify which source address and port this packet should contain, as well as its payload. There is strictly no need to specify the interface for this mode.

## IPv6 spoofing

This part is a bit more delicate. You have to specify everything for the packet to successfully travel to your target : destination ip and port, source ip and port, payload **and interface**.
The interface part is really essential to the way this program functions, because to do IPv6 spoofing, it relies on Link Layer protocols via a custom Ethernet Frame, since the Linux kernel automatically fills a certain number of fields in the IPv6 header when you send one (especially the source, which is kind of not what we want here).
