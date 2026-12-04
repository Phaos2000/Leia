#pragma once
// Versioned graph embedded in standalone settings, not in portable presets.
// The parser deliberately distinguishes missing legacy data from corrupt graph
// data, so a damaged graph can never silently fall back to a lossy projection.
#include "ChordBankModel.h"
enum class DesktopGraphRead { Missing, Valid, Invalid };
inline std::string desktopGraphLine(const DesktopChordBank& bank){
    static constexpr char hex[]="0123456789abcdef";
    const auto bytes=bank.encode();
    std::string line="memgraph=";line.reserve(line.size()+bytes.size()*2+1);
    for(uint8_t b:bytes){line+=hex[b>>4];line+=hex[b&15];}
    line+='\n';return line;
}
inline DesktopGraphRead extractDesktopGraph(const std::string& text,
    std::vector<uint8_t>& out,std::string& remaining){
    constexpr size_t maxHex=4u*1024u*1024u;
    std::vector<uint8_t> bytes;std::string rest;bool seen=false;
    auto nibble=[](char c)->int{
        if(c>='0'&&c<='9')return c-'0';
        if(c>='a'&&c<='f')return c-'a'+10;
        if(c>='A'&&c<='F')return c-'A'+10;
        return -1;
    };
    size_t pos=0;
    while(pos<text.size()){
        size_t end=text.find('\n',pos);
        if(end==std::string::npos)end=text.size();
        const size_t next=end<text.size()?end+1:end;
        size_t a=pos,b=end;
        while(a<b&&std::isspace(static_cast<unsigned char>(text[a])))++a;
        while(b>a&&std::isspace(static_cast<unsigned char>(text[b-1])))--b;
        size_t eq=text.find('=',a);
        if(eq>=b)eq=b;
        size_t keyEnd=eq;
        while(keyEnd>a&&std::isspace(static_cast<unsigned char>(text[keyEnd-1])))--keyEnd;
        std::string key=text.substr(a,keyEnd-a);
        for(char& c:key)c=char(std::tolower(static_cast<unsigned char>(c)));
        if(key!="memgraph"){rest.append(text,pos,next-pos);pos=next;continue;}
        if(seen||eq==b)return DesktopGraphRead::Invalid;
        seen=true;a=eq+1;
        while(a<b&&std::isspace(static_cast<unsigned char>(text[a])))++a;
        const size_t n=b-a;
        if(!n||n>maxHex||(n%2))return DesktopGraphRead::Invalid;
        bytes.reserve(n/2);
        for(size_t i=a;i<b;i+=2){
            const int hi=nibble(text[i]),lo=nibble(text[i+1]);
            if(hi<0||lo<0)return DesktopGraphRead::Invalid;
            bytes.push_back(uint8_t((hi<<4)|lo));
        }
        pos=next;
    }
    if(seen){DesktopChordBank check;if(!check.decode(bytes.data(),bytes.size()))return DesktopGraphRead::Invalid;}
    remaining=std::move(rest);out=std::move(bytes);
    return seen?DesktopGraphRead::Valid:DesktopGraphRead::Missing;
}
