// Native X11 cross-process clipboard test: xclip is a test oracle, not a dependency.
#include "../source/LinuxClipboard.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using namespace leia::plugin::x11clipboard;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); return 1; } } while(0)
static std::string read(const char* path) {
    std::ifstream input(path,std::ios::binary);
    return {std::istreambuf_iterator<char>(input),{}};
}
static void write(const char* path,const std::string& text) {
    std::ofstream output(path,std::ios::binary); output.write(text.data(),text.size());
}
int main() {
    Clipboard clipboard;
    const std::string first="LEIA PRESET\nUTF-8: \xc3\xa9 \xe2\x99\xab\n";
    CHECK(clipboard.copy(first));
    CHECK(clipboard.paste()==first);
    CHECK(std::system("timeout 3 xclip -selection clipboard -o -target UTF8_STRING > copied.txt")==0);
    CHECK(read("copied.txt")==first);
    std::puts("PASS Leia native X11 ownership and external UTF8 clipboard read");
    std::string large(maxText,'x');large.replace(0,first.size(),first);
    CHECK(clipboard.copy(large));
    CHECK(std::system("timeout 3 xclip -selection clipboard -o -target UTF8_STRING > copied.txt")==0);
    CHECK(read("copied.txt")==large);
    CHECK(!clipboard.copy(large+"x"));
    CHECK(clipboard.paste()==large);
    std::puts("PASS exact 64KiB clipboard transfer and oversized copy rejection");
    const std::string external="EXTERNAL CLIPBOARD\n"+first;
    write("external.txt",external);
    CHECK(std::system("timeout 3 xclip -selection clipboard -in -target UTF8_STRING -loops 1 external.txt")==0);
    CHECK(clipboard.paste()==external);
    write("external.txt",large);
    CHECK(std::system("timeout 3 xclip -selection clipboard -in -target UTF8_STRING -loops 1 external.txt")==0);
    CHECK(clipboard.paste()==large);
    std::puts("PASS native paste from independent external owner, including maximum preset size");
    CHECK(clipboard.copy(first));
    CHECK(clipboard.paste()==first);
    std::puts("PASS ownership reacquisition after external replacement");
    return 0;
}
