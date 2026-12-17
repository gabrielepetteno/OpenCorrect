// Use the same dialog procedures and resources without displaying a window,
// registering an input method or writing to the user's real preferences.
#include "../src/tray/writing_window.cpp"
#include <iostream>

int main() {
    HINSTANCE module=GetModuleHandleW(nullptr);
    HWND form=CreateDialogW(module,MAKEINTRESOURCEW(IDD_WRITING),nullptr,Dialog);
    if (!form) return 1;
    bool ok=true;
    auto verify=[&](bool result,int line){ if (!result) { std::cerr << "FAIL dialog check line " << line << '\n'; ok=false; } };
    verify(SendDlgItemMessageW(form,IDC_RULES,EM_GETLIMITTEXT,0,0)==4096 &&
            !Counts(form) && !ReadText(form,IDC_EXAMPLES).empty(), __LINE__);
    DestroyWindow(form);
    HWND review=CreateDialogW(module,MAKEINTRESOURCEW(IDD_REVIEW),nullptr,ReviewDialog);
    if (!review) return 2;
    verify(!IsWindowVisible(review) && !IsWindowEnabled(GetDlgItem(review,IDOK)) &&
        SendDlgItemMessageW(review,IDC_DRAFT,EM_GETLIMITTEXT,0,0)==16000, __LINE__);
    // WM_SETTEXT bypasses EN_CHANGE in multiline EDIT. Exercise actual character input.
    HWND draft=GetDlgItem(review,IDC_DRAFT);
    for (auto c : std::wstring_view(L"In data odierna devo effettuare una verifica."))
        SendMessageW(draft,WM_CHAR,c,1);
    verify(IsWindowEnabled(GetDlgItem(review,IDOK)), __LINE__);
    SendMessageW(review,WM_COMMAND,IDOK,0);
    verify(ReadText(review,IDC_REPORT).find(L"verificare")!=std::wstring::npos, __LINE__);
    SendMessageW(draft,WM_CHAR,L'A',1);
    verify(ReadText(review,IDC_REPORT).empty(), __LINE__);
    SendMessageW(review,WM_COMMAND,IDC_ERASE,0);
    verify(ReadText(review,IDC_DRAFT).empty() && ReadText(review,IDC_REPORT).empty(), __LINE__);
    verify(!IsWindowEnabled(GetDlgItem(review,IDOK)), __LINE__);
    SendMessageW(review,WM_CLOSE,0,0);
    verify(!IsWindow(review), __LINE__);
    std::cout << (ok ? "PASS" : "FAIL") << " hidden writing and review dialogs, limits, analysis, draft reset and close\n";
    return ok ? 0 : 3;
}
