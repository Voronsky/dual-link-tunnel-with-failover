# Dual-Link Tunnel with Failover

A small learning exercise implementing a dual-link Layer 3 `TUN`-over-UDP tunnel in C++17 with active/standby failover to preserve upper-layer TCP traffic (`iperf3`, `curl`, `nc`) across link degradation and hard outages.

## AI Disclosure
Gemini was used to help come up with this lab exercise for my own learning. `AGENTS.md` has the guard rails set to render to a 'boots'-kind of approach(inspired by https://boot.dev) / guided learning exercise

## Problem Statement

Over a given single path connection, if the link goes down so do all of the packets sent over that path. My goal was to build a lab where I can make resilient multi-path transports without needing a VM or a container. 

- **No TCP-over-TCP meltdown:** Inner IP packets (carrying ICMP, TCP, or UDP) are encapsulated over best-effort UDP rather than a second stateful TCP stream.
- **No per-packet striping:** Under normal conditions, 100% of data traffic traverses one active lane while lightweight heartbeats monitor both paths, preventing out-of-order arrivals that trigger inner TCP Fast Retransmit slowdowns.
- **Hard and gray failure detection:** Path health uses monotonic `std::chrono::steady_clock` deadlines and fixed latency/loss ceilings rather than adaptive widening timeouts so failover triggers promptly on both hard link cuts and silent packet loss.


## Results
### Sender side
![alt text](image.png)

### Receiver side
![alt text](image-1.png)

### Iperf test with failover
![alt text](image-2.png)

## Lab Topology

Two isolated Linux network namespaces (`ns-a` and `ns-b`) emulate independent hosts on one machine, preventing local kernel loopback shortcuts. One C++17 binary is launched as two separate single-threaded processes—one inside each namespace.

| Component | `ns-a` Endpoint | `ns-b` Endpoint | Role / Notes |
| --- | --- | --- | --- |
| Virtual Interface | `tun0` (`10.0.0.1/24`) | `tun0` (`10.0.0.2/24`) | Layer 3 device (`IFF_NO_PI`, MTU `1400 B`) |
| Primary Underlay | `veth-a1` (`10.1.0.1/24`) | `veth-b1` (`10.1.0.2/24`) | Default active UDP lane (`10.1.0.0/24`) |
| Backup Underlay | `veth-a2` (`10.2.0.1/24`) | `veth-b2` (`10.2.0.2/24`) | Standby UDP lane (`10.2.0.0/24`) |
| Daemon Process | Single-threaded `epoll` | Single-threaded `epoll` | Multiplexes `tun0` and UDP sockets A & B |

## Implementation Roadmap

Each stage ships a verified baseline before adding the next layer of complexity:

- [x] **v1 — Single-Link UDP Pipe:** Provision `ns-a`/`ns-b` and both `veth` pairs, create a minimal CMake C++17 scaffold (`-Wall -Wextra`), open `tun0` with `IFF_NO_PI` and MTU `1400`, and forward raw IP packets over `10.1.0.0/24` with end-to-end `ping` working.
  - Use a single threaded 2-fd poll() loop to begin with.
    - tun_fd , file-descriptor attached to the virtual NIC `tun0` in the kernel
    - udp_fd, a UDP file-descriptor to bound to the underlay, that is the `veth-a1/10.1.0.1` in `ns-a` to `veth-b1/10.1.0.2` in `ns-b`
- [x] **v2 — `epoll` Loop & Fixed Wire Header:** Multiplex `tun0` and UDP sockets in a single-threaded level-triggered `epoll` loop, add a fixed network-byte-order header (`version/type`, `payload_len`, monotonic `seq` via `htons`/`htonl`), and verify with `ping`, `iperf3`, `curl`, and `nc`.
- [x] **v3 — Dual-Link Heartbeats & Failover:** Probe both `10.1.0.0/24` and `10.2.0.0/24` using `std::chrono::steady_clock`, fail over active outbound traffic on link-down errors or missed/degraded heartbeats, and use sequence-gated peer mirroring so late packets draining from a delayed queue cannot flap the return path.
- [ ] **v4 — Zero-Copy Buffer Pool & AEAD:** Replace per-packet heap allocations with a reusable slab/view `Buffer<T>` and wrap frames with `libsodium` ChaCha20-Poly1305 AEAD, verifying authentication tags before updating active path or sequence state.

## Key Engineering Constraints (as proposed by Gemini)

- **`IFF_NO_PI` on `tun0`:** Strips the 4-byte Linux packet-information header so reads and writes start directly at the IP header.
- **1400-byte MTU budget:** Reserves headroom for outer IP, outer UDP, custom framing header, and the future ChaCha20-Poly1305 tag to avoid underlay fragmentation.
- **Level-triggered `epoll`:** Chosen over edge-triggered mode during bring-up so unread socket data re-triggers automatically instead of silently stalling.
- **Explicit serialization:** Wire header fields are serialized explicitly with `htons`/`htonl` (and `ntohs`/`ntohl`) rather than transmitting raw host memory structs.
- **Monotonic clocks only:** All heartbeat intervals and failover deadlines use `std::chrono::steady_clock` so wall-clock NTP adjustments cannot corrupt timeouts.

## Prerequisites

- Linux host with root or `CAP_NET_ADMIN` privileges (for `ip netns`, `veth`, `/dev/net/tun`, and `tc`)
- C++17 compiler (`g++` or `clang++`) and `cmake`
- `iproute2` (`ip`, `tc`)
- Verification tools: `ping`, `iperf3`, `curl`, `nc`
- `libsodium-dev` (required starting in v4)


## Lab setup

_NOTE_: _A script was devised in `scripts/` folder to set this up_

First we need to setup the linux namespaces, `ns-a` and `ns-b`

```
sudo ip netns add ns-a
sudo ip netns add ns-b
```

These two name spaces will hold the virtual interfaces or the "dual links".

Now we need to setup the links between the two

```
sudo ip link add name veth-a1 netns ns-a type veth peer veth-b1 netns ns-b
sudo ip link add name veth-a2 netns ns-a type veth peer veth-b2 netns ns-b

```

Then we need to assign their IP addresses. veth-a1 -> veth-b1 is `10.1.0.1/24` -> `10.1.0.2/24` and `10.2.0.1/24` -> `10.2.0.2` for veth a2 and b2 respectively

```
sudo ip -n ns-a address add 10.1.0.1/24 dev veth-a1
sudo ip -n ns-a address add 10.2.0.1/24 dev veth-a2
sudo ip -n ns-b address add 10.1.0.2/24 dev veth-b1
sudo ip -n ns-b address add 10.2.0.2/24 dev veth-b2
```

Lastly, we need to set them up **and loopback** in their respective network namespaces.

```
# loops set to UP
sudo ip -n ns-a link set lo up
sudo ip -n ns-b link set lo up

# veths set to up
sudo ip -n ns-a link set veth-a1 up
sudo ip -n ns-a link set veth-a2 up

sudo ip -n ns-b link set veth-b1 up
sudo ip -n ns-b link set veth-b2 up
```

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```


## Tests

```
# Baseline connectivity & throughput (run across ns-a / ns-b on 10.0.0.1 <-> 10.0.0.2)
ip netns exec ns-a ping -c 5 10.0.0.2

# Hard link outage (fail-stop test)
ip netns exec ns-a ip link set veth-a1 down

# Gray failure injection (delay, jitter, and packet loss)
ip netns exec ns-a tc qdisc add dev veth-a1 root netem delay 80ms 20ms loss 15%

# bi-directionally too
ip netns exec ns-b tc qdisc add dev veth-b1 root netem delay 80ms 20ms loss 15%

# Clear netem impairment
ip netns exec ns-a tc qdisc del dev veth-a1 root
```
