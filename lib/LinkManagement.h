#pragma once
#include <array>
#include <chrono>
#include <cstdint>

namespace LinkMgmt {

    // Stores metric health for a single UDP link
    struct LinkHealth {
        bool healthy = true;
        bool probe_acked = true;
        uint32_t last_probe_seq = 0;
        uint32_t consecutive_misses = 0;
        std::chrono::steady_clock::time_point last_probe_sent{};
        std::chrono::milliseconds last_rtt{0};
        std::array<bool, 10> recent_acks{}; // Will keep track of the 10 most recent acks to see what loss we have
        size_t ack_write_idx = 0; // ACK indexer, used to iterate through recent acks with
        size_t recorded_acks = 0; //Keeps tabs on how many acks were recorded 



    };

    class FailoverController {
        public:
            size_t active_link() const;
            uint32_t record_ack_sent(size_t ack_idx, std::chrono::steady_clock::time_point now);
    };

};