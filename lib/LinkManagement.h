#ifndef LINK_MANAGEMENT_H_
#define LINK_MANAGEMENT_H_
#pragma once
#include <array>
#include <chrono>
#include <cstdint>

namespace LinkMgmt {
    /**
     * The approach here, is we are going to use HEARTBEAT PINGS and PONGS, to determine if a given link is healthy or not.
     * We are not going to use ACK concepts because it trips up the whole understand and accidentally mixes TCP terminology over a design that is not TCP
     * For all intents-and purposes, we stick to good ol Ping and Pong to check the health state of a given link
     * Furthermore, since this is done in namespaces
     * 0 = Veth-a1 PRIMARY
     * 1 = Veth-a2 SECONDARY/FAILOVER
     */

    // Stores metric health for a single UDP link
    struct LinkHealth {
        bool healthy = true; // Link state
        bool pong_received = true;
        uint32_t consecutive_misses = 0;
        std::chrono::steady_clock::time_point last_ping_sent{}; //last HEARTBEAT sent
        uint32_t last_ping_seq = 0; // last HEARTBEAT's sequence that was sent
        std::chrono::milliseconds last_rtt{0}; //The last Round Trip Time, tracks how long it took
        std::array<bool, 10> recent_pongs{}; // Will keep track of the 10 most recent pongs to see what loss we have
        size_t pong_write_idx = 0; // Ping indexer, used to iterate through recent pongs written with
        size_t recorded_pongs = 0; //Keeps tabs on how many pongs were recorded 

    };

    // Handles the swapping over from primary to failover link
    class FailoverController {
        public:
            static constexpr std::uint32_t kMaxConsecutiveMisses = 3;
            static constexpr std::chrono::milliseconds kMaxRtt{50};
            static constexpr double kMaxLossRatio = 0.10; //Allow at most a 10% loss, over the recent acks.

            FailoverController() = default; // Constructor
            size_t active_link() const;
            const LinkHealth& link_health(std::size_t link_idx) const;
            uint32_t record_ping_sent(size_t link_idx, std::chrono::steady_clock::time_point now);
            void on_pong(std::size_t link_idx, std::uint32_t ping_seq, std::chrono::steady_clock::time_point now);
            void on_send_error(std::size_t link_idx);
            void evaluate(std::chrono::steady_clock::time_point now);
            void on_data_received(std::size_t link_idx, std::uint32_t data_seq);


        private:
            std::array<LinkHealth, 2> links_{}; // Link 0 will be the 'Primary' and Link 1 will be the 'Failover/Secondary'
            std::size_t active_link_ = 0; // Starts on Primary link
            std::uint32_t max_seen_data_seq_ = 0; //Highest DATA sequence number seen from the peer
    };

};

#endif