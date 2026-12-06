#pragma once
// Native X11 clipboard for Leia preset text. The owner has an independent,
// unmapped XCB window and serves selection requests off the DAW/UI thread.
#include <xcb/xcb.h>
#include <atomic>
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <poll.h>
#include <string>
#include <thread>

namespace leia::plugin {
namespace x11clipboard {
constexpr size_t maxText=65536;
using Clock=std::chrono::steady_clock;
struct Free { void operator()(void* p) const { std::free(p); } };
template<class T> using Ptr=std::unique_ptr<T,Free>;
struct Session {
    xcb_connection_t* c=nullptr;
    xcb_window_t window=0;
    xcb_atom_t clipboard=0,utf8=0,targets=0,text=0,incr=0,property=0;
    xcb_atom_t atom(const char* name) {
        Ptr<xcb_intern_atom_reply_t> r(xcb_intern_atom_reply(c,
            xcb_intern_atom(c,0,uint16_t(std::strlen(name)),name),nullptr));
        return r?r->atom:0;
    }
    Session() {
        int screen=0;
        c=xcb_connect(nullptr,&screen);
        if(!c||xcb_connection_has_error(c))return;
        auto roots=xcb_setup_roots_iterator(xcb_get_setup(c));
        for(int i=0;i<screen&&roots.rem;++i)xcb_screen_next(&roots);
        if(!roots.rem)return;
        const auto root=roots.data;
        window=xcb_generate_id(c);
        const uint32_t mask=XCB_EVENT_MASK_PROPERTY_CHANGE;
        Ptr<xcb_generic_error_t> err(xcb_request_check(c,xcb_create_window_checked(c,
            XCB_COPY_FROM_PARENT,window,root->root,0,0,1,1,0,XCB_WINDOW_CLASS_INPUT_OUTPUT,
            root->root_visual,XCB_CW_EVENT_MASK,&mask)));
        if(err){window=0;return;}
        clipboard=atom("CLIPBOARD"); utf8=atom("UTF8_STRING"); targets=atom("TARGETS");
        text=atom("TEXT"); incr=atom("INCR"); property=atom("LEIA_CLIPBOARD_TEXT");
    }
    ~Session(){if(c)xcb_disconnect(c);}
    bool good() const {
        return c&&window&&clipboard&&utf8&&targets&&text&&incr&&property&&!xcb_connection_has_error(c);
    }
    xcb_window_t owner() const {
        Ptr<xcb_get_selection_owner_reply_t> r(xcb_get_selection_owner_reply(c,
            xcb_get_selection_owner(c,clipboard),nullptr));
        return r?r->owner:0;
    }
    Ptr<xcb_generic_event_t> next(Clock::time_point deadline) {
        while(good()) {
            if(auto* e=xcb_poll_for_event(c))return Ptr<xcb_generic_event_t>(e);
            const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-Clock::now()).count();
            if(ms<=0)return {};
            pollfd fd{xcb_get_file_descriptor(c),POLLIN,0};
            if(poll(&fd,1,int(ms))<=0)return {};
            if(fd.revents&(POLLHUP|POLLERR|POLLNVAL))return {};
        }
        return {};
    }
    Ptr<xcb_get_property_reply_t> read(bool erase) {
        return Ptr<xcb_get_property_reply_t>(xcb_get_property_reply(c,xcb_get_property(c,erase,
            window,property,XCB_GET_PROPERTY_TYPE_ANY,0,uint32_t((maxText+3)/4)+1),nullptr));
    }
    static bool append(std::string& dest,const xcb_get_property_reply_t& r) {
        const auto size=size_t(xcb_get_property_value_length(&r));
        if(r.format!=8||r.bytes_after||size>maxText-dest.size())return false;
        if(size)dest.append(static_cast<const char*>(xcb_get_property_value(&r)),size);
        return true;
    }
    std::optional<std::string> request(xcb_atom_t target,Clock::time_point until) {
        xcb_delete_property(c,window,property);
        xcb_convert_selection(c,window,clipboard,target,property,XCB_CURRENT_TIME);
        xcb_flush(c);
        while(auto event=next(until)) {
            if((event->response_type&0x7f)!=XCB_SELECTION_NOTIFY)continue;
            const auto& n=*reinterpret_cast<xcb_selection_notify_event_t*>(event.get());
            if(n.requestor!=window||n.selection!=clipboard||n.target!=target)continue;
            if(n.property!=property)return {};
            auto r=read(false); if(!r)return {};
            std::string result;
            if(r->type!=incr) {
                if(!append(result,*r))return {};
                return result;
            }
            // ICCCM incremental transfer, bounded to the preset parser limit.
            if(r->format!=32||xcb_get_property_value_length(r.get())!=4)return {};
            uint32_t advertised=0;std::memcpy(&advertised,xcb_get_property_value(r.get()),4);
            if(advertised>maxText)return {};
            xcb_delete_property(c,window,property);xcb_flush(c);
            while(auto chunkEvent=next(until)) {
                if((chunkEvent->response_type&0x7f)!=XCB_PROPERTY_NOTIFY)continue;
                const auto& p=*reinterpret_cast<xcb_property_notify_event_t*>(chunkEvent.get());
                if(p.window!=window||p.atom!=property||p.state!=XCB_PROPERTY_NEW_VALUE)continue;
                auto chunk=read(true);
                if(!chunk||!append(result,*chunk))return {};
                if(xcb_get_property_value_length(chunk.get())==0)return result;
            }
            return {};
        }
        return {};
    }
};
class Clipboard {
public:
    ~Clipboard(){stop();}
    bool copy(const std::string& value) {
        if(value.size()>maxText)return false;
        std::lock_guard<std::mutex> guard(lifecycle_);
        if(!session_||!session_->good()){
            stop();
            auto next=std::make_unique<Session>();
            if(!next->good())return false;
            session_=std::move(next);
            running_=true;
            try{worker_=std::thread([this]{serve();});}
            catch(...){running_=false;session_.reset();return false;}
        }
        {
            std::lock_guard<std::mutex> guard(payloadMutex_);
            payload_=value;
        }
        auto& s=*session_;
        Ptr<xcb_generic_error_t> error(xcb_request_check(s.c,xcb_set_selection_owner_checked(
            s.c,s.window,s.clipboard,XCB_CURRENT_TIME)));
        return !error&&s.owner()==s.window;
    }
    std::optional<std::string> paste() {
        Session s;
        if(!s.good()||!s.owner())return {};
        const auto until=Clock::now()+std::chrono::milliseconds(600);
        if(auto result=s.request(s.utf8,until))return result;
        return s.request(XCB_ATOM_STRING,until);
    }
private:
    void stop(){
        running_=false;
        if(worker_.joinable())worker_.join();
        session_.reset();
    }
    void serve(){
        auto& s=*session_;
        while(running_&&s.good()){
            auto e=s.next(Clock::now()+std::chrono::milliseconds(50));
            if(!e||(e->response_type&0x7f)!=XCB_SELECTION_REQUEST)continue;
            const auto& req=*reinterpret_cast<xcb_selection_request_event_t*>(e.get());
            xcb_selection_notify_event_t reply{};
            reply.response_type=XCB_SELECTION_NOTIFY;reply.time=req.time;
            reply.requestor=req.requestor;reply.selection=req.selection;reply.target=req.target;
            const auto property=req.property?req.property:req.target;
            if(req.selection==s.clipboard&&req.owner==s.window){
                if(req.target==s.targets){
                    const xcb_atom_t supported[]={s.targets,s.utf8,s.text,XCB_ATOM_STRING};
                    xcb_change_property(s.c,XCB_PROP_MODE_REPLACE,req.requestor,property,
                        XCB_ATOM_ATOM,32,4,supported);
                    reply.property=property;
                }else if(req.target==s.utf8||req.target==s.text||req.target==XCB_ATOM_STRING){
                    std::lock_guard<std::mutex> guard(payloadMutex_);
                    // Presets are UTF-8. Legacy STRING is only provided for ASCII.
                    bool ascii=true;
                    if(req.target==XCB_ATOM_STRING)
                        for(unsigned char c:payload_)if(c>=128){ascii=false;break;}
                    if(ascii){
                        xcb_change_property(s.c,XCB_PROP_MODE_REPLACE,req.requestor,property,
                            req.target==XCB_ATOM_STRING?xcb_atom_t(XCB_ATOM_STRING):s.utf8,8,
                            uint32_t(payload_.size()),payload_.data());
                        reply.property=property;
                    }
                }
            }
            std::array<char,32> wire{}; static_assert(sizeof(reply)<=wire.size());
            std::memcpy(wire.data(),&reply,sizeof(reply));
            xcb_send_event(s.c,0,req.requestor,0,wire.data());
            xcb_flush(s.c);
        }
    }
    std::mutex lifecycle_,payloadMutex_;
    std::string payload_;
    std::unique_ptr<Session> session_;
    std::atomic<bool> running_{false};
    std::thread worker_;
};
}
inline x11clipboard::Clipboard& linuxSystemClipboard(){
    static x11clipboard::Clipboard clipboard;
    return clipboard;
}
}
