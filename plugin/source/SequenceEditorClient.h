#pragma once
#include "SequenceEdit.h"
#include "SequenceCodec.h"
#include "SequencePluginTransport.h"
#include <mutex>
#include <functional>
namespace leia::plugin {
inline constexpr char sequenceRequest[]="Leia.Sequence.Request.1";
inline constexpr char sequenceReply[]="Leia.Sequence.Reply.1";
inline constexpr char sequenceEdit[]="Leia.Sequence.Edit.1";
inline constexpr char sequenceRevisionField[]="revision";
inline constexpr char sequenceDocumentField[]="document";
inline constexpr char sequenceStatusField[]="status";
struct SequenceStatus {
    uint64_t state=0,scope=0,sequence=0,occurrence=0,step=seq::capacity,repeat=0,clock=0,tempoMilli=120000,pending=0;
    bool valid()const noexcept{return state<=2&&scope<=2&&step<=seq::capacity&&repeat<=UINT32_MAX&&clock<=1&&tempoMilli>=1000&&tempoMilli<=1000000&&pending<=1;}
};
static_assert(sizeof(SequenceStatus)==72);
class SequenceStatusBank {
    std::atomic<uint64_t> serial_{0};
    std::array<std::atomic<uint64_t>,9> fields_{};
    SequenceStatus prior_{};
public:
    SequenceStatusBank(){for(auto& f:fields_)f.store(0);fields_[4].store(seq::capacity);fields_[7].store(120000);}
    void publish(const SequenceStatus& s)noexcept {
        if(std::memcmp(&prior_,&s,sizeof(s))==0)return;prior_=s;
        std::array<uint64_t,9> f{};std::memcpy(f.data(),&s,sizeof(s));
        serial_.fetch_add(1);
        for(size_t i=0;i<f.size();++i)fields_[i].store(f[i]);
        serial_.fetch_add(1);
    }
    bool read(SequenceStatus& s)const noexcept{
        std::array<uint64_t,9> f{};
        for(int retry=0;retry<3;++retry){
            const auto a=serial_.load();if(a&1)continue;
            for(size_t i=0;i<f.size();++i)f[i]=fields_[i].load();
            if(a==serial_.load()){std::memcpy(&s,f.data(),sizeof(s));return true;}
        }return false;
    }
};
// Host message callbacks enqueue a validated immutable revision. Only the
// editor's GUI thread adopts it; page/drag geometry is never mutated reentrantly.
struct SequenceEditorClient {
    seq::Document document;
    uint64_t revision=0,update=0;
    SequenceStatus status{};
    std::function<void()> poll;
    std::function<bool(seq::EditCommand)> edit;
    std::function<bool(SequenceCommand)> transport;
private:
    std::mutex lock_;
    std::unique_ptr<seq::Document> pending_;
    uint64_t pendingRevision_=0;
    SequenceStatus pendingStatus_{};
    bool pendingFeedback_=false;
public:
    bool receive(uint64_t rev,const void* bytes,size_t size,const SequenceStatus& feedback){
        if(!rev||!feedback.valid())return false;std::unique_ptr<seq::Document> doc;
        if(size){doc=std::make_unique<seq::Document>();if(!seq::decode(*doc,bytes,size))return false;}
        std::lock_guard<std::mutex> lock(lock_);
        if(rev<pendingRevision_)return true;
        if(doc){pending_=std::move(doc);pendingRevision_=rev;}
        pendingStatus_=feedback;pendingFeedback_=true;return true;
    }
    void take(){
        std::lock_guard<std::mutex> lock(lock_);
        if(pending_&&pendingRevision_>=revision){
            if(document.restore(pending_->state(),pending_->nextId())){revision=pendingRevision_;++update;}
            pending_.reset();
        }
        if(pendingFeedback_){if(std::memcmp(&status,&pendingStatus_,sizeof(status))){status=pendingStatus_;++update;}pendingFeedback_=false;}
    }
    void reset(){
        std::lock_guard<std::mutex> lock(lock_);pending_.reset();pendingRevision_=revision=0;pendingFeedback_=false;status={};++update;
    }
    bool submit(seq::EditCommand command){
        if(!revision||!edit)return false;command.revision=revision;return edit(command);
    }
};
}
