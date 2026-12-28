#ifndef DLLIB_H_
#define DLLIB_H_
#pragma once
#include <string>
#include <cstdint>
namespace dllib {

    int create_tun_fd(const std::string& ifc_name);
    int create_udp_fd(const std::string& local_ipaddr, uint16_t port, const std::string& peer_ipaddr, uint16_t peer_port);

}

#endif
