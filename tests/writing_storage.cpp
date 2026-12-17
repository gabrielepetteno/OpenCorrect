#include "../src/common/writing_settings.h"
#include <iostream>

int main() {
    using namespace WritingSettings;
    HKEY key=nullptr;
    DWORD result=0;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, Path(), 0, nullptr, REG_OPTION_VOLATILE, KEY_WRITE, nullptr,
        &key,&result)!=ERROR_SUCCESS || result!=REG_CREATED_NEW_KEY) return 2;
    RegCloseKey(key);
    bool ok=!Enabled() && !Accepted() && !Undone() && !Save(L"@app=bad",true)
        && Save(L"-ripetizione",true) && Enabled() && Load()==L"-ripetizione";
    auto epoch=Read().epoch;
    ok=ok && Count(epoch,false) && Count(epoch,true) && Accepted()==1 && Undone()==1
        && Reset() && !Accepted() && !Undone() && !Count(epoch,false) && Load()==L"-ripetizione";
    ok=ok && Save(L"",false) && !Enabled() && !Count(Read().epoch,true) && !Undone();
    if (RegDeleteKeyW(HKEY_CURRENT_USER,Path())!=ERROR_SUCCESS) return 3;
    std::cout << (ok ? "PASS" : "FAIL") << " volatile preferences, opt-in, reset, stale writes\n";
    return ok ? 0 : 1;
}
