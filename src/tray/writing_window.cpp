#include "writing_window.h"
#include "tray_icon.h"
#include "../common/writing_settings.h"
#include "../prediction/writing.h"

#include <string>

namespace
{
    HWND window = nullptr;
    HWND reviewWindow = nullptr;
    constexpr wchar_t title[] = L"Scrittura italiana";

    std::wstring ReadText(HWND dialog, int field)
    {
        HWND edit = GetDlgItem(dialog, field);
        std::wstring result(GetWindowTextLengthW(edit) + 1, L'\0');
        const int length = GetWindowTextW(edit, result.data(), static_cast<int>(result.size()));
        result.resize(length);
        return result;
    }

    std::wstring Lines(std::wstring_view value)
    {
        std::wstring result;
        for (auto c : value)
        {
            if (c == L'\n' && !result.ends_with(L'\r')) result += L'\r';
            result += c;
        }
        return result;
    }

    void Totals(HWND dialog)
    {
        auto summary = L"Correzioni applicate " + std::to_wstring(WritingSettings::Accepted()) +
            L"     Annullamenti " + std::to_wstring(WritingSettings::Undone());
        SetDlgItemTextW(dialog, IDC_TOTALS, summary.c_str());
    }

    bool Counts(HWND dialog)
    {
        return IsDlgButtonChecked(dialog, IDC_COUNTS) == BST_CHECKED;
    }

    bool Dirty(HWND dialog)
    {
        return SendDlgItemMessageW(dialog, IDC_RULES, EM_GETMODIFY, 0, 0) != 0 ||
            Counts(dialog) != WritingSettings::Enabled();
    }

