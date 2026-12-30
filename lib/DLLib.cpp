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
#include <utility>



namespace dllib {

    UniqueFd::UniqueFd(int fd){
        fd_ = fd;
    }

    UniqueFd::~UniqueFd(){
        if(fd_ >= 0) close(fd_);
    }

    int UniqueFd::get() const{
        return fd_;
    }

    UniqueFd::operator bool() const{
        return fd_ >= 0;
    }

    UniqueFd::UniqueFd(UniqueFd&& other) noexcept{
        fd_ = std::exchange(other.fd_, -1);
    }

    UniqueFd& UniqueFd::operator=(UniqueFd&& other) noexcept {
        if(this != &other){
            if(fd_>=0){
                close(fd_);
            }
            fd_ = std::exchange(other.fd_, -1);
        }
        return *this;
    }
    /**
     * Creates an interface with the given name.
     * Returns an non-negative FD to the created tun interface, -1 if otherwise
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

    // Creates a Socket FD to use to UDP relay to send data through.
    // Returns a non-negative Sock FD to a UDP socket connected to the remote peer address:port, -1 if otherwise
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

        //Parse the ip address string
        if (inet_pton(AF_INET, local_ipaddr.c_str(), &local_udp_sa.sin_addr)<=0){
            spdlog::error("Error = {0} for {1}",std::strerror(errno), local_ipaddr);
            close(sockfd);
            return -1;
        }

        //Bind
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


    // Configures the specific tun interface to the given IP address, netmask and MTU, and sets the interface link to UP
    // Returns 0 on success , -1 if otheriwse
    int configure_tun(const std::string& if_name, const std::string& ipaddr, const std::string& netmask, int mtu){
        struct ifreq tun = {};
        struct sockaddr_in tun_sa = {};

        if(if_name.length() >= IFNAMSIZ){
            spdlog::error("interface name too long. Limited to < 16 characters");
            // Invalid length
            errno = EINVAL;
            return -1;
        }

        // open the tun device as a file, which will communicate network traffic to userspace
        auto tun_sock = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        if(tun_sock == -1){
            spdlog::error("Couldn't open TUN device as a file");
            return -1;
        }


        // Set the name of the Tun interface we wish to modify
        memcpy(tun.ifr_ifrn.ifrn_name, if_name.c_str(), if_name.length());
        tun_sa.sin_family = AF_INET;

        // Parse the desired Tun IP address to use
        if(inet_pton(AF_INET, ipaddr.c_str(), &tun_sa.sin_addr)<=0){
            spdlog::error("Error = {0} for {1}", std::strerror(errno), ipaddr);
            close(tun_sock);
            return -1;
        }

        // Set the sockaddr_in we made, and copy that into the ifrequest struct
        memcpy(&tun.ifr_ifru.ifru_addr, &tun_sa, sizeof(tun_sa));

        //Set the Tun interface to use the specified IP address
        if(ioctl(tun_sock, SIOCSIFADDR, &tun)==-1){
            spdlog::error("Failed to set interface {0}, error = {1}", if_name, std::strerror(errno));
            close(tun_sock);
            return -1;
        }

        // Set the name of the Tun interface we wish to modify
        memset(&tun, 0, sizeof(struct ifreq));
        memcpy(tun.ifr_ifrn.ifrn_name, if_name.c_str(), if_name.length());

        // Parse the desired Tun Netmask to use
        // Since a netmask uses IPv4 format, we are going to treat it as the ip address for parsing
        if(inet_pton(AF_INET, netmask.c_str(), &tun_sa.sin_addr)<=0){
            spdlog::error("Error = {0} for {1}", std::strerror(errno), netmask);
            close(tun_sock);
            return -1;
        }

        // Set the struct to use the netmask
        memcpy(&tun.ifr_ifru.ifru_netmask, &tun_sa, sizeof(tun_sa));


        if(ioctl(tun_sock, SIOCSIFNETMASK, &tun)==-1){
            spdlog::error("Failed to set interface netmask {0}, error = {1}", netmask, std::strerror(errno));
            close(tun_sock);
            return -1;
        }


        memset(&tun, 0, sizeof(struct ifreq));
        memcpy(tun.ifr_ifrn.ifrn_name, if_name.c_str(), if_name.length());

        //Set the Tun interface to use the specified MTU
        tun.ifr_ifru.ifru_mtu = mtu;
        if(ioctl(tun_sock, SIOCSIFMTU, &tun)==-1){
            spdlog::error("Failed to set interface mtu {0}, error = {1}", mtu, std::strerror(errno));
            close(tun_sock);
            return -1;
        }

        memset(&tun, 0, sizeof(struct ifreq));
        memcpy(tun.ifr_ifrn.ifrn_name, if_name.c_str(), if_name.length());

        // Get the flags for the TUN interface so we can change them
        // Originally they were setup with the TUNSETIFF flags, so we need to preserve this and not delete it
        if(ioctl(tun_sock, SIOCGIFFLAGS, &tun)==-1){
            spdlog::error("Failed to get interface flags, error = {}", std::strerror(errno));
            close(tun_sock);
            return -1;
        }

        // Add these flags to whats already there
        tun.ifr_ifru.ifru_flags |= IFF_UP | IFF_RUNNING;

        //Set the Tun interface link to UP and RUNNING
        if(ioctl(tun_sock, SIOCSIFFLAGS, &tun)==-1){
            spdlog::error("Failed to set interface link to UP, eror = {}", std::strerror(errno));
            close(tun_sock);
            return -1;
        }
        
        //Tunnel interface successfully configured
        //Close socket so we aren't leaking.
        close(tun_sock);
        return 0;
    }

    bool serialize_header(const WireHeader& hdr, uint8_t* out, size_t out_len){
        if(out==nullptr){
            return false;
        }

        if(out_len<kHeaderSize){
            return false;
        }

        // Byte 0 = Version
        out[0] = hdr.version;

        // Byte 1 = Packet Kind
        out[1] = static_cast<uint8_t>(hdr.type);

        // Byte 2-3 = Payload length
        // So, starting from offset 2
        // write the next two bytes to be the payload length
        uint16_t p_len = htons(hdr.payload_len);

        std::memcpy(out + 2,&p_len, sizeof(p_len));
        uint32_t seq = htonl(hdr.seq);

        // Byte 4-7 = Monotonic Counter
        // Starting at offset 4
        // write the next 3 bytes to be the monotonic counter (sequence)
        std::memcpy(out + 4, &seq, sizeof(seq));
        return true;
    }


    bool deserialize_header(const uint8_t* in, size_t in_len, WireHeader& out){
        if(in==nullptr || in_len < kHeaderSize){
            return false;
        }

        out.version = static_cast<uint8_t>(in[0]);
        out.type = static_cast<dllib::PacketType>(in[1]);
        std::memcpy(&out.payload_len, &in[2], sizeof(out.payload_len));
        out.payload_len = ntohs(out.payload_len);
        std::memcpy(&out.seq, &in[4], sizeof(out.seq));
        out.seq = ntohl(out.seq);

        return true;
    }
}