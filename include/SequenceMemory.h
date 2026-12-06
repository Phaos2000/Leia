#pragma once
#include "SequenceEdit.h"
#include "SequenceCodec.h"
namespace leia::seq {
// Standalone sketch is a projection of the same authored document as VST.
// Keep legacy cursor/page semantics and use one history for MAIN and SEQ.
class SequenceMemory : public ChordMemory {
    Document doc_;
    inline static uint64_t serial_=1;
    uint64_t generation_=1;
    mutable uint64_t cachedGeneration_=0;
    mutable bool cachedWrap_=true;
    mutable std::string cachedSave_;
    Id id()const{return doc_.state().edit;}
    void before(){doc_.setMainCursor(uint64_t(cursor()+1));}
    void project(int pos,int page){
        const auto* s=doc_.state().find(id());
        std::vector<MemoryItem> v;v.reserve(s->steps.size());
        for(const auto& step:s->steps)v.push_back(step.chord.memory());
        setSequenceProjection(std::move(v),pos,page,doc_.canUndo(),doc_.canRedo());
        doc_.setMainCursor(uint64_t(cursor()+1));generation_=++serial_;
    }
public:
    const Document& document()const{return doc_;}
    uint64_t generation()const{return generation_;}
    SequenceMemory(){project(-1,0);}
    SequenceMemory& operator=(const ChordMemory& m){
        Document d;if(d.importLegacy(m)){doc_=std::move(d);setWrap(m.wrap());project(m.cursor(),m.page());}return *this;
    }
    int store(const MemoryItem& m){if(!m.valid())return -1;before();if(!doc_.append(id(),Chord::fromMemory(m)))return -1;project(size(),page());return cursor();}
    bool insert(int i,const MemoryItem& m){if(i<0||i>size()||!m.valid())return false;before();if(!doc_.drop(id(),i,Chord::fromMemory(m),Document::Drop::Insert,doc_.revision()))return false;project(cursor()+(cursor()>=i),i/kCells);return true;}
    bool replace(int i,const MemoryItem& m){if(!at(i)||!m.valid()||*at(i)==m)return false;before();if(!doc_.drop(id(),i,Chord::fromMemory(m),Document::Drop::Replace,doc_.revision()))return false;project(cursor(),page());return true;}
    bool remove(int i){if(!at(i))return false;before();if(!doc_.clear(id(),i,true))return false;project(cursor()-(cursor()>=i),page());return true;}
    bool move(int from,int to){if(!at(from)||!at(to)||from==to)return false;before();if(!doc_.moveStep(id(),from,to,doc_.revision()))return false;int c=cursor();if(c==from)c=to;else if(from<to&&c>from&&c<=to)--c;else if(to<from&&c>=to&&c<from)++c;project(c,to/kCells);return true;}
    bool clear(){before();if(!doc_.clearAll(id()))return false;project(-1,0);return true;}
    bool undo(){before();if(!doc_.undo())return false;int c=int(doc_.state().mainCursor)-1;project(c,c<0?page():c/kCells);return true;}
    bool redo(){before();if(!doc_.redo())return false;int c=int(doc_.state().mainCursor)-1;project(c,c<0?page():c/kCells);return true;}
    bool editCommand(EditCommand cmd,uint64_t expected){
        if(expected!=generation_)return false;before();const auto old=id();
        cmd.revision=doc_.revision();const auto action=static_cast<EditAction>(cmd.action);
        if(action==EditAction::Undo)return undo();if(action==EditAction::Redo)return redo();
        if(!applyEdit(doc_,cmd))return false;
        int c=cursor(),p=page();
        if(old!=id()){c=-1;p=0;}
        else if(cmd.id==id()){
            if(action==EditAction::RemoveStep&&c>=int(cmd.index))--c;
            if(action==EditAction::InsertRest&&c>=int(cmd.index))++c;
            if(action==EditAction::MoveStep){int f=int(cmd.index),t=int(cmd.a);if(c==f)c=t;else if(f<t&&c>f&&c<=t)--c;else if(t<f&&c>=t&&c<f)++c;}
        }
        project(c,p);return true;
    }
    std::string saveLines()const {
        if(cachedGeneration_==generation_&&cachedWrap_==wrap())return cachedSave_;
        std::string out="# Chord memory and native sequencer\nmemwrap="+std::string(wrap()?"on":"off")+"\n";
        // Legacy-compatible projection; explicit rests live only in versioned payload.
        for(auto& m:items())if(m.valid())out+="memitem="+itemValue(m)+"\n";
        out+="memseq=";const auto data=encode(doc_);constexpr char hex[]="0123456789abcdef";
        for(auto b:data){out+=hex[b>>4];out+=hex[b&15];}out+='\n';cachedGeneration_=generation_;cachedWrap_=wrap();cachedSave_=std::move(out);return cachedSave_;
    }
    unsigned loadText(const std::string& text) {
        std::string legacy,hex;bool found=false;size_t start=0;
        while(start<text.size()){
            auto end=text.find('\n',start);if(end==std::string::npos)end=text.size();auto line=text.substr(start,end-start);start=end+1;
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            if(line.rfind("memseq=",0)==0){if(found)return 1;found=true;hex=line.substr(7);}
            else legacy+=line+'\n';
        }
        ChordMemory old;unsigned bad=old.loadText(legacy);Document d;
        if(found){
            if(hex.empty()||hex.size()%2)return bad+1;
            auto digit=[](char c)->int{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;};
            std::vector<uint8_t> bytes;bytes.reserve(hex.size()/2);
            for(size_t i=0;i<hex.size();i+=2){int a=digit(hex[i]),b=digit(hex[i+1]);if(a<0||b<0)return bad+1;bytes.push_back(uint8_t((a<<4)|b));}
            if(!decode(d,bytes.data(),bytes.size()))return bad+1;
        }else if(!d.importLegacy(old))return bad+1;
        doc_=std::move(d);setWrap(old.wrap());project(-1,0);return bad;
    }
};
}