    void Close(HWND dialog)
    {
        if (Dirty(dialog) && MessageBoxW(dialog, L"Chiudere senza salvare le modifiche?", title,
                MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
            return;
        DestroyWindow(dialog);
    }

    INT_PTR CALLBACK ReviewDialog(HWND dialog, UINT message, WPARAM wParam, LPARAM)
    {
        switch (message)
        {
        case WM_INITDIALOG:
            SendDlgItemMessageW(dialog, IDC_DRAFT, EM_SETLIMITTEXT, 16000, 0);
            EnableWindow(GetDlgItem(dialog, IDOK), FALSE);
            return TRUE;
        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
            case IDC_DRAFT:
                if (HIWORD(wParam) == EN_CHANGE)
                {
                    SetDlgItemTextW(dialog, IDC_REPORT, L"");
                    EnableWindow(GetDlgItem(dialog, IDOK), GetWindowTextLengthW(GetDlgItem(dialog, IDC_DRAFT)) > 0);
                }
                if (HIWORD(wParam) == EN_MAXTEXT)
                    MessageBoxW(dialog, L"Limite di 16.000 caratteri raggiunto. Controlla la fine del testo.",
                        title, MB_ICONWARNING);
                return TRUE;
            case IDOK:
            {
                auto report = Writing::Review(ReadText(dialog, IDC_DRAFT));
                SetDlgItemTextW(dialog, IDC_REPORT, Lines(report).c_str());
                SetFocus(GetDlgItem(dialog, IDC_REPORT));
                SendDlgItemMessageW(dialog, IDC_REPORT, EM_SETSEL, 0, 0);
                SendDlgItemMessageW(dialog, IDC_REPORT, EM_SCROLLCARET, 0, 0);
                return TRUE;
            }
            case IDC_ERASE:
                SetDlgItemTextW(dialog, IDC_DRAFT, L"");
                EnableWindow(GetDlgItem(dialog, IDOK), FALSE);
                SetDlgItemTextW(dialog, IDC_REPORT, L"");
                SetFocus(GetDlgItem(dialog, IDC_DRAFT));
                return TRUE;
            case IDCANCEL:
                DestroyWindow(dialog);
                return TRUE;
            }
            break;
        case WM_CLOSE:
            DestroyWindow(dialog);
            return TRUE;
        case WM_NCDESTROY:
            reviewWindow = nullptr;
            break;
        }
        return FALSE;
    }

    INT_PTR CALLBACK Dialog(HWND dialog, UINT message, WPARAM wParam, LPARAM)
    {
        switch (message)
        {
        case WM_INITDIALOG:
        {
            SendDlgItemMessageW(dialog, IDC_RULES, EM_SETLIMITTEXT, 4096, 0);
            SetDlgItemTextW(dialog, IDC_RULES, Lines(WritingSettings::Load()).c_str());
            SetDlgItemTextW(dialog, IDC_EXAMPLES, Lines(Writing::Help()).c_str());
            CheckDlgButton(dialog, IDC_COUNTS, WritingSettings::Enabled() ? BST_CHECKED : BST_UNCHECKED);
            Totals(dialog);
            return TRUE;
        }
        case WM_ACTIVATE:
            if (LOWORD(wParam) != WA_INACTIVE) Totals(dialog);
            return FALSE;
        case WM_COMMAND:
            switch (LOWORD(wParam))
            {
            case IDC_RULES:
                if (HIWORD(wParam) == EN_MAXTEXT)
                    MessageBoxW(dialog, L"Limite di 4096 caratteri raggiunto. Controlla l’ultima riga prima di salvare.",
                        title, MB_ICONWARNING);
                if (HIWORD(wParam) == EN_CHANGE)
                    SetDlgItemTextW(dialog, IDC_STATUS_TEXT, L"");
                return TRUE;
            case IDC_COUNTS:
                SetDlgItemTextW(dialog, IDC_STATUS_TEXT, L"");
                return TRUE;
            case IDOK:
            {
                auto rules = ReadText(dialog, IDC_RULES);
                Writing::Options options;
                if (!Writing::Parse(rules, L"", options))
                {
                    MessageBoxW(dialog, L"Controlla il formato delle regole. Inserisci una sola regola per riga come negli esempi.",
                        title, MB_ICONWARNING);
                    SetFocus(GetDlgItem(dialog, IDC_RULES));
                }
                else if (!WritingSettings::Save(rules, Counts(dialog)))
                    MessageBoxW(dialog, L"Impossibile salvare le impostazioni locali.", title, MB_ICONERROR);
                else
                {
                    SendDlgItemMessageW(dialog, IDC_RULES, EM_SETMODIFY, FALSE, 0);
                    SetDlgItemTextW(dialog, IDC_STATUS_TEXT, L"Impostazioni salvate sul PC.");
                    Totals(dialog);
                }
                return TRUE;
            }
            case IDC_CLEAR_TOTALS:
                if (MessageBoxW(dialog, L"Azzerare i due contatori su questo PC?", title,
                        MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES)
                {
                    if (!WritingSettings::Reset())
                        MessageBoxW(dialog, L"Impossibile azzerare i contatori.", title, MB_ICONERROR);
                    Totals(dialog);
                }
                return TRUE;
            case IDCANCEL:
                Close(dialog);
                return TRUE;
            }
            break;
        case WM_CLOSE:
            Close(dialog);
            return TRUE;
        case WM_NCDESTROY:
            window = nullptr;
            break;
        }
        return FALSE;
    }
}

namespace WritingWindow
{
    static void Open(HINSTANCE instance, HWND &target, int resource, DLGPROC procedure)
    {
        if (!target)
            target = CreateDialogParamW(instance, MAKEINTRESOURCEW(resource), nullptr, procedure, 0);
        if (!target)
        {
            MessageBoxW(nullptr, L"Impossibile aprire la finestra di scrittura.", title, MB_ICONERROR);
            return;
        }
        auto icon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_OPENCORRECT));
        SendMessageW(target, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        ShowWindow(target, IsIconic(target) ? SW_RESTORE : SW_SHOW);
        SetForegroundWindow(target);
    }

    void Show(HINSTANCE instance)
    {
        Open(instance, window, IDD_WRITING, Dialog);
    }

    void ShowReview(HINSTANCE instance)
    {
        Open(instance, reviewWindow, IDD_REVIEW, ReviewDialog);
    }

    bool HandleDialogMessage(MSG *message)
    {
        return (window && IsDialogMessageW(window, message)) ||
               (reviewWindow && IsDialogMessageW(reviewWindow, message));
    }
}
