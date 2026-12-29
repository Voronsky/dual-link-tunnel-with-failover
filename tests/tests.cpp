#include <gtest/gtest.h>
#include <unistd.h>
#include "DLLib.h"
#include "LinkManagement.h"
#include <array>

TEST(TestDLLib, pos_create_tun_fd) {
    int fd = dllib::create_tun_fd("tun0");
    EXPECT_GE(fd, 0);

    // Test passed
    if (fd >= 0) close(fd);
}

TEST(TestDLLib, neg_create_tun_with_long_ifc_name){
    auto fd = dllib::create_tun_fd("veth0987654321@@");
    EXPECT_EQ(fd,-1);

    // Close FD regardless
    if (fd>0) close(fd);
}


TEST(TestDLLib, pos_create_udp_fd) {
    // Veth-a1/ns-a connected to veth-b1/ns-b
    int fd = dllib::create_udp_fd("10.1.0.1", 5000, "10.1.0.2", 5000);
    EXPECT_GE(fd, 0);

    // Test passed
    if (fd >= 0) close(fd);
}

TEST(TestDLLib, neg_create_udp_fd_malformed_ip_address){
    int fd = dllib::create_udp_fd("10.1.0", 5000, "10.1.0.2", 5000);
    EXPECT_EQ(fd, -1);

    // Test passed
    if (fd >= 0) close(fd);
}

TEST(TestDLLlib, pos_configure_tun){
    auto fd = dllib::create_tun_fd("tun0");
    auto success = dllib::configure_tun("tun0","10.0.0.1", "255.255.255.0", 1400);

    EXPECT_GE(success,0);

    // Test passed
    if(fd>=0) close(fd);
}

TEST(TestDLLlib, neg_configure_tun_malformed_ip_address){
    auto fd = dllib::create_tun_fd("tun0");
    auto success = dllib::configure_tun("tun0","10.00.1", "255.255.255.0", 1400);

    EXPECT_EQ(success, -1);
    close(fd);
}

TEST(TestDLLlib, neg_configure_tun_malformed_netmask){
    auto fd = dllib::create_tun_fd("tun0");
    auto success = dllib::configure_tun("tun0","10.0.0.1", "255.255.0", 1400);
    EXPECT_EQ(success, -1);
    close(fd);
}

TEST(TestDLLlib, neg_configure_tun_not_exist){
    auto success = dllib::configure_tun("tun99","10.0.0.1", "255.255.255.0", 1400);
    EXPECT_EQ(success, -1);
}

TEST(TestDLLlib, pos_serialize_header){
    dllib::WireHeader wh;
    wh.payload_len = 0x0102;
    wh.seq = 0x12345678;
    std::array<uint8_t, dllib::kHeaderSize> out{};
    EXPECT_TRUE(dllib::serialize_header(wh, out.data(), out.size()));
    EXPECT_EQ(out[0], 1);
    EXPECT_EQ(out[1], static_cast<uint8_t>(dllib::PacketType::DATA));
    EXPECT_EQ(out[2], 0x01);
    EXPECT_EQ(out[3], 0x02);
    EXPECT_EQ(out[4], 0x12);
    EXPECT_EQ(out[5], 0x34);
    EXPECT_EQ(out[6], 0x56);
    EXPECT_EQ(out[7], 0x78);

}

TEST(TestDLLlib, pos_deserialize_header){
    dllib::WireHeader wh;
    dllib::WireHeader decoded;
    wh.payload_len = 0x0102;
    wh.seq = 0x12345678;
    std::array<uint8_t, dllib::kHeaderSize> in{};
    dllib::serialize_header(wh, in.data(), in.size());
    dllib::deserialize_header(in.data(), in.size(), decoded);
    EXPECT_EQ(wh.version, 1);
    EXPECT_EQ(wh.type, dllib::PacketType::DATA);
    EXPECT_EQ(wh.payload_len, 0x0102);
    EXPECT_EQ(wh.seq, 0x12345678);


    
}

TEST(TestDLLlib, neg_serialize_header_nullptr_and_small_buffer){
    dllib::WireHeader wh;
    std::array<uint8_t, 4> buf{};
    EXPECT_FALSE(dllib::serialize_header(wh, buf.data(), buf.size()));
    EXPECT_FALSE(dllib::serialize_header(wh, nullptr, 8));
}

TEST(TestLinkMgmt, failover_on_send_error){
    std::chrono::milliseconds();
    auto fc = LinkMgmt::FailoverController();
    size_t link = 0; // Primary link
    fc.on_send_error(link);
    EXPECT_EQ(fc.active_link(), 1);
    EXPECT_FALSE(fc.link_health(link).healthy);
    
}

TEST(TestLinkMgmt, failover_on_overdue_ping){
    auto fc = LinkMgmt::FailoverController();
    auto t0 = std::chrono::steady_clock::now();
    fc.record_ping_sent(0, t0);
    fc.evaluate(t0 + std::chrono::milliseconds(80));
    // We swapped to the secondary/failover
    EXPECT_EQ(fc.active_link(),1);
}

TEST(TestLinkMgmt, delayed_responses){
    auto fc = LinkMgmt::FailoverController();

    fc.on_data_received(1, 105);
    EXPECT_EQ(fc.active_link(), 1);
    fc.on_data_received(0, 102);
    EXPECT_EQ(fc.active_link(), 1);
}