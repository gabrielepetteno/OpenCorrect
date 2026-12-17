#pragma once

#define IDD_WRITING 4200
#define IDC_RULES 4201
#define IDC_EXAMPLES 4202
#define IDC_COUNTS 4203
#define IDC_TOTALS 4204
#define IDC_CLEAR_TOTALS 4205
#define IDC_STATUS_TEXT 4206
#define IDD_REVIEW 4210
#define IDC_DRAFT 4211
#define IDC_REPORT 4212
#define IDC_ERASE 4213

#ifndef RC_INVOKED
#include <windows.h>
namespace WritingWindow
{
    void Show(HINSTANCE instance);
    void ShowReview(HINSTANCE instance);
    bool HandleDialogMessage(MSG *message);
}
#endif
