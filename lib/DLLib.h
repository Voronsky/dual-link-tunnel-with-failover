#ifndef DLLIB_H_
#define DLLIB_H_
#pragma once
#include <string>
#include <cstdint>
namespace dllib {

    int create_tun_fd(const std::string& if_name);
    int create_udp_fd(const std::string& local_ipaddr, uint16_t port, const std::string& peer_ipaddr, uint16_t peer_port);
    int configure_tun(const std::string& if_name, const std::string& ipaddr, const std::string& netmask, uint MTU);

}

#endif
