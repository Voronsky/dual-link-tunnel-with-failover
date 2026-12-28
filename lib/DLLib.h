#ifndef DLLIB_H_
#define DLLIB_H_
#pragma once
#include <string>
namespace dllib {

    int create_tun_fd(const std::string& ifc_name);
    int create_udp_fd(const std::string local_ipaddr, u_int32_t port, const std::string& peer_ipaddr, u_int32_t peer_port);

}

#endif
