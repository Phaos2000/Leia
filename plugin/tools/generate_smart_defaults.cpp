#include "SmartDefaults.h"
#include <cstdio>
#if defined(_MSC_VER)
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 2;
    auto* out=_wfopen(argv[1],L"wb");
#else
int main(int argc,char** argv){
    if(argc!=2)return 2;
    auto* out=std::fopen(argv[1],"wb");
#endif
    if(!out)return 3;
    const bool written=leia::plugin::SmartDefaults::prepare().writeSource(out);
    const int closed=std::fclose(out);
    return written&&closed==0?0:4;
}
