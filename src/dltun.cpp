/* Dual Link Tunnel with Failover Implementation */
#include <array>
#include <cerrno>
#include "DLLib.h"
#include "LinkManagement.h"
#include <chrono>
#include "spdlog/spdlog.h"
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

/**
 * dltun executable
 * Arguments for this tool will be
 * 1 = Tunnel name
 * 2 = Tunnel ip
 * 3 = Local IP
 * 4 = Local Port
 * 5 = Peer IP
 * 6 = Peer Port
 * 7 = Secondary Local IP
 * 8 = Secondary Local Port
 * 9 = Secondary Peer IP
 * 10 = Secondary Peer Port
 */
int main(int argc, char* argv[]) {
    std::array<struct epoll_event, 8> events{};
    std::array<uint8_t, 2048> buf{};
    std::array<int, 2> udp_fds{-1, -1};
    std::string helper{"execution: ./dltun tunnel_name tunnel_ip primary_local_ip primary_local_port primary_peer_ip primary_peer_port \
        secondary_local_ip secondary_local_port secondary_peer_ip secondary_peer_port"};
    std::string netmask = "255.255.255.0";
    struct epoll_event ev{};
    int mtu = 1400;

    if(argc !=11){
        spdlog::critical("Missing arguments!\n{}", helper);
        return -1;
    }

    std::string tun_name{argv[1]};
    std::string tun_ip{argv[2]};
    std::string local_ip{argv[3]};
    auto local_port = std::stoul(argv[4]);
    std::string peer_ip(argv[5]);
    auto peer_port = std::stoul(argv[6]);

    std::string secondary_local_ip{argv[7]};
    auto secondary_local_port = std::stoul(argv[8]);
    std::string secondary_peer_ip{argv[9]};
    auto secondary_peer_port = std::stoul(argv[10]);



    // Validate the port inputs
    if (local_port > 65535 || local_port == 0){
        spdlog::error("invalid port range, must be between 1 and 65535");
        return -1;
    }

    if (peer_port > 65535 || peer_port == 0){
        spdlog::error("invalid peer port range, must be between 1 and 65535");
        return -1;
    }

    if (secondary_local_port > 65535 || secondary_local_port == 0){
        spdlog::error("invalid secondary local port range, must be between 1 and 65535");
        return -1;
    }
    if (secondary_peer_port > 65535 || secondary_peer_port == 0){
        spdlog::error("invalid secondary peer port range, must be between 1 and 65535");
        return -1;
    }

    // Setup the Tunnel Interface and get the kernel handle to it
    auto tun_fd = dllib::create_tun_fd(tun_name);
    if(tun_fd == -1){
        spdlog::error("Failed to create Tunnel file descriptor!");
        return -1;
    }
    auto tun = dllib::configure_tun(tun_name, tun_ip, netmask, mtu);
    if(tun != 0){
        spdlog::error("Failed to configure the Tunnel interface!");
        close(tun_fd);
        return -1;
    }

    // Setup the UDP connection to the other side and get the kernel handle to it
    auto udp_fd = dllib::create_udp_fd(local_ip, local_port, peer_ip, peer_port);
    if(udp_fd == -1){
        spdlog::error("Failed to setup UDP connection!");
        close(tun_fd);
        return -1;
    }

    //Setup secondary/failover connection
    auto secondary_udp_fd = dllib::create_udp_fd(secondary_local_ip, secondary_local_port, secondary_peer_ip, secondary_peer_port);
    if(secondary_udp_fd == -1){
        spdlog::error("Failed to setup UDP connection!");
        close(tun_fd);
        close(udp_fd);
        return -1;
    }

    udp_fds[0] = udp_fd;
    udp_fds[1] = secondary_udp_fd;

    spdlog::info("Tunnel {} configured and active!", tun_name);
    spdlog::info("UDP Relay sockets established!", tun_name);


    int epoll_fd = epoll_create1(0);
    if(epoll_fd == -1){
        spdlog::critical("Failed to create poll");
        close(tun_fd);
        close(udp_fd);
        close(secondary_udp_fd);
        return -1;
    }


    for(int fd: {tun_fd, udp_fd, secondary_udp_fd}){
        ev.data.fd = fd;
        ev.events = EPOLLIN;

        // Pass these descriptors to the kernel's internal event watch list
        if(epoll_ctl(epoll_fd,EPOLL_CTL_ADD, fd, &ev)==-1){
            spdlog::critical("epoll_ctl error = {}", std::strerror(errno));
            close(tun_fd);
            close(udp_fd);
            close(secondary_udp_fd);
            close(epoll_fd);
            return -1;
        }
    }
    


    uint32_t tx_seq = 0;
    LinkMgmt::FailoverController controller{};
    std::chrono::steady_clock::time_point last_heartbeat_sent = std::chrono::steady_clock::now();
    constexpr std::chrono::milliseconds kHeartbeatInterval{100};

    while (true){
        
        // Will return the number of file descriptors ready , or zero if things timedout. -1 means a failure
        int n = epoll_wait(epoll_fd, events.data(), static_cast<int>(events.size()), 20);
        if (n == -1){
            if(errno==EINTR){
                continue;
            }else{
                spdlog::error("epoll failure, error = {}", std::strerror(errno));
                break;
            }
        }

        //We need to use bitmask operations to say whenever something has occurred in the specific kernel handle and it's got data ready to read
        for (int i =0; i < n; i++){
            if(events[i].data.fd == tun_fd && (events[i].events & EPOLLIN)){
                ssize_t bytes = read(tun_fd, buf.data()+dllib::kHeaderSize, buf.size() - dllib::kHeaderSize);
                if (bytes>0){
                    dllib::WireHeader tx_hdr{};
                    tx_hdr.payload_len = static_cast<uint16_t>(bytes);
                    tx_hdr.seq = ++tx_seq;

                    // prepend our wireheader at the front of the payload that is going to be sent down the UDP relay
                    dllib::serialize_header(tx_hdr, buf.data(), dllib::kHeaderSize);

                    // Send down the UDP relay the entire payload, now length of 92, which includes our wire header at the front of it or first 8 bytes
                    if(send(udp_fds[controller.active_link()], buf.data(), dllib::kHeaderSize + bytes, 0)==-1){

                        // We hit an error trying to send it down a link
                        int err = errno;
                        spdlog::error("Encountered an error while sending it down current active link, error = {}", strerror(err));
                        if(err == ENETUNREACH || err == ENETDOWN || err == EHOSTUNREACH){
                            controller.on_send_error(controller.active_link());
                            spdlog::warn("Switched over to failover");
                        }
                    }
                }else{
                    spdlog::error("An error occurred while reading from Tunnel");
                    break;
                }
            }

            if((events[i].data.fd == udp_fds[0] || events[i].data.fd == udp_fds[1]) && (events[i].events & EPOLLIN)){

                // Read the whole thing which will include our wire header we need to strip out at the front
                std::size_t link_idx = (events[i].data.fd == udp_fds[0]) ? 0:1;

                ssize_t bytes = recv(udp_fds[link_idx], buf.data(), buf.size(), 0);
                if(bytes>0){
                    dllib::WireHeader rx_hdr{};

                    // Strip it out
                    if(!dllib::deserialize_header(buf.data(), static_cast<size_t>(bytes), rx_hdr)){
                        spdlog::critical("Unable to parse Wire header!");
                        continue;
                    }
                    if(rx_hdr.version!=dllib::kProtocolVersion){
                        spdlog::error("Unsupported version detected");
                        continue;
                    }
                    if(static_cast<size_t>(bytes) != dllib::kHeaderSize + rx_hdr.payload_len){
                        spdlog::error("Payload received does not match our wire header!");
                        continue;
                    }
                    switch(rx_hdr.type){
                        case dllib::PacketType::DATA:
                            controller.on_data_received(link_idx, rx_hdr.seq);
                            // Write from payload offset + 8 until the end, everything that came after the wire header back into the tunnel back out
                            write(tun_fd, buf.data()+dllib::kHeaderSize, rx_hdr.payload_len);
                            break;
                        case dllib::PacketType::HEARTBEAT_PING:
                            {
                                dllib::WireHeader pong_hdr{};
                                std::array<std::uint8_t, dllib::kHeaderSize> pong_buf{};
                                pong_hdr.version = dllib::kProtocolVersion;
                                pong_hdr.type = dllib::PacketType::HEARTBEAT_PONG;
                                pong_hdr.payload_len = 0;
                                pong_hdr.seq = rx_hdr.seq;
                                dllib::serialize_header(pong_hdr, pong_buf.data(), pong_buf.size());
                                send(udp_fds[link_idx], pong_buf.data(), pong_buf.size(), 0);
                                break;
                            }
                        case dllib::PacketType::HEARTBEAT_PONG:
                            controller.on_pong(link_idx, rx_hdr.seq, std::chrono::steady_clock::now());
                            break;
                        default:
                            continue;
                    }
                    

                } else {
                    if(errno==ECONNREFUSED || errno==EINTR){
                        spdlog::warn("Connection refused while trying to receive via the UDP relay. Continuing...");
                        continue;
                    } else {
                        spdlog::error("An error occurred while receiving data via the UDP relay");
                        break;
                    }
                }   
            }
        }

        // Send a HEARTBEAT PING down the link
        auto now = std::chrono::steady_clock::now();
        if(now - last_heartbeat_sent >= kHeartbeatInterval){
            last_heartbeat_sent = now;
            for (size_t link_idx = 0 ; link_idx < udp_fds.size(); link_idx++){
                auto ping_seq = controller.record_ping_sent(link_idx, now);
                dllib::WireHeader ping_hdr;
                std::array<uint8_t, dllib::kHeaderSize> ping_buf{};
                ping_hdr.version = dllib::kProtocolVersion;
                ping_hdr.payload_len = 0;
                ping_hdr.type = dllib::PacketType::HEARTBEAT_PING;
                ping_hdr.seq = ping_seq;

                dllib::serialize_header(ping_hdr, ping_buf.data(), ping_buf.size());
                if(send(udp_fds[link_idx], ping_buf.data(), ping_buf.size(), 0)==-1){
                    int err = errno;
                    if(err == ENETUNREACH || err == ENETDOWN || err == EHOSTUNREACH){
                        controller.on_send_error(link_idx);
                    }
                }

            }
        }

        auto prev_active = controller.active_link();
        controller.evaluate(now);
        if(controller.active_link() != prev_active){
            spdlog::warn("Failover! Active link is now {} -> {}", prev_active, controller.active_link());
        }
        
    }



    // Shutting down
    spdlog::info("Tunnel shutting down!");
    close(tun_fd);
    close(udp_fd);
    close(secondary_udp_fd);
    close(epoll_fd);
    return 0;
}