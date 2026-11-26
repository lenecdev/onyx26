#pragma once
#include "game_api.hpp"
#include "onyx/jni.hpp"
#include <chrono>
#include <vector>

namespace onyx::gameplay {









class PacketHold {
    struct Held { Ref packet, listener; bool flush{}; };
    std::vector<Held> held_;
    Ref connection_, listener_;
    bool holding_{}, flushing_{};
    std::chrono::steady_clock::time_point armed_{};


    static constexpr std::chrono::milliseconds failsafe{329};
public:
    bool holding() const {return holding_;}
    size_t size() const {return held_.size();}


    bool flushing() const {return flushing_;}
    bool expired() const {return holding_ && std::chrono::steady_clock::now()-armed_>=failsafe;}
    void arm(Api& g) {
        flush(g);
        auto listener=g.call("connection");
        if(!listener)return;
        listener_.reset(g.env,listener);
        holding_=true;armed_=std::chrono::steady_clock::now();
    }





    bool capture(Api& g,jobject connection,jobject packet,jobject listener,bool flushArg,bool decline=false) {
        if(flushing_ || !holding_ || !connection)return false;

        if(!connection_.value)connection_.reset(g.env,connection);
        else if(!g.same(connection,connection_)) {flush(g);return false;}
        if(decline || held_.size()>=256 || expired()) {flush(g);return false;}
        Held item;item.flush=flushArg;
        item.packet.reset(g.env,packet);
        try {item.listener.reset(g.env,listener);}
        catch(...) {item.packet.reset(g.env);throw;}
        try {held_.push_back(std::move(item));}
        catch(...) {item.packet.reset(g.env);item.listener.reset(g.env);throw;}
        return true;
    }
    void flush(Api& g) {
        holding_=false;
        if(held_.empty()) {connection_.reset(g.env);listener_.reset(g.env);return;}
        auto batch=std::move(held_);held_.clear();
        const auto release=[&] {
            for(auto& item:batch) {item.packet.reset(g.env);item.listener.reset(g.env);}
            connection_.reset(g.env);listener_.reset(g.env);
        };

        if(!connection_.value || !listener_.value || !g.same(listener_,g.call("connection"))) {release();return;}
        if(!g.call<bool>("gameListener",listener_.value)) {release();return;}
        flushing_=true;
        try {
            for(size_t i=0;i<batch.size();++i) {
                LocalFrame frame(g.env,32);
                if(!frame) {check(g.env);throw std::runtime_error("JNI local frame failed");}


                g.call<void>("scSendHeld",connection_.value,batch[i].packet.value,batch[i].listener.value,
                             i+1==batch.size() || batch[i].flush);
            }
        } catch(...) {flushing_=false;release();throw;}
        flushing_=false;release();
    }


    void drop(JNIEnv* env) {
        holding_=flushing_=false;
        for(auto& item:held_) {item.packet.reset(env);item.listener.reset(env);}
        held_.clear();connection_.reset(env);listener_.reset(env);
    }
};
}
