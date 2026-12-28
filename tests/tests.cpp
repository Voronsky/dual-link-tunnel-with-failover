#include <gtest/gtest.h>
#include <unistd.h>
#include "DLLib.h"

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
    auto success = dllib::configure_tun("tun10","10.0.0.1", "255.255.255.0", 1400);
    EXPECT_EQ(success, -1);
}