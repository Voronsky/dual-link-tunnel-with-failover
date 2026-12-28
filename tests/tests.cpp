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
    auto fd = dllib::create_tun_fd("abrahamlincoln!!");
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