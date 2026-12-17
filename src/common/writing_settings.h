#pragma once
#include "../prediction/suggestion_engine.h"
#include "process_security.h"
#include "background_writer.h"
#include "../prediction/writing.h"
#include <windows.h>
#include <algorithm>
#include <string>

namespace WritingSettings {
inline const wchar_t *Path() {
#ifdef OC_WRITING_TEST
    static const auto path=std::wstring(L"Software\\OpenCorrectWritingTest-")+std::to_wstring(GetCurrentProcessId());
    return path.c_str();
#else
    return L"Software\\CorrettoreItaliano\\Writing";
#endif
}
// Single atomic registry value. Only user-entered rules and two aggregate counters.
struct State {
    DWORD version=1, epoch=0, accepted=0, undone=0;
    wchar_t config[4097]{};
};
inline State Read() {
    State state;
    DWORD size=sizeof(state);
    if (RegGetValueW(HKEY_CURRENT_USER,Path(),L"Settings",RRF_RT_REG_BINARY,nullptr,&state,&size)!=ERROR_SUCCESS ||
        size!=sizeof(state) || state.version!=1 || state.config[4096]) return {};
    return state;
}
inline std::wstring Load() { return Read().config; }
inline bool Enabled() { return (Read().epoch & 1)!=0; }
inline unsigned Accepted() { return Read().accepted; }
inline unsigned Undone() { return Read().undone; }

template<class Change> bool Update(Change change) {
    if (!ProcessSecurity::MayWriteUserFiles()) return false;
    auto lock=ProcessSecurity::OpenLockMutex(L"Local\\OpenCorrectWritingV1");
    if (!lock) return false;
    auto wait=WaitForSingleObject(lock,200);
    bool ok=false;
    if (wait==WAIT_OBJECT_0 || wait==WAIT_ABANDONED) {
        auto state=Read();
        if (change(state))
            ok=RegSetKeyValueW(HKEY_CURRENT_USER,Path(),L"Settings",REG_BINARY,&state,sizeof(state))==ERROR_SUCCESS;
        ReleaseMutex(lock);
    }
    CloseHandle(lock);
    return ok;
}
inline bool Save(std::wstring_view config, bool counts) {
    Writing::Options test;
    if (!Writing::Parse(config,L"",test)) return false;
    return Update([&](State &s){
        std::fill(std::begin(s.config),std::end(s.config),L'\0');
        std::copy(config.begin(),config.end(),s.config);
        s.epoch=((s.epoch+2u)&~1u) | (counts ? 1u : 0u);
        return true;
    });
}
inline bool Reset() {
    return Update([](State &s){ s.epoch+=2; s.accepted=s.undone=0; return true; });
}
inline bool Count(DWORD epoch,bool undo) {
    if (!(epoch&1)) return false;
    return Update([&](State &s){
        if (epoch!=s.epoch) return false;
        auto &value=undo ? s.undone : s.accepted;
        if (value<MAXDWORD) ++value;
        return true;
    });
}
class Session {
    ULONGLONG next=0;
    DWORD epoch=0;
public:
    void Refresh(SuggestionEngine &engine) {
        auto now=GetTickCount64();
        if (now<next) return;
        next=now+1000;
        auto state=Read();
        epoch=state.epoch;
        wchar_t path[MAX_PATH]{};
        auto n=GetModuleFileNameW(nullptr,path,MAX_PATH);
        std::wstring_view app(path,n<MAX_PATH ? n : 0);
        app.remove_prefix(app.find_last_of(L"\\/")+1);
        Writing::Options opts;
        if (!Writing::Parse(state.config,app,opts)) Writing::Parse(L"",app,opts);
        engine.SetWriting(opts);
    }
    void Record(bool undo) const {
        if (epoch&1) BackgroundWriter::Queue([id=epoch,undo]{ Count(id,undo); });
    }
};
}
