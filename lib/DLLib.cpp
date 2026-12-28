/* TODO: Implement with stuff later */
#include <arpa/inet.h>
#include <cstring>
#include "DLLib.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/if.h>
#include <linux/if_tun.h>
#include <netinet/ip.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include "spdlog/spdlog.h"




namespace dllib {
    /**
     * Returns an FD to the created tun interface
     */
    int create_tun_fd(const std::string& if_name) {
        int tun_fd = -1;
        size_t ifc_name_len = if_name.length();
        struct ifreq iff_req = {};

        // let's make sure the interface name < 16 chars
        // As defined: https://github.com/torvalds/linux/blob/master/include/uapi/linux/if.h
        if(ifc_name_len >= IFNAMSIZ){
            spdlog::error("interface name too long. Limited to < 16 characters");
            // Invalid length
            errno = EINVAL;
            return -1;
        }



        // open the tun device as a file, which will communicate network traffic to userspace
        tun_fd = open("/dev/net/tun", O_RDWR | O_CLOEXEC);
        if(tun_fd == -1){
            spdlog::error("Couldn't open TUN device as a file");
            return -1;
        }

        // Set to tunnel interface, but don't prepend the 4-byte linux header at the front of a packet
        iff_req.ifr_flags = IFF_TUN | IFF_NO_PI;
        
        memcpy(iff_req.ifr_name, if_name.c_str(), if_name.length());

        // Create the network interface name and state
        auto result = ioctl(tun_fd, TUNSETIFF, &iff_req);
        if (result == -1) {
            auto err = errno;
            // Grab the original error because close() will generate another
            close(tun_fd);
            // Restore the reason why it failed
            errno = err;
            spdlog::error("Couldn't set interface name when setting up TUN, errno = {}", std::strerror(errno));
            return -1;
        }



        return tun_fd;
    }

    // Returns a File Descriptor to a UDP socket connected to the remote peer address:port
    int create_udp_fd(const std::string& local_ipaddr, uint16_t local_port, const std::string& peer_ipaddr, uint16_t peer_port){
        int sockfd = -1;
        struct sockaddr_in local_udp_sa = {};
        struct sockaddr_in peer_udp_sa = {};

        // Create a UDP socket 
        sockfd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        if(sockfd < 0) {
            spdlog::error("UDP socket error!\n error = {}", errno);
            return -1;
        }

        //bind to receive packets incoming to the local address:port
        local_udp_sa.sin_family = AF_INET;
        local_udp_sa.sin_port = htons(local_port);

        if (inet_pton(AF_INET, local_ipaddr.c_str(), &local_udp_sa.sin_addr)<=0){
            spdlog::error("Error = {0} for {1}",std::strerror(errno), local_ipaddr);
            close(sockfd);
            return -1;
        }

        if(bind(sockfd, (struct sockaddr *)&local_udp_sa, sizeof(local_udp_sa)) == -1){
            spdlog::error("Unable to bind to socket, error = {}", std::strerror(errno));
            close(sockfd);
            return -1;
        }

        //connect to peer
        peer_udp_sa.sin_family = AF_INET;
        peer_udp_sa.sin_port = htons(peer_port);

        if (inet_pton(AF_INET, peer_ipaddr.c_str(), &peer_udp_sa.sin_addr)<=0){
            spdlog::error("Error = {0} for {1}",std::strerror(errno), peer_ipaddr);
            close(sockfd);
            return -1;
        }

        if(connect(sockfd, (struct sockaddr *)&peer_udp_sa, sizeof(peer_udp_sa)) == -1){
            spdlog::error("Error = {0} for {1}",std::strerror(errno), peer_ipaddr);
            close(sockfd);
            return -1;
        }


        



        return sockfd;
    }


    // Assign the specific tun interface to the given IP address, netmask and MTU, and sets the interface link to UP
    int configure_tun(const std::string& if_name, const std::string& ipaddr, const std::string& netmask, uint MTU){
        return 0;
    }
}