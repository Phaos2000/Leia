#pragma once
#include <mutex>
#include <string>

namespace leia::plugin {
// Non-audio, process-local fallback for VSTGUI Linux's unimplemented
// system clipboard. Never serialized, shared across Leia editor instances
// in the same loaded module, not a substitute for OS clipboard integration.
class EditorClipboard {
public:
    void copy(const std::string& text) {
        std::lock_guard<std::mutex> guard(lock_);
        text_=text;
    }
    std::string paste() {
        std::lock_guard<std::mutex> guard(lock_);
        return text_;
    }
    void clear() {
        std::lock_guard<std::mutex> guard(lock_);
        text_.clear();
    }
private:
    std::mutex lock_;
    std::string text_;
};
inline EditorClipboard& localEditorClipboard(){
    static EditorClipboard clipboard;
    return clipboard;
}
}
