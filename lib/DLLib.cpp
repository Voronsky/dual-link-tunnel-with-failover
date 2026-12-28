/* TODO: Implement with stuff later */
#include "DLLib.h"
#include <linux/if.h>
#include <linux/if_tun.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <cstring>
#include "spdlog/spdlog.h"




namespace dllib {
    // TODO: Implement
    /**
     * Returns an FD with specified tun interface
     */
    int create_tun_fd(const std::string& ifc_name) {
        int tun_fd = -1;
        size_t ifc_name_len = ifc_name.length();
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
        
        memcpy(iff_req.ifr_name, ifc_name.c_str(), ifc_name.length());

        // Create the network interface name and state
        auto result = ioctl(tun_fd, TUNSETIFF, &iff_req);
        if (result == -1) {
            auto err = errno;
            // Grab the original error because close() will generate another
            close(tun_fd);
            // Restore the reason why it failed
            errno = err;
            spdlog::error("Couldn't set interface name when setting up TUN, errno = {}", std::strerror(err));
            return -1;
        }



        return tun_fd;
    }

    // TODO: Implement
    int create_udp_fd(const std::string& local_ipaddr, u_int32_t local_port, std::string& peer_ipaddr, u_int32_t peer_port){

        return -1;
    };
}