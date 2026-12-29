#include "LinkManagement.h"
namespace LinkMgmt {

    // Returns the current active link
    size_t FailoverController::active_link() const{
        return active_link_;
    }

    // Get specific Link
    const LinkHealth& FailoverController::link_health(std::size_t link_idx) const{
        return links_[link_idx];
    }

    // Record the most recent ping sent for the given link
    uint32_t FailoverController::record_ping_sent(size_t link_idx, std::chrono::steady_clock::time_point now){
        auto& link = links_[link_idx];

        // If the previous ping did NOT get a pong response
        if(!link.pong_received){
            link.consecutive_misses++;
            link.recent_pongs[link.pong_write_idx] = false;
            link.pong_write_idx = (link.pong_write_idx + 1) % 10;

            if(link.recorded_pongs < 10){
                link.recorded_pongs++;
            }
        } 

        // Brand new ping
        link.last_ping_seq++;
        link.last_ping_sent = now;
        link.pong_received = false;

        return link.last_ping_seq;
    }

    // We received a HEARTBEAT Pong response
    void FailoverController::on_pong(std::size_t link_idx, std::uint32_t ping_seq, std::chrono::steady_clock::time_point now){
        auto& link = links_[link_idx];

        // If we get a duplicate, ignore it.
        if(link.pong_received || link.last_ping_seq != ping_seq) return;

        // Otherwise, write it down that we received a pong
        link.pong_received = true;
        link.consecutive_misses = 0;
        link.recent_pongs[link.pong_write_idx] = true;
        link.pong_write_idx = (link.pong_write_idx+1) % 10;
        //Note how long it took for the round trip
        link.last_rtt = std::chrono::duration_cast<std::chrono::milliseconds>(now - link.last_ping_sent);
        if(link.recorded_pongs < 10){
            link.recorded_pongs++;
        }

    }

    // Sets this link's health to false , so we can failover
    void FailoverController::on_send_error(std::size_t link_idx){
        links_[link_idx].healthy = false;
        links_[link_idx].consecutive_misses = kMaxConsecutiveMisses;

        // Set it to the other link if it's healthy
        std::size_t other_link = (link_idx == 0) ? 1:0;
        if(active_link_ == link_idx && links_[other_link].healthy){
            active_link_ = other_link;
        }


    }

    // Checks to see if the links have too many losses , is too slow or missed consecutively too much
    void FailoverController::evaluate(std::chrono::steady_clock::time_point now){
        // Three rules or checks to evaluate against

        for (auto &link: links_){

            //Consecutive misses 
            bool too_many_consecutive_misses = (link.consecutive_misses >= kMaxConsecutiveMisses);

            //Too slow, high latency. Did the round trip take too long, or have we waited long enough?
            bool too_slow = (link.last_rtt >= kMaxRtt) || (!link.pong_received && (now - link.last_ping_sent) > kMaxRtt);

            //Recent loss rate is too high
            size_t misses = 0;
            bool too_many_losses = false;

            // Did we miss more than we are willing to tolerate for a given link?
            if(link.recorded_pongs > 0){
                for(size_t i = 0; i<link.recorded_pongs;i++){
                    if(link.recent_pongs[i]==false){
                        misses++;
                    }

                }
                too_many_losses = (static_cast<double>(misses) / static_cast<double>(link.recorded_pongs)) > kMaxLossRatio;
            }

            // If any are true, then the link isn't healthy anymore
            link.healthy = !(too_many_consecutive_misses || too_slow || too_many_losses);
        }
        
        // Set it to the other link if it's healthy
        std::size_t other_link = (active_link_ == 0) ? 1:0;
        if(!links_[active_link_].healthy && links_[other_link].healthy){
            active_link_ = other_link;
        }


    }

    // Keep track as to what was the last sequence of the latest packet received
    void FailoverController::on_data_received(std::size_t link_idx, std::uint32_t data_seq){

        // We received the latest packet
        if(max_seen_data_seq_ < data_seq){
            max_seen_data_seq_ = data_seq;

            // If we received the packet from another link, then that means we failed over and are receiving data from the other link
            if(link_idx != active_link_ && links_[link_idx].healthy){
                active_link_ = link_idx;
            }
        }
        
    }

};