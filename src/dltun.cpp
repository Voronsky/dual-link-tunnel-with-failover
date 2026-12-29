/* Dual Link Tunnel with Failover Implementation */
#include <array>
#include <cerrno>
#include "DLLib.h"
#include <poll.h>
#include "spdlog/spdlog.h"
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
 */
int main(int argc, char* argv[]) {
    std::array<struct pollfd, 2> fds{};
    std::array<uint8_t, 2048> buf{};
    std::string helper{"execution: ./dltun tunnel_name tunnel_ip local_ip local_port peer_ip_peer_port"};
    std::string netmask = "255.255.255.0";
    int mtu = 1400;

    if(argc !=7){
        spdlog::error("Missing arguments!\n{}", helper);
        return -1;
    }

    std::string tun_name{argv[1]};
    std::string tun_ip{argv[2]};
    std::string local_ip{argv[3]};
    auto local_port = std::stoul(argv[4]);
    std::string peer_ip(argv[5]);
    auto peer_port = std::stoul(argv[6]);



    if (local_port > 65535 || local_port <= 0){
        spdlog::error("invalid port range, must be between 1 and 65535");
        return -1;
    }

    if (peer_port > 65535 || peer_port <= 0){
        spdlog::error("invalid peer port range, must be between 1 and 65535");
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

    fds[0].fd = tun_fd;
    fds[0].events = POLLIN; //Tell poll() that when the tunnel has got incoming data, be ready to do something about it
    fds[1].fd = udp_fd;
    fds[1].events = POLLIN; //Tell poll() that when the UDP relay has incoming data, be ready to do something about it

    spdlog::info("Tunnel {} configured and active!", tun_name);
    while (true){
        int n = poll(fds.data(), fds.size(), -1);

        if(n == -1){
            if(errno==EINTR){
                continue;
            }else{
                spdlog::error("An error has occurred");
                break;
            }

        }

        //We need to use bitmask operations to say whenever something has occurred in the specific kernel handle and it's got data ready to read
        if(fds[0].revents & POLLIN){
            ssize_t bytes = read(tun_fd, buf.data(), buf.size());
            if (bytes>0){
                send(udp_fd, buf.data(), bytes, 0);
            }else{
                spdlog::error("An error occurred while reading from Tunnel");
                break;
            }
        }

        //We need to use bitmask operations to say whenever something has occurred in the specific kernel handle 
        //and it's got data ready to write out through the tunnel
        if(fds[1].revents & POLLIN){
            ssize_t bytes = recv(udp_fd, buf.data(), buf.size(), 0);
            if(bytes>0){
                write(tun_fd, buf.data(), bytes);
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



    // Shutting down
    close(tun_fd);
    close(udp_fd);
    return 0;
}