#include <gtest/gtest.h>
#include <unistd.h>
#include "DLLib.h"

TEST(TestDLLib, pos_create_tun_fd) {
    int fd = dllib::create_tun_fd("tun0");
    EXPECT_GE(fd, 0);

    // Test passed
    if (fd >= 0) close(fd);
}


TEST(TestDLLib, pos_create_udp_fd) {
    int fd = dllib::create_udp_fd();
    EXPECT_GE(fd, 0);

    // Test passed
    if (fd >= 0) close(fd);
}