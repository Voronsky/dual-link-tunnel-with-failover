#ifndef DLLIB_H_
#define DLLIB_H_
#pragma once
#include <string>
#include <cstdint>
namespace dllib {

    constexpr size_t kHeaderSize = 8;
    constexpr uint8_t kProtocolVersion = 1;

    // File Descriptor manager that closes its' socket when deconstructor gets called.
    // Follows the Rule-Of-Five approach
    class UniqueFd {
        public:
            explicit UniqueFd(int fd = -1); // File Descriptor manager that closes its' socket when deconstructor gets called.
            ~UniqueFd();
            int get() const; // Returns the fd being managed
            explicit operator bool() const;
            UniqueFd(const UniqueFd&) = delete;
            UniqueFd& operator=(const UniqueFd& other) = delete;
            UniqueFd(UniqueFd&& other) noexcept;
            UniqueFd& operator=(UniqueFd&& other) noexcept;
        private:
            int fd_ = -1;
    };

    enum class PacketType: uint8_t{
        DATA = 1,
        HEARTBEAT_PING = 2,
        HEARTBEAT_PONG = 3
    };

    /**
     * This is a fixed 8-Byte network byte order wire header that will get shoved 
     * into the FRONT of every Payload of every UDP Datagram.
     * We simply want distinguish between tunnel data from tunnel control packets like this
     * Byte order is:
     * Byte 0 = Version
     * Byte 1 = Packet kind
     * Byte 2-3 = Payload length
     * Byte 4-7 = Monotonic Counter to number every packet ever sent
     */
    // Custom header prepended to the payload
    struct WireHeader{
        uint8_t version = kProtocolVersion;
        dllib::PacketType type = dllib::PacketType::DATA;
        uint16_t payload_len = 0;
        uint32_t seq = 0;
    };


    int create_tun_fd(const std::string& if_name);
    int create_udp_fd(const std::string& local_ipaddr, uint16_t port, const std::string& peer_ipaddr, uint16_t peer_port);
    int configure_tun(const std::string& if_name, const std::string& ipaddr, const std::string& netmask, int mtu);
    bool serialize_header(const WireHeader& hdr, uint8_t* out, size_t out_len);
    bool deserialize_header(const uint8_t* in, size_t in_len, WireHeader& out);

}

#endif
