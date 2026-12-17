#include "settings_window.h"
#include "open_apps.h"
#include "tray_commands.h"
#include "tray_icon.h"
#include "tray_text.h"
#include "updater.h"
#include "../common/diagnostics.h"
#include "../common/highlight_colors.h"
#include "../common/language_state.h"
#include "tray_languages.h"
#include "../common/learned_words_file.h"
#include "../common/product.h"
#include "../common/typing_memory.h"
#include "../prediction/text_shortcuts.h"

#include <windows.h>
#include <commctrl.h>
#include <windowsx.h>
#include <algorithm>
#include <objidl.h>
#include <gdiplus.h>
#include <imm.h>
#include <shellscalingapi.h>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using namespace TrayCommands;

namespace
{
    using TrayText::Pick;

    enum Page
    {
        kGeneral,
        kLanguage,
        kAppearance,
        kKeys,
        kShortcuts,
        kApps,
        kWords,
        kUpdates,
        kDiagnostics,
        kPageCount,
    };

    // Child control IDs (WM_COMMAND from the window's own controls).
    enum ControlId
    {
        kIdNav = 100,
        kIdEnabled,
        kIdAutoStart,
        kIdShowPopup,
        kIdMobile,
        kIdGuide,
        kIdAutoDetect,
        kIdLanguage,
        kIdStrong, kIdTheme, kIdOpacity, kIdSize, kIdPreview,
        kIdApps,
        kIdWords,
        kIdForget,
        kIdForgetAll,
        kIdCheckUpdates,
        kIdUpdateNow,
        kIdDiagnostics,
        kIdDiagnosticsOpen,
        kIdDiagnosticsFolder,
        kIdDiagnosticsClear,
        kIdKeysReset,
        kIdAppsSort,
        kIdWordsSort,
        kIdShortcutsOn,
        kIdShortcutList,
        kIdShortcutTyped,
        kIdShortcutExpansion,
        kIdShortcutAdd,
        kIdShortcutRemove,
        kIdShortcutRestore,
        kIdAdaptive = 180, kIdResetMemory, kIdSequences, kIdTab,
        kIdSwatchBase = 200,
        kIdKeyFieldBase = 300,
        kIdWrittenBase = 400,
    };

    // Sizes in pixels at 96 DPI.
    constexpr int kClientWidth = 780;
    constexpr int kClientHeight = 520;
    constexpr int kNavWidth = 220;
    constexpr int kContentLeft = kNavWidth + 28;
    constexpr int kContentWidth = kClientWidth - kContentLeft - 28;
    constexpr int kRowHeight = 66;
    constexpr int kToggleWidth = 44;
    constexpr int kToggleHeight = 22;
    constexpr int kSwatch = 40;

    const COLORREF kNavBackground = RGB(243, 243, 243);
    const COLORREF kSecondaryText = RGB(96, 96, 104);
    const COLORREF kAccent = RGB(0, 103, 192);

    struct Placed
    {
        HWND hwnd;
        int page; // -1: every page
    };

    HWND g_window = nullptr;
    HWND g_nav = nullptr;
    HWND g_title = nullptr;
    SettingsWindow::Hooks g_hooks;
    int g_page = kGeneral;
    UINT g_dpi = 96;
    HFONT g_font = nullptr;
    HFONT g_smallFont = nullptr;
    HFONT g_titleFont = nullptr;
    HBRUSH g_whiteBrush = nullptr;
    HBRUSH g_navBrush = nullptr;
    std::vector<Placed> g_controls;
    std::vector<HWND> g_secondary; // statics drawn in the gray of secondary text

    // The controls with a state to keep current.
    HWND g_enabled, g_enabledSub, g_autoStart, g_showPopup, g_guide;
    HWND g_autoDetect, g_language, g_languageSub, g_languageNote;
    // "I write in": a check box per language, in TrayLanguages::InOrder.
    HWND g_writtenLabel, g_written[LanguageState::kLanguageCount];
    std::array<LanguageState::Language, LanguageState::kLanguageCount> g_writtenOrder;
    // The drop-down's languages, in its order: the ones written.
    std::vector<LanguageState::Language> g_languageChoices;
    HWND g_styleFields[3], g_styleLabels[3], g_preview;
    HWND g_colorLabel, g_colorName, g_strong, g_swatches[HighlightColors::kCount];
    HWND g_appsNote, g_apps, g_appsSortLabel, g_appsSort;
    HWND g_wordsNote, g_words, g_wordsEmpty, g_forget, g_forgetAll, g_wordsSortLabel, g_wordsSort;
    HWND g_shortcutList, g_shortcutTyped, g_shortcutExpansion, g_shortcutAdd, g_shortcutRemove, g_shortcutRestore,
        g_shortcutMessage;

    // The Shortcuts page: one list, the user's own first, then the shipped
    // ones of both languages (text_shortcuts.h), minus those the user
    // removed. Checked rows are removed with "Remove"; a removed shipped
    // one is only marked in the user's file, "Restore" brings them back.
    struct ListedShortcut
    {
        std::wstring typed;
        std::wstring expansion;
        int kind; // 0 own, 1 shipped German, 2 shipped English, 3 shipped Spanish
    };
    std::vector<ListedShortcut> g_listedShortcuts;
    std::vector<size_t> g_checkedShortcuts; // indices into g_listedShortcuts

    // How the two lists are sorted, remembered for the next time: newest
    // first or A to Z (the drop-down's two entries, in this order).
    enum class SortOrder : DWORD { Newest = 0, Alphabetical = 1 };
    constexpr wchar_t kSortKeyPath[] = L"Software\\CorrettoreItaliano";
    constexpr wchar_t kSortAppsValue[] = L"SortExcludedApps";
    constexpr wchar_t kSortWordsValue[] = L"SortLearnedWords";

    SortOrder ReadSortOrder(const wchar_t *value, SortOrder fallback)
    {
        DWORD data = 0;
        DWORD size = sizeof(data);
        if (RegGetValueW(HKEY_CURRENT_USER, kSortKeyPath, value, RRF_RT_REG_DWORD, nullptr, &data, &size) != ERROR_SUCCESS)
            return fallback;
        return data == 1 ? SortOrder::Alphabetical : SortOrder::Newest;
    }

    void WriteSortOrder(const wchar_t *value, SortOrder order)
    {
        DWORD data = static_cast<DWORD>(order);
        RegSetKeyValueW(HKEY_CURRENT_USER, kSortKeyPath, value, REG_DWORD, &data, sizeof(data));
    }

    // Alphabetical as people read it: case and umlauts as the user's
    // language sorts them ("Ärger" next to "Arbeit", not after "Z").
    bool AlphabeticallyBefore(const std::wstring &a, const std::wstring &b)
    {
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, LINGUISTIC_IGNORECASE, a.c_str(), static_cast<int>(a.size()),
            b.c_str(), static_cast<int>(b.size()), nullptr, nullptr, 0) == CSTR_LESS_THAN;
    }
    HWND g_checkUpdates, g_updateNow, g_updateStatus, g_version;
    HWND g_diagnostics, g_diagnosticsOpen, g_diagnosticsFolder, g_diagnosticsClear;
    // Each row's title and subtitle, for the layout: {title, subtitle, control}.
    struct Row
    {
        HWND title;
        HWND sub;
        HWND control;
    };
    HWND g_resetMemory = nullptr;
    Row g_rowTab, g_rowSequences, g_rowAdaptive, g_rowMobile, g_rowEnabled, g_rowAutoStart, g_rowShowPopup, g_rowAutoDetect, g_rowLanguage, g_rowStrong, g_rowCheckUpdates,
        g_rowDiagnostics, g_rowShortcuts;

    // The Keys page: a field per key (KeyFieldProc), the first one Space's,
    // which can't be changed (action Count). Clicked, a field records the
    // next key pressed (g_recording, its index).
    struct KeyField
    {
        HWND title;
        HWND field;
        Shortcuts::Action action;
    };
    constexpr int kKeyFieldCount = 5;
    KeyField g_keyFields[kKeyFieldCount];
    HWND g_keysNote, g_keysMessage, g_keysReset;
    bool g_keysMessageIsError = false;
    int g_recording = -1;
    // While recording: the modifiers pressed so far, and whether a key
    // other than one modifier came (no tap then).
    UINT g_recordModifier = 0;
    bool g_recordOnlyModifier = false;
    const wchar_t kKeyFieldClass[] = L"CorrettoreItalianoKeyField";
    LRESULT CALLBACK KeyFieldProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    // Opened for SaveScreenshots: off screen, never activated.
    bool g_offScreen = false;
    std::vector<AppExclusions::App> g_listedApps;
    std::vector<std::wstring> g_listedWords;
    // The words checked to forget; kept by word, so a check survives the
    // list being filled again (a word learned in an app meanwhile).
    std::vector<std::wstring> g_checkedWords;
    bool g_filling = false;

    int Scale(int value)
    {
        return MulDiv(value, static_cast<int>(g_dpi), 96);
    }

    const wchar_t *ColorName(int index)
    {
        static const wchar_t *const kGerman[] = { L"Wei\x00DF", L"Blau", L"Gr\x00FCn", L"Gelb", L"Orange", L"Lila",
            L"Windows-Akzentfarbe" };
        static_assert(sizeof(kGerman) / sizeof(kGerman[0]) == HighlightColors::kCount, "a name per color");
        static constexpr const wchar_t *kItalian[] = {L"Automatico", L"Blu", L"Verde", L"Giallo",
            L"Arancione", L"Viola", L"Colore principale di Windows"};
        static_assert(std::size(kItalian) == HighlightColors::kCount);
        if (TrayText::Italian()) return kItalian[index];
        return TrayText::German() ? kGerman[index] : HighlightColors::kPresets[index].name;
    }

    const wchar_t *PageName(int page)
    {
        switch (page)
        {
        case kGeneral: return Pick(L"General", L"Allgemein", L"Generale");
        case kLanguage: return Pick(L"Language", L"Sprache", L"Lingua");
        case kAppearance: return L"Barra suggerimenti";
        case kKeys: return Pick(L"Keys", L"Tasten", L"Tasti");
        case kShortcuts: return Pick(L"Shortcuts", L"K\x00FCrzel", L"Scorciatoie");
        case kApps: return Pick(L"Excluded apps", L"Ausgeschlossene Apps", L"App escluse");
        case kWords: return Pick(L"Learned words", L"Gelernte W\x00F6rter", L"Parole apprese");
        case kUpdates: return Pick(L"Updates", L"Updates", L"Aggiornamenti");
        default: return Pick(L"Diagnostics", L"Diagnose", L"Diagnostica");
        }
    }

    bool PageExists(int page)
    {
        if (page == kDiagnostics)
            return Diagnostics::IsAvailableInThisBuild();
        if (page == kUpdates)
            return Updater::IsAvailableInThisBuild();
        return true;
    }

    void MakeFonts()
    {
        for (HFONT *font : { &g_font, &g_smallFont, &g_titleFont })
        {
            if (*font != nullptr)
                DeleteObject(*font);
        }
        NONCLIENTMETRICSW metrics{};
        metrics.cbSize = sizeof(metrics);
        SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, g_dpi);
        LOGFONTW base = metrics.lfMessageFont;
        base.lfHeight = -Scale(14);
        g_font = CreateFontIndirectW(&base);
        LOGFONTW smallFont = base;
        smallFont.lfHeight = -Scale(12);
        g_smallFont = CreateFontIndirectW(&smallFont);
        LOGFONTW title = base;
        title.lfHeight = -Scale(22);
        title.lfWeight = FW_SEMIBOLD;
        g_titleFont = CreateFontIndirectW(&title);
    }

    HWND Add(int page, const wchar_t *className, const wchar_t *text, DWORD style, int id = 0, DWORD exStyle = 0)
    {
        HWND hwnd = CreateWindowExW(exStyle, className, text, WS_CHILD | style, 0, 0, 10, 10, g_window,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
        g_controls.push_back({ hwnd, page });
        return hwnd;
    }

    HWND Label(int page, const wchar_t *text, bool secondary = false)
    {
        HWND hwnd = Add(page, L"STATIC", text, SS_LEFT | SS_NOPREFIX);
        if (secondary)
            g_secondary.push_back(hwnd);
        return hwnd;
    }

    // A switch: an owner-drawn button whose state is in its user data.
    HWND Toggle(int page, int id, const wchar_t *name)
    {
        return Add(page, L"BUTTON", name, BS_OWNERDRAW | WS_TABSTOP, id);
    }

    Row MakeRow(int page, int id, const wchar_t *title, const wchar_t *sub)
    {
        Row row;
        row.title = Label(page, title);
        row.sub = Label(page, sub, true);
        row.control = Toggle(page, id, title);
        return row;
    }

    HWND Button(int page, int id, const wchar_t *text)
    {
        return Add(page, L"BUTTON", text, BS_PUSHBUTTON | WS_TABSTOP, id);
    }

    // "Sort:", right-aligned next to the drop-down.
    HWND SortLabel(int page)
    {
        HWND hwnd = Add(page, L"STATIC", Pick(L"Sort:", L"Sortieren:", L"Ordina per"), SS_RIGHT | SS_NOPREFIX);
        g_secondary.push_back(hwnd);
        return hwnd;
    }

    // "Newest first" / "A to Z", in SortOrder's order.
    HWND SortDropDown(int page, int id)
    {
        HWND box = Add(page, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, id);
        SendMessageW(box, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Pick(L"Newest first", L"Neueste zuerst", L"Pi\u00f9 recenti")));
        SendMessageW(box, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Pick(L"A to Z", L"A bis Z", L"Dalla A alla Z")));
        return box;
    }

    void SetToggle(HWND toggle, bool on, bool enabled = true)
    {
        SetWindowLongPtrW(toggle, GWLP_USERDATA, on ? 1 : 0);
        EnableWindow(toggle, enabled);
        InvalidateRect(toggle, nullptr, FALSE);
    }

    bool ToggleState(HWND toggle)
    {
        return GetWindowLongPtrW(toggle, GWLP_USERDATA) != 0;
    }

    bool ShortcutWorks(Shortcuts::Action action)
    {
        return g_hooks.shortcutWorks == nullptr || g_hooks.shortcutWorks(action);
    }

    // "Strg+Umschalt+Q", and a note if another app owns it.
    std::wstring ShortcutNote(Shortcuts::Action action)
    {
        std::wstring shortcut = Shortcuts::Name(Shortcuts::Read(action), TrayText::German(), TrayText::Italian());
        if (ShortcutWorks(action))
            return shortcut;
        return shortcut + Pick(L" (in use by another app)", L" (von einer anderen App belegt)", L" (in uso in un\u2019altra app)");
    }

    const wchar_t *ActionName(Shortcuts::Action action)
    {
        switch (action)
        {
        case Shortcuts::Action::TakeRight: return Pick(L"Take the right word", L"Rechtes Wort nehmen", L"Accetta la parola a destra");
        case Shortcuts::Action::Keep: return Pick(L"Keep the word as typed", L"Getipptes Wort behalten", L"Mantieni la parola digitata");
        case Shortcuts::Action::ToggleEnabled: return Pick(L"Autocorrect on/off", L"Autokorrektur ein/aus", L"Attiva o disattiva la correzione");
        case Shortcuts::Action::SwitchLanguage: return Pick(L"Switch the language", L"Sprache wechseln", L"Cambia lingua");
        default: return Pick(L"Take the word in the middle", L"Wort in der Mitte nehmen", L"Accetta la parola centrale");
        }
    }

    // What a field shows: the key, "(tap)" for Ctrl or Shift on its own.
    std::wstring FieldText(int index)
    {
        if (index == g_recording)
            return Pick(L"Press a key\x2026", L"Taste dr\x00FC" L"cken\x2026", L"Premi un tasto\u2026");
        Shortcuts::Action action = g_keyFields[index].action;
        if (action == Shortcuts::Action::Count)
            return Pick(L"Space", L"Leertaste", L"Spazio");
        Shortcuts::Key key = Shortcuts::Read(action);
        std::wstring text = Shortcuts::Name(key, TrayText::German(), TrayText::Italian());
        if (key.IsTap())
            text += Pick(L" (tap)", L" (kurz tippen)", L" (premi e rilascia)");
        return text;
    }

    void CreateControls()
    {
        g_title = Add(-1, L"STATIC", L"", SS_LEFT | SS_NOPREFIX | WS_VISIBLE);
        g_nav = Add(-1, L"LISTBOX", L"", LBS_OWNERDRAWFIXED | LBS_NOTIFY | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT |
            WS_TABSTOP | WS_VISIBLE, kIdNav);

        // General (the shortcut in its subtitle: UpdateStates)
        g_rowEnabled = MakeRow(kGeneral, kIdEnabled, Pick(L"Enabled", L"Aktiviert", L"Correzione automatica"), L"");
        g_rowAutoStart = MakeRow(kGeneral, kIdAutoStart, Pick(L"Start with Windows", L"Mit Windows starten", L"Avvia con Windows"),
            Pick(L"Starts in the background when you sign in.", L"Startet nach der Anmeldung im Hintergrund.", L"OpenCorrect si avvia quando accedi a Windows."));
        g_rowShowPopup = MakeRow(kGeneral, kIdShowPopup, Pick(L"Show the bar", L"Leiste anzeigen", L"Mostra la barra dei suggerimenti"),
            Pick(L"The three words above the cursor. Without it, Space still corrects.",
                L"Die drei W\x00F6rter \x00FC" L"ber dem Cursor. Ohne Leiste korrigiert die Leertaste trotzdem.", L"Se nascondi la barra, Spazio continua a correggere le parole."));
        g_rowMobile = MakeRow(kGeneral, kIdMobile, L"Completa con Spazio",
            L"In italiano, Spazio accetta il suggerimento centrale. Esc annulla.");
        bool italianUi = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ITALIAN;
        g_rowAdaptive = MakeRow(kGeneral, kIdAdaptive, italianUi ? L"Memoria personale" : L"Personal memory",
            italianUi ? L"Ricorda le correzioni annullate, le scelte e la punteggiatura in italiano."
                : L"Remember Italian corrections undone with Esc, choices and punctuation on this PC.");
        g_rowSequences = MakeRow(kGeneral, kIdSequences, italianUi ? L"Impara parole e sequenze" : L"Learn words and sequences",
            italianUi ? L"Richiede Completa con Spazio. I dati sono cifrati su questo PC."
                : L"Italian with Space completion. Encrypted on this PC.");
        g_resetMemory = Button(kGeneral, kIdResetMemory, italianUi ? L"Azzera memoria personale" : L"Reset personal memory");
        g_guide = Button(kGeneral, kIdGuide, Pick(L"Open the quick guide", L"Kurzanleitung \x00F6" L"ffnen", L"Guida rapida"));

        // Language: the languages written, then detection and the one to start with.
        g_writtenLabel = Label(kLanguage, Pick(L"I write in", L"Ich schreibe auf", L"Lingue in cui scrivo"));
        g_writtenOrder = TrayLanguages::InOrder();
        for (int i = 0; i < LanguageState::kLanguageCount; ++i)
        {
            g_written[i] = Add(kLanguage, L"BUTTON", TrayLanguages::Name(g_writtenOrder[i]), BS_CHECKBOX | WS_TABSTOP,
                kIdWrittenBase + i);
        }
        g_rowAutoDetect = MakeRow(kLanguage, kIdAutoDetect, Pick(L"Detect the language", L"Sprache automatisch erkennen", L"Rileva la lingua"),
            Pick(L"From the last words you typed, among the ticked languages.",
                L"An den zuletzt getippten W\x00F6rtern, unter den angekreuzten Sprachen.", L"Riconosce la lingua dalle ultime parole digitate, tra quelle selezionate."));
        g_rowLanguage.title = Label(kLanguage, Pick(L"Language", L"Sprache", L"Lingua"));
        g_rowLanguage.sub = Label(kLanguage, L"", true);
        g_rowLanguage.control = Add(kLanguage, L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, kIdLanguage);
        g_languageNote = Label(kLanguage, L"", true);

        // Appearance
        const wchar_t *names[] = {L"Tema", L"Opacit\x00E0", L"Testo"};
        const wchar_t *values[][3] = {{L"Chiaro", L"Notte", L"HireFast"},
            {L"85%", L"93%", L"100%"}, {L"Piccolo", L"Medio", L"Grande"}};
        for (int j=0; j<3; ++j)
        {
            g_styleLabels[j] = Label(kAppearance,names[j]);
            g_styleFields[j] = Add(kAppearance,L"COMBOBOX",L"",CBS_DROPDOWNLIST | WS_TABSTOP,kIdTheme+j);
            for (auto v : values[j]) SendMessageW(g_styleFields[j],CB_ADDSTRING,0,reinterpret_cast<LPARAM>(v));
        }
        g_preview = Add(kAppearance,L"STATIC",L"",SS_OWNERDRAW,kIdPreview);
        g_colorLabel = Label(kAppearance, L"Colore del suggerimento centrale");
        for (int i = 0; i < HighlightColors::kCount; ++i)
            g_swatches[i] = Add(kAppearance, L"BUTTON", ColorName(i), BS_OWNERDRAW | WS_TABSTOP, kIdSwatchBase + i);
        g_colorName = Label(kAppearance, L"", true);
        g_rowStrong = MakeRow(kAppearance, kIdStrong, L"Colori intensi",
            L"Scegli un colore diverso da Automatico per aumentare il contrasto.");

        // Keys
        g_rowTab = MakeRow(kKeys, kIdTab, italianUi ? L"Accetta con Tab" : L"Accept with Tab",
            italianUi ? L"Inserisce il suggerimento centrale e uno spazio. Esc chiude la barra."
                : L"Insert the middle suggestion and a space. Esc dismisses the bar.");
        g_keysNote = Label(kKeys, Pick(L"Click a field, then press the new key. Esc cancels.",
            L"Feld anklicken, dann die neue Taste dr\x00FC" L"cken. Esc bricht ab.", L"Seleziona un campo e premi i nuovi tasti. Esc annulla."), true);
        const Shortcuts::Action actions[kKeyFieldCount] = { Shortcuts::Action::Count, Shortcuts::Action::TakeRight,
            Shortcuts::Action::Keep, Shortcuts::Action::ToggleEnabled, Shortcuts::Action::SwitchLanguage };
        for (int i = 0; i < kKeyFieldCount; ++i)
        {
            g_keyFields[i].action = actions[i];
            g_keyFields[i].title = Label(kKeys, ActionName(actions[i]));
            g_keyFields[i].field = Add(kKeys, kKeyFieldClass, ActionName(actions[i]),
                actions[i] == Shortcuts::Action::Count ? 0 : WS_TABSTOP, kIdKeyFieldBase + i);
        }
        g_keysMessage = Label(kKeys, L"", true);
        g_keysReset = Button(kKeys, kIdKeysReset, Pick(L"Restore the defaults", L"Standard wiederherstellen", L"Ripristina tasti predefiniti"));

        // Excluded apps
        g_appsNote = Label(kApps, Pick(L"OpenCorrect does nothing in checked apps. The list shows the apps open now and "
            L"those already excluded.", L"In abgehakten Apps macht OpenCorrect nichts. Die Liste zeigt die offenen Apps "
            L"und die schon ausgeschlossenen.", L"OpenCorrect \u00e8 disattivato nelle app selezionate. Qui trovi le app aperte e quelle gi\u00e0 escluse."), true);
        g_apps = Add(kApps, WC_LISTVIEWW, L"", LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
            WS_TABSTOP | WS_BORDER, kIdApps);
        ListView_SetExtendedListViewStyle(g_apps, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        LVCOLUMNW column{};
        column.mask = LVCF_WIDTH;
        column.cx = 100;
        ListView_InsertColumn(g_apps, 0, &column);
        g_appsSortLabel = SortLabel(kApps);
        g_appsSort = SortDropDown(kApps, kIdAppsSort);

        // Shortcuts
        g_rowShortcuts = MakeRow(kShortcuts, kIdShortcutsOn, Pick(L"Write out shortcuts", L"K\x00FCrzel ausschreiben", L"Espandi le scorciatoie"),
            Pick(L"Space turns \"mfg\" into \"Mit freundlichen Gr\x00FC\x00DF" L"en\". Esc right after brings the "
                L"shortcut back.", L"Leertaste macht aus \x201Emfg\x201C \x201EMit freundlichen Gr\x00FC\x00DF" L"en\x201C. "
                L"R\x00FC" L"cktaste direkt danach holt das K\x00FCrzel zur\x00FC" L"ck.", L"Premi Spazio dopo una sigla per inserire il testo associato. Esc annulla la sostituzione."));
        g_shortcutList = Add(kShortcuts, WC_LISTVIEWW, L"", LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL |
            LVS_SHOWSELALWAYS | WS_TABSTOP | WS_BORDER, kIdShortcutList);
        ListView_SetExtendedListViewStyle(g_shortcutList, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        for (int i = 0; i < 3; ++i)
        {
            LVCOLUMNW shortcutColumn{};
            shortcutColumn.mask = LVCF_WIDTH | LVCF_SUBITEM;
            shortcutColumn.cx = 100;
            shortcutColumn.iSubItem = i;
            ListView_InsertColumn(g_shortcutList, i, &shortcutColumn);
        }
        g_shortcutTyped = Add(kShortcuts, L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP | WS_BORDER, kIdShortcutTyped);
        SendMessageW(g_shortcutTyped, EM_SETLIMITTEXT, kMaxShortcutTypedLength, 0);
        SendMessageW(g_shortcutTyped, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(Pick(L"Shortcut", L"K\x00FCrzel", L"Sigla")));
        g_shortcutExpansion = Add(kShortcuts, L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP | WS_BORDER, kIdShortcutExpansion);
        SendMessageW(g_shortcutExpansion, EM_SETLIMITTEXT, kMaxShortcutExpansionLength, 0);
        SendMessageW(g_shortcutExpansion, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(Pick(L"becomes", L"wird zu", L"Testo da inserire")));
        g_shortcutAdd = Button(kShortcuts, kIdShortcutAdd, Pick(L"Add", L"Hinzuf\x00FCgen", L"Aggiungi"));
        g_shortcutRemove = Button(kShortcuts, kIdShortcutRemove, Pick(L"Remove", L"Entfernen", L"Rimuovi"));
        g_shortcutRestore = Button(kShortcuts, kIdShortcutRestore, Pick(L"Restore the shipped ones",
            L"Mitgelieferte zur\x00FC" L"ckholen", L"Ripristina predefinite"));
        g_shortcutMessage = Label(kShortcuts, L"", true);

        // Learned words
        g_wordsNote = Label(kWords, Pick(L"Words you kept (Esc right after a correction) or typed three "
            L"times. Forgotten words are corrected again.", L"W\x00F6rter, die du dreimal behalten (R\x00FC"
            L"cktaste direkt nach einer Korrektur) oder dreimal getippt hast. Vergessene W\x00F6rter werden wieder korrigiert.", L"Qui trovi le parole che hai mantenuto con Esc o digitato tre volte. Se le rimuovi, OpenCorrect torna a correggerle."), true);
        // Checkboxes: check the words to forget, then "Forget". A click
        // anywhere on a row checks it (WM_NOTIFY), Space too.
        g_words = Add(kWords, WC_LISTVIEWW, L"", LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
            WS_TABSTOP | WS_BORDER, kIdWords);
        ListView_SetExtendedListViewStyle(g_words, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        LVCOLUMNW wordColumn{};
        wordColumn.mask = LVCF_WIDTH;
        wordColumn.cx = 100;
        ListView_InsertColumn(g_words, 0, &wordColumn);
        g_wordsSortLabel = SortLabel(kWords);
        g_wordsSort = SortDropDown(kWords, kIdWordsSort);
        g_wordsEmpty = Label(kWords, Pick(L"No learned words yet.", L"Noch keine gelernten W\x00F6rter.", L"Nessuna parola appresa."), true);
        g_forget = Button(kWords, kIdForget, Pick(L"Forget", L"Vergessen", L"Rimuovi"));
        g_forgetAll = Button(kWords, kIdForgetAll, Pick(L"Forget all...", L"Alle vergessen...", L"Rimuovi tutte\u2026"));

        // Updates
        g_rowCheckUpdates = MakeRow(kUpdates, kIdCheckUpdates, Pick(L"Update automatically", L"Automatisch aktualisieren", L"Aggiorna automaticamente"),
            Pick(L"In the background, without notifications.", L"Im Hintergrund, ohne Meldung.", L"In background, senza notifiche."));
        g_updateNow = Button(kUpdates, kIdUpdateNow, Pick(L"Update now", L"Jetzt aktualisieren", L"Aggiorna ora"));
        // What "Update now" found: a gray line, never a notification.
        g_updateStatus = Label(kUpdates, L"", true);
        g_version = Label(kUpdates, L"", true);

        // Diagnostics (its own build only)
        g_rowDiagnostics = MakeRow(kDiagnostics, kIdDiagnostics,
            Pick(L"Record corrections to a local file", L"Korrekturen in eine lokale Datei schreiben", L"Registra le correzioni in un file locale"),
            Pick(L"Single words only, never sent anywhere.", L"Nur einzelne W\x00F6rter, wird nie verschickt.", L"Solo singole parole. I dati restano sul PC."));
        g_diagnosticsOpen = Button(kDiagnostics, kIdDiagnosticsOpen, Pick(L"Open the file", L"Datei \x00F6" L"ffnen", L"Apri il file"));
        g_diagnosticsFolder = Button(kDiagnostics, kIdDiagnosticsFolder, Pick(L"Show in Explorer", L"Im Explorer zeigen", L"Mostra in Esplora file"));
        g_diagnosticsClear = Button(kDiagnostics, kIdDiagnosticsClear, Pick(L"Clear the file...", L"Datei leeren...", L"Svuota il file\u2026"));

        for (int page = 0; page < kPageCount; ++page)
        {
            if (PageExists(page))
            {
                LRESULT index = SendMessageW(g_nav, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(PageName(page)));
                SendMessageW(g_nav, LB_SETITEMDATA, index, page);
            }
        }
    }

    void SetFonts()
    {
        for (const Placed &control : g_controls)
        {
            bool secondary = std::find(g_secondary.begin(), g_secondary.end(), control.hwnd) != g_secondary.end();
            SendMessageW(control.hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(secondary ? g_smallFont : g_font), FALSE);
        }
        SendMessageW(g_title, WM_SETFONT, reinterpret_cast<WPARAM>(g_titleFont), FALSE);
        SendMessageW(g_nav, LB_SETITEMHEIGHT, 0, Scale(36));
    }

    void Place(HWND hwnd, int x, int y, int width, int height)
    {
        SetWindowPos(hwnd, nullptr, Scale(x), Scale(y), Scale(width), Scale(height), SWP_NOZORDER | SWP_NOACTIVATE);
    }

    // A row at y: title and subtitle on the left, the switch (or another
    // control of controlWidth) on the right, centered.
    void PlaceRow(const Row &row, int y, int controlWidth = kToggleWidth, int controlHeight = kToggleHeight)
    {
        int textWidth = kContentWidth - controlWidth - 24;
        Place(row.title, kContentLeft, y + 8, textWidth, 20);
        Place(row.sub, kContentLeft, y + 29, textWidth, 34);
        Place(row.control, kContentLeft + kContentWidth - controlWidth, y + (kRowHeight - controlHeight) / 2,
            controlWidth, controlHeight);
    }

    void Layout()
    {
        Place(g_nav, 12, 16, kNavWidth - 24, kClientHeight - 32);
        Place(g_title, kContentLeft, 18, kContentWidth, 34);
        const int top = 68;

        PlaceRow(g_rowEnabled, top);
        PlaceRow(g_rowAutoStart, top + kRowHeight);
        PlaceRow(g_rowShowPopup, top + 2 * kRowHeight);
        PlaceRow(g_rowMobile, top + 3 * kRowHeight);
        PlaceRow(g_rowAdaptive, top + 4 * kRowHeight);
        PlaceRow(g_rowSequences, top + 5 * kRowHeight);
        Place(g_guide, kContentLeft, top + 6 * kRowHeight + 6, 200, 32);
        Place(g_resetMemory, kContentLeft + 220, top + 6 * kRowHeight + 6, 235, 32);

        Place(g_writtenLabel, kContentLeft, top + 8, kContentWidth, 20);
        for (int i = 0; i < LanguageState::kLanguageCount; ++i)
            Place(g_written[i], kContentLeft + 2, top + 36 + i * 28, 240, 24);
        const int languageTop = top + 36 + LanguageState::kLanguageCount * 28 + 12;
        PlaceRow(g_rowAutoDetect, languageTop);
        // A drop-down list's height includes the open list: placed by hand.
        PlaceRow(g_rowLanguage, languageTop + kRowHeight, 160, 28);
        Place(g_rowLanguage.control, kContentLeft + kContentWidth - 160, languageTop + kRowHeight + 17, 160, 200);
        Place(g_languageNote, kContentLeft, languageTop + 2 * kRowHeight + 12, kContentWidth, 20);

        Place(g_colorLabel, kContentLeft, top + 8, kContentWidth, 20);
        for (int i = 0; i < HighlightColors::kCount; ++i)
            Place(g_swatches[i], kContentLeft + i * (kSwatch + 12), top + 38, kSwatch, kSwatch);
        Place(g_colorName, kContentLeft, top + 38 + kSwatch + 8, kContentWidth, 20);
        PlaceRow(g_rowStrong, top + 120);
        for (int j=0; j<3; ++j)
        {
            int x = kContentLeft + j*kContentWidth/3;
            Place(g_styleLabels[j],x,top+202,kContentWidth/3-12,22);
            Place(g_styleFields[j],x,top+230,kContentWidth/3-12,150);
        }
        Place(g_preview,kContentLeft,top+310,kContentWidth-12,60);

        constexpr int kKeyRow = 44;
        constexpr int kFieldWidth = 210;
        Place(g_keysNote, kContentLeft, top, kContentWidth, 20);
        for (int i = 0; i < kKeyFieldCount; ++i)
        {
            int y = top + 28 + i * kKeyRow;
            Place(g_keyFields[i].title, kContentLeft, y + 11, kContentWidth - kFieldWidth - 24, 20);
            Place(g_keyFields[i].field, kContentLeft + kContentWidth - kFieldWidth, y + 6, kFieldWidth, 32);
        }
        Place(g_keysMessage, kContentLeft, top + 28 + kKeyFieldCount * kKeyRow + 4, kContentWidth, 34);
        PlaceRow(g_rowTab, top + 28 + kKeyFieldCount * kKeyRow + 86);
        Place(g_keysReset, kContentLeft, top + 28 + kKeyFieldCount * kKeyRow + 44, 220, 32);

        // The sort drop-down on its own line above the list, at the right.
        // A drop-down list's height includes the open list: 120.
        constexpr int kSortWidth = 170;
        constexpr int kSortLabelWidth = 90;
        constexpr int kListTop = top + 44 + 36;
        Place(g_appsNote, kContentLeft, top, kContentWidth, 36);
        Place(g_appsSortLabel, kContentLeft + kContentWidth - kSortWidth - 8 - kSortLabelWidth, top + 48, kSortLabelWidth, 20);
        Place(g_appsSort, kContentLeft + kContentWidth - kSortWidth, top + 44, kSortWidth, 120);
        Place(g_apps, kContentLeft, kListTop, kContentWidth, kClientHeight - kListTop - 24);
        RECT list{};
        GetClientRect(g_apps, &list);
        ListView_SetColumnWidth(g_apps, 0, list.right - GetSystemMetricsForDpi(SM_CXVSCROLL, g_dpi));

        Place(g_wordsNote, kContentLeft, top, kContentWidth, 36);
        Place(g_wordsSortLabel, kContentLeft + kContentWidth - kSortWidth - 8 - kSortLabelWidth, top + 48, kSortLabelWidth, 20);
        Place(g_wordsSort, kContentLeft + kContentWidth - kSortWidth, top + 44, kSortWidth, 120);
        Place(g_words, kContentLeft, kListTop, kContentWidth, kClientHeight - kListTop - 24 - 44);
        GetClientRect(g_words, &list);
        ListView_SetColumnWidth(g_words, 0, list.right - GetSystemMetricsForDpi(SM_CXVSCROLL, g_dpi));
        Place(g_wordsEmpty, kContentLeft + 12, kListTop + 12, kContentWidth - 24, 20);
        Place(g_forget, kContentLeft, kClientHeight - 24 - 32, 170, 32);
        Place(g_forgetAll, kContentLeft + 182, kClientHeight - 24 - 32, 170, 32);

        PlaceRow(g_rowShortcuts, top);
        constexpr int kShortcutListTop = top + kRowHeight + 6;
        constexpr int kShortcutButtonsTop = kClientHeight - 24 - 32;
        constexpr int kShortcutFieldsTop = kShortcutButtonsTop - 12 - 30;
        constexpr int kTypedWidth = 110;
        constexpr int kAddWidth = 130;
        Place(g_shortcutList, kContentLeft, kShortcutListTop, kContentWidth, kShortcutFieldsTop - 12 - kShortcutListTop);
        GetClientRect(g_shortcutList, &list);
        int rest = list.right - GetSystemMetricsForDpi(SM_CXVSCROLL, g_dpi);
        ListView_SetColumnWidth(g_shortcutList, 0, Scale(100));
        ListView_SetColumnWidth(g_shortcutList, 2, Scale(130));
        ListView_SetColumnWidth(g_shortcutList, 1, rest - Scale(230));
        Place(g_shortcutTyped, kContentLeft, kShortcutFieldsTop + 1, kTypedWidth, 28);
        Place(g_shortcutExpansion, kContentLeft + kTypedWidth + 8, kShortcutFieldsTop + 1,
            kContentWidth - kTypedWidth - 8 - kAddWidth - 8, 28);
        Place(g_shortcutAdd, kContentLeft + kContentWidth - kAddWidth, kShortcutFieldsTop, kAddWidth, 30);
        Place(g_shortcutRemove, kContentLeft, kShortcutButtonsTop, 150, 32);
        Place(g_shortcutRestore, kContentLeft + 162, kShortcutButtonsTop, 220, 32);
        Place(g_shortcutMessage, kContentLeft + 394, kShortcutButtonsTop - 2, kContentWidth - 394, 36);

        PlaceRow(g_rowCheckUpdates, top);
        Place(g_updateNow, kContentLeft, top + kRowHeight + 16, 190, 32);
        Place(g_updateStatus, kContentLeft + 202, top + kRowHeight + 22, kContentWidth - 202, 20);
        Place(g_version, kContentLeft, top + kRowHeight + 64, kContentWidth, 20);

        PlaceRow(g_rowDiagnostics, top);
        Place(g_diagnosticsOpen, kContentLeft, top + kRowHeight + 16, 150, 32);
        Place(g_diagnosticsFolder, kContentLeft + 162, top + kRowHeight + 16, 170, 32);
        Place(g_diagnosticsClear, kContentLeft + 344, top + kRowHeight + 16, 150, 32);
    }

    void FillApps()
    {
        g_filling = true;
        ListView_DeleteAllItems(g_apps);
        g_listedApps = OpenApps::List();
        for (const auto &app : AppExclusions::List())
        {
            bool listed = std::any_of(g_listedApps.begin(), g_listedApps.end(),
                [&](const AppExclusions::App &open) { return open.exe == app.exe; });
            if (!listed)
                g_listedApps.push_back(app);
        }
        OpenApps::SortByName(g_listedApps);
        SortOrder order = ReadSortOrder(kSortAppsValue, SortOrder::Alphabetical);
        SendMessageW(g_appsSort, CB_SETCURSEL, static_cast<WPARAM>(order), 0);
        if (order == SortOrder::Newest)
        {
            // Excluded most recently first; then excluded apps without a
            // date (the defaults, or excluded before dates were kept); then
            // the open apps that aren't excluded. Each group by name.
            struct Key
            {
                int group;
                ULONGLONG since;
            };
            auto keyOf = [](const AppExclusions::App &app)
            {
                if (!AppExclusions::IsExcluded(app.exe))
                    return Key{ 2, 0 };
                ULONGLONG since = AppExclusions::ExcludedSince(app.exe);
                return Key{ since != 0 ? 0 : 1, since };
            };
            std::vector<std::pair<Key, AppExclusions::App>> keyed;
            for (const auto &app : g_listedApps)
                keyed.emplace_back(keyOf(app), app);
            std::stable_sort(keyed.begin(), keyed.end(), [](const auto &a, const auto &b)
            {
                if (a.first.group != b.first.group)
                    return a.first.group < b.first.group;
                return a.first.since > b.first.since;
            });
            g_listedApps.clear();
            for (auto &entry : keyed)
                g_listedApps.push_back(std::move(entry.second));
        }
        for (size_t i = 0; i < g_listedApps.size(); ++i)
        {
            LVITEMW item{};
            item.mask = LVIF_TEXT;
            item.iItem = static_cast<int>(i);
            item.pszText = const_cast<wchar_t *>(TrayText::AppName(g_listedApps[i]).c_str());
            int index = ListView_InsertItem(g_apps, &item);
            ListView_SetCheckState(g_apps, index, AppExclusions::IsExcluded(g_listedApps[i].exe));
        }
        g_filling = false;
    }

    bool IsWordChecked(const std::wstring &word)
    {
        return std::find(g_checkedWords.begin(), g_checkedWords.end(), word) != g_checkedWords.end();
    }

    // "Forget (3)" with three checked; off with none.
    void UpdateForgetButton()
    {
        std::wstring text = Pick(L"Forget", L"Vergessen", L"Rimuovi");
        if (!g_checkedWords.empty())
            text += L" (" + std::to_wstring(g_checkedWords.size()) + L")";
        SetWindowTextW(g_forget, text.c_str());
        EnableWindow(g_forget, !g_checkedWords.empty());
        EnableWindow(g_forgetAll, !g_listedWords.empty());
    }

    void FillWords()
    {
        // The hook gives them newest first.
        std::vector<std::wstring> words = g_hooks.learnedWords != nullptr ? g_hooks.learnedWords() : std::vector<std::wstring>{};
        SortOrder order = ReadSortOrder(kSortWordsValue, SortOrder::Newest);
        SendMessageW(g_wordsSort, CB_SETCURSEL, static_cast<WPARAM>(order), 0);
        if (order == SortOrder::Alphabetical)
            std::stable_sort(words.begin(), words.end(), AlphabeticallyBefore);
        if (words != g_listedWords || ListView_GetItemCount(g_words) != static_cast<int>(words.size()))
        {
            g_listedWords = words;
            // A checked word that's gone (forgotten in the menu) isn't checked any more.
            std::erase_if(g_checkedWords, [&](const std::wstring &word)
                { return std::find(words.begin(), words.end(), word) == words.end(); });
            g_filling = true;
            SendMessageW(g_words, WM_SETREDRAW, FALSE, 0);
            ListView_DeleteAllItems(g_words);
            for (size_t i = 0; i < g_listedWords.size(); ++i)
            {
                LVITEMW item{};
                item.mask = LVIF_TEXT;
                item.iItem = static_cast<int>(i);
                item.pszText = const_cast<wchar_t *>(g_listedWords[i].c_str());
                int index = ListView_InsertItem(g_words, &item);
                ListView_SetCheckState(g_words, index, IsWordChecked(g_listedWords[i]));
            }
            SendMessageW(g_words, WM_SETREDRAW, TRUE, 0);
            InvalidateRect(g_words, nullptr, TRUE);
            g_filling = false;
        }
        if (g_page == kWords)
            ShowWindow(g_wordsEmpty, g_listedWords.empty() ? SW_SHOW : SW_HIDE);
        UpdateForgetButton();
    }

    std::wstring DictionaryFolder()
    {
        wchar_t path[MAX_PATH] = {};
        DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
        std::wstring folder(path, length);
        size_t slash = folder.find_last_of(L'\\');
        return (slash == std::wstring::npos ? std::wstring() : folder.substr(0, slash + 1)) + L"dictionaries\\";
    }

    UserShortcuts ReadUserShortcuts()
    {
        UserShortcuts user;
        user.Parse(LearnedWordsFile::ReadShortcuts());
        return user;
    }

    void UpdateShortcutButtons()
    {
        std::wstring text = Pick(L"Remove", L"Entfernen", L"Rimuovi");
        if (!g_checkedShortcuts.empty())
            text += L" (" + std::to_wstring(g_checkedShortcuts.size()) + L")";
        SetWindowTextW(g_shortcutRemove, text.c_str());
        EnableWindow(g_shortcutRemove, !g_checkedShortcuts.empty());
    }

    void FillShortcuts()
    {
        static const std::vector<TextShortcut> german = LoadShortcutList(DictionaryFolder() + L"de_DE_shortcuts.txt");
        static const std::vector<TextShortcut> english = LoadShortcutList(DictionaryFolder() + L"en_US_shortcuts.txt");
        static const std::vector<TextShortcut> spanish = LoadShortcutList(DictionaryFolder() + L"es_ES_shortcuts.txt");
        unsigned written = LanguageState::LanguagesSetting();
        UserShortcuts user = ReadUserShortcuts();
        g_listedShortcuts.clear();
        g_checkedShortcuts.clear();
        auto isOwn = [&](const std::wstring &typed)
        {
            return std::any_of(user.own.begin(), user.own.end(), [&](const TextShortcut &own) { return own.typed == typed; });
        };
        for (const TextShortcut &own : user.own)
            g_listedShortcuts.push_back({ own.typed, own.expansion, 0 });
        // The shipped ones of the languages the user writes in.
        const std::pair<LanguageState::Language, const std::vector<TextShortcut> *> shippedLists[] = {
            { LanguageState::Language::German, &german }, { LanguageState::Language::English, &english },
            { LanguageState::Language::Spanish, &spanish } };
        for (int kind = 1; kind <= 3; ++kind)
        {
            if ((written & LanguageState::Bit(shippedLists[kind - 1].first)) == 0)
                continue;
            for (const TextShortcut &shipped : *shippedLists[kind - 1].second)
            {
                if (!user.IsRemoved(shipped.typed) && !isOwn(shipped.typed))
                    g_listedShortcuts.push_back({ shipped.typed, shipped.expansion, kind });
            }
        }
        g_filling = true;
        SendMessageW(g_shortcutList, WM_SETREDRAW, FALSE, 0);
        ListView_DeleteAllItems(g_shortcutList);
        for (size_t i = 0; i < g_listedShortcuts.size(); ++i)
        {
            const ListedShortcut &shortcut = g_listedShortcuts[i];
            LVITEMW item{};
            item.mask = LVIF_TEXT;
            item.iItem = static_cast<int>(i);
            item.pszText = const_cast<wchar_t *>(shortcut.typed.c_str());
            int index = ListView_InsertItem(g_shortcutList, &item);
            ListView_SetItemText(g_shortcutList, index, 1, const_cast<wchar_t *>(shortcut.expansion.c_str()));
            const wchar_t *kind = shortcut.kind == 0 ? Pick(L"your own", L"eigenes", L"Personale")
                : shortcut.kind == 1 ? Pick(L"shipped, German", L"mitgeliefert, DE", L"Tedesco")
                : shortcut.kind == 2 ? Pick(L"shipped, English", L"mitgeliefert, EN", L"Inglese") : Pick(L"shipped, Spanish", L"mitgeliefert, ES", L"Spagnolo");
            ListView_SetItemText(g_shortcutList, index, 2, const_cast<wchar_t *>(kind));
        }
        SendMessageW(g_shortcutList, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(g_shortcutList, nullptr, TRUE);
        g_filling = false;
        if (g_page == kShortcuts)
            ShowWindow(g_shortcutRestore, user.removed.empty() ? SW_HIDE : SW_SHOW);
        UpdateShortcutButtons();
    }

    void SetShortcutMessage(const wchar_t *text)
    {
        SetWindowTextW(g_shortcutMessage, text);
    }

    void AddShortcut()
    {
        auto textOf = [](HWND edit)
        {
            std::wstring text(static_cast<size_t>(GetWindowTextLengthW(edit)), L'\0');
            GetWindowTextW(edit, text.data(), static_cast<int>(text.size() + 1));
            return text;
        };
        std::wstring typed = textOf(g_shortcutTyped);
        std::wstring expansion = textOf(g_shortcutExpansion);
        // Spaces around either part are a slip of the user, not meant.
        auto trim = [](std::wstring text)
        {
            size_t first = text.find_first_not_of(L' ');
            size_t last = text.find_last_not_of(L' ');
            return first == std::wstring::npos ? std::wstring() : text.substr(first, last - first + 1);
        };
        typed = trim(typed);
        expansion = trim(expansion);
        if (!IsValidShortcutTyped(typed))
        {
            SetShortcutMessage(Pick(L"A shortcut is 2 to 20 letters, no digits or spaces.",
                L"Ein K\x00FCrzel hat 2 bis 20 Buchstaben, keine Ziffern oder Leerzeichen.", L"Usa solo lettere, da 2 a 20."));
            SetFocus(g_shortcutTyped);
            return;
        }
        if (!IsValidShortcutExpansion(expansion))
        {
            SetShortcutMessage(Pick(L"Enter what it becomes.", L"Gib ein, was daraus werden soll.", L"Inserisci il testo."));
            SetFocus(g_shortcutExpansion);
            return;
        }
        UserShortcuts user = ReadUserShortcuts();
        user.Set(typed, expansion);
        if (!LearnedWordsFile::WriteShortcuts(user.Serialize()))
        {
            SetShortcutMessage(Pick(L"Couldn't save. Try again.", L"Konnte nicht speichern. Versuch es noch mal.", L"Riprova a salvare."));
            return;
        }
        SetWindowTextW(g_shortcutTyped, L"");
        SetWindowTextW(g_shortcutExpansion, L"");
        SetShortcutMessage(L"");
        FillShortcuts();
        SetFocus(g_shortcutTyped);
    }

    void RemoveCheckedShortcuts()
    {
        if (g_checkedShortcuts.empty())
            return;
        UserShortcuts user = ReadUserShortcuts();
        for (size_t index : g_checkedShortcuts)
        {
            const ListedShortcut &shortcut = g_listedShortcuts[index];
            user.Remove(shortcut.typed, shortcut.kind != 0);
        }
        if (!LearnedWordsFile::WriteShortcuts(user.Serialize()))
            SetShortcutMessage(Pick(L"Couldn't save. Try again.", L"Konnte nicht speichern. Versuch es noch mal.", L"Riprova a salvare."));
        FillShortcuts();
    }

    void RestoreShippedShortcuts()
    {
        UserShortcuts user = ReadUserShortcuts();
        user.removed.clear();
        if (!LearnedWordsFile::WriteShortcuts(user.Serialize()))
            SetShortcutMessage(Pick(L"Couldn't save. Try again.", L"Konnte nicht speichern. Versuch es noch mal.", L"Riprova a salvare."));
        FillShortcuts();
    }

    void UpdateStates()
    {
        SetWindowTextW(g_rowEnabled.sub, (std::wstring(Pick(L"Corrects as you type in every app. Shortcut: ",
            L"Korrigiert beim Tippen in jeder App. Umschalten: ", L"Corregge mentre scrivi. Per attivare o disattivare usa ")) + ShortcutNote(Shortcuts::Action::ToggleEnabled)).c_str());
        SetWindowTextW(g_languageNote, (std::wstring(Pick(L"Switch at any time: ", L"Umschalten jederzeit: ", L"Per cambiare lingua usa ")) +
            ShortcutNote(Shortcuts::Action::SwitchLanguage)).c_str());
        for (const KeyField &field : g_keyFields)
            InvalidateRect(field.field, nullptr, FALSE);
        SetToggle(g_rowEnabled.control, LanguageState::IsEnabledSetting());
        SetToggle(g_rowAutoStart.control, LanguageState::IsAutoStartEnabled());
        SetToggle(g_rowMobile.control, LanguageState::MobileCompletion());
        SetToggle(g_rowTab.control, LanguageState::AcceptWithTab());
        SetToggle(g_rowAdaptive.control, TypingMemory::Enabled());
        SetToggle(g_rowSequences.control, TypingMemory::SequencesEnabled(), TypingMemory::Enabled());
        SetToggle(g_rowShowPopup.control, LanguageState::IsShowPopupSetting());
        SetToggle(g_rowShortcuts.control, LanguageState::IsShortcutsSetting());

        bool detect = LanguageState::IsAutoDetectSetting();
        SetToggle(g_rowAutoDetect.control, detect);
        unsigned written = LanguageState::LanguagesSetting();
        for (int i = 0; i < LanguageState::kLanguageCount; ++i)
        {
            SendMessageW(g_written[i], BM_SETCHECK,
                (written & LanguageState::Bit(g_writtenOrder[i])) != 0 ? BST_CHECKED : BST_UNCHECKED, 0);
        }
        LanguageState::Language selected = LanguageState::Read();
        g_languageChoices = TrayLanguages::Written();
        SendMessageW(g_rowLanguage.control, CB_RESETCONTENT, 0, 0);
        for (size_t i = 0; i < g_languageChoices.size(); ++i)
        {
            SendMessageW(g_rowLanguage.control, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(TrayLanguages::Name(g_languageChoices[i])));
            if (g_languageChoices[i] == selected)
                SendMessageW(g_rowLanguage.control, CB_SETCURSEL, i, 0);
        }
        SetWindowTextW(g_rowLanguage.sub, detect
            ? Pick(L"Where it starts, until three words you type say otherwise.",
                L"Damit f\x00E4ngt es an, bis drei getippte W\x00F6rter etwas anderes zeigen.", L"Lingua usata prima del rilevamento automatico.")
            : Pick(L"Always this one.", L"Gilt immer.", L"Usa sempre questa lingua."));

        LanguageState::Highlight highlight = LanguageState::HighlightSetting();
        int color = highlight.color >= 0 && highlight.color < HighlightColors::kCount ? highlight.color : 0;
        for (int i = 0; i < HighlightColors::kCount; ++i)
        {
            SetWindowLongPtrW(g_swatches[i], GWLP_USERDATA, i == color ? 1 : 0);
            InvalidateRect(g_swatches[i], nullptr, FALSE);
        }
        SetWindowTextW(g_colorName, color ? ColorName(color) : L"Automatico (colore del tema)");
        unsigned style = LanguageState::BarStyle();
        for (auto field : g_styleFields) { SendMessageW(field,CB_SETCURSEL,style%3,0); style/=3; }
        InvalidateRect(g_preview,nullptr,TRUE);
        // White has no strong version.
        SetToggle(g_rowStrong.control, highlight.strong, color != 0);

        if (Updater::IsAvailableInThisBuild())
        {
            SetToggle(g_rowCheckUpdates.control, Updater::IsCheckingEnabled());
            const wchar_t *status = L"";
            switch (Updater::UpdateNowState())
            {
            case Updater::NowState::Checking: status = Pick(L"Checking...", L"Suche...", L"Verifica in corso\u2026"); break;
            case Updater::NowState::Installing:
                status = Pick(L"Installing in the background. Restarts by itself.",
                    L"Wird im Hintergrund installiert. Startet von selbst neu.", L"Installazione in corso. OpenCorrect si riavvier\u00e0 automaticamente.");
                break;
            case Updater::NowState::UpToDate: status = Pick(L"Up to date.", L"Ist aktuell.", L"OpenCorrect \u00e8 aggiornato."); break;
            case Updater::NowState::CheckFailed:
                status = Pick(L"Couldn't check. Is the PC online?", L"Suche hat nicht geklappt. Ist der PC online?", L"Verifica non riuscita. Controlla la connessione.");
                break;
            case Updater::NowState::CantInstall:
                status = Pick(L"Couldn't install. Tried again later.", L"Installieren hat nicht geklappt. Neuer Versuch sp\x00E4ter.", L"Installazione non riuscita. OpenCorrect riprover\u00e0 pi\u00f9 tardi.");
                break;
            default: break;
            }
            SetWindowTextW(g_updateStatus, status);
        }
        constexpr char version[] = PI_VERSION;
        std::wstring versionText = sizeof(version) > 1
            ? std::wstring(Pick(L"Installed: version ", L"Installiert: Version ", L"Versione installata ")) + std::wstring(version, version + sizeof(version) - 1)
            : std::wstring(Pick(L"Development build", L"Entwicklungsversion", L"Versione di sviluppo"));
        SetWindowTextW(g_version, versionText.c_str());

        if (Diagnostics::IsAvailableInThisBuild())
            SetToggle(g_rowDiagnostics.control, Diagnostics::IsEnabledSetting());

        if (g_page == kWords)
            FillWords();
        // Excluded from the menu or elsewhere while the list is open.
        if (g_page == kApps)
        {
            g_filling = true;
            for (size_t i = 0; i < g_listedApps.size(); ++i)
            {
                BOOL excluded = AppExclusions::IsExcluded(g_listedApps[i].exe) ? TRUE : FALSE;
                if (ListView_GetCheckState(g_apps, static_cast<int>(i)) != static_cast<UINT>(excluded))
                    ListView_SetCheckState(g_apps, static_cast<int>(i), excluded);
            }
            g_filling = false;
        }
    }

    void ShowPage(int page)
    {
        g_page = page;
        SetWindowTextW(g_title, PageName(page));
        for (const Placed &control : g_controls)
        {
            if (control.page >= 0)
                ShowWindow(control.hwnd, control.page == page ? SW_SHOW : SW_HIDE);
        }
        if (page == kApps)
            FillApps();
        if (page == kWords)
        {
            g_listedWords.clear();
            g_checkedWords.clear();
            FillWords();
        }
        if (page == kShortcuts)
        {
            SetShortcutMessage(L"");
            FillShortcuts();
        }
        UpdateStates();
        for (int i = 0; i < SendMessageW(g_nav, LB_GETCOUNT, 0, 0); ++i)
        {
            if (static_cast<int>(SendMessageW(g_nav, LB_GETITEMDATA, i, 0)) == page)
                SendMessageW(g_nav, LB_SETCURSEL, i, 0);
        }
        InvalidateRect(g_window, nullptr, TRUE);
    }

    void Send(UINT command)
    {
        SendMessageW(g_hooks.tray, WM_COMMAND, command, 0);
        UpdateStates();
    }

    void FillRoundRect(Gdiplus::Graphics &graphics, const Gdiplus::Brush *brush, const Gdiplus::Pen *pen,
        Gdiplus::RectF rect, float radius)
    {
        Gdiplus::GraphicsPath path;
        float d = radius * 2;
        path.AddArc(rect.X, rect.Y, d, d, 180, 90);
        path.AddArc(rect.X + rect.Width - d, rect.Y, d, d, 270, 90);
        path.AddArc(rect.X + rect.Width - d, rect.Y + rect.Height - d, d, d, 0, 90);
        path.AddArc(rect.X, rect.Y + rect.Height - d, d, d, 90, 90);
        path.CloseFigure();
        if (brush != nullptr)
            graphics.FillPath(brush, &path);
        if (pen != nullptr)
            graphics.DrawPath(pen, &path);
    }

    Gdiplus::Color Argb(COLORREF color, BYTE alpha = 255)
    {
        return Gdiplus::Color(alpha, GetRValue(color), GetGValue(color), GetBValue(color));
    }

    void DrawToggle(const DRAWITEMSTRUCT *item)
    {
        bool on = GetWindowLongPtrW(item->hwndItem, GWLP_USERDATA) != 0;
        bool disabled = (item->itemState & ODS_DISABLED) != 0;
        RECT r = item->rcItem;
        FillRect(item->hDC, &r, g_whiteBrush);
        Gdiplus::Graphics graphics(item->hDC);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        float width = static_cast<float>(r.right - r.left) - 2;
        float height = static_cast<float>(r.bottom - r.top) - 2;
        Gdiplus::RectF pill(1, 1, width, height);
        float knob = height - Scale(8);
        BYTE alpha = disabled ? 90 : 255;
        if (on)
        {
            Gdiplus::SolidBrush fill(Argb(kAccent, alpha));
            FillRoundRect(graphics, &fill, nullptr, pill, height / 2);
            Gdiplus::SolidBrush dot(Gdiplus::Color(alpha, 255, 255, 255));
            graphics.FillEllipse(&dot, 1 + width - Scale(4) - knob, 1 + (height - knob) / 2, knob, knob);
        }
        else
        {
            Gdiplus::Pen border(Argb(RGB(96, 96, 104), alpha), static_cast<float>((std::max)(1, Scale(1))));
            Gdiplus::SolidBrush fill(Gdiplus::Color(255, 255, 255, 255));
            FillRoundRect(graphics, &fill, &border, pill, height / 2);
            Gdiplus::SolidBrush dot(Argb(RGB(96, 96, 104), alpha));
            float offKnob = knob - Scale(2);
            graphics.FillEllipse(&dot, 1.0f + Scale(5), 1 + (height - offKnob) / 2, offKnob, offKnob);
        }
        if (item->itemState & ODS_FOCUS)
        {
            RECT focus = r;
            DrawFocusRect(item->hDC, &focus);
        }
    }

    void DrawSwatch(const DRAWITEMSTRUCT *item, int index)
    {
        bool selected = GetWindowLongPtrW(item->hwndItem, GWLP_USERDATA) != 0;
        RECT r = item->rcItem;
        FillRect(item->hDC, &r, g_whiteBrush);
        Gdiplus::Graphics graphics(item->hDC);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        bool strong = LanguageState::HighlightSetting().strong;
        COLORREF fill = HighlightColors::Resolve(index, strong).fill;
        float size = static_cast<float>(r.right - r.left);
        float inset = static_cast<float>(Scale(5));
        Gdiplus::SolidBrush brush(Argb(fill));
        Gdiplus::Pen edge(Gdiplus::Color(255, 150, 150, 156), 1.0f);
        FillRoundRect(graphics, &brush, &edge, Gdiplus::RectF(inset, inset, size - 2 * inset - 1, size - 2 * inset - 1),
            static_cast<float>(Scale(6)));
        if (selected || (item->itemState & ODS_FOCUS))
        {
            Gdiplus::Pen ring(selected ? Argb(kAccent) : Gdiplus::Color(255, 150, 150, 156),
                static_cast<float>(Scale(2)));
            FillRoundRect(graphics, nullptr, &ring, Gdiplus::RectF(1.5f, 1.5f, size - 4, size - 4),
                static_cast<float>(Scale(8)));
        }
    }

    void DrawNavItem(const DRAWITEMSTRUCT *item)
    {
        if (item->itemID == static_cast<UINT>(-1))
            return;
        RECT r = item->rcItem;
        FillRect(item->hDC, &r, g_navBrush);
        if (item->itemState & ODS_SELECTED)
        {
            // Release GDI+ before using the same DC to draw the label.
            Gdiplus::Graphics graphics(item->hDC);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush back(Gdiplus::Color(255, 230, 230, 232));
            FillRoundRect(graphics, &back, nullptr,
                Gdiplus::RectF(static_cast<float>(r.left), static_cast<float>(r.top + Scale(2)),
                    static_cast<float>(r.right - r.left - 1), static_cast<float>(r.bottom - r.top - Scale(4))),
                static_cast<float>(Scale(5)));
            Gdiplus::SolidBrush bar(Argb(kAccent));
            FillRoundRect(graphics, &bar, nullptr,
                Gdiplus::RectF(static_cast<float>(r.left), static_cast<float>(r.top + Scale(10)),
                    static_cast<float>(Scale(3)), static_cast<float>(r.bottom - r.top - Scale(20))),
                static_cast<float>(Scale(1)));
        }
        wchar_t text[64] = {};
        SendMessageW(item->hwndItem, LB_GETTEXT, item->itemID, reinterpret_cast<LPARAM>(text));
        SetBkMode(item->hDC, TRANSPARENT);
        SetTextColor(item->hDC, RGB(26, 26, 26));
        HGDIOBJ old = SelectObject(item->hDC, g_font);
        RECT textRect = r;
        textRect.left += Scale(14);
        DrawTextW(item->hDC, text, -1, &textRect, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(item->hDC, old);
    }

    void SetKeysMessage(const std::wstring &text, bool error)
    {
        g_keysMessageIsError = error;
        SetWindowTextW(g_keysMessage, text.c_str());
        InvalidateRect(g_keysMessage, nullptr, TRUE);
    }

    void StopRecording()
    {
        if (g_recording < 0)
            return;
        HWND field = g_keyFields[g_recording].field;
        g_recording = -1;
        if (g_hooks.pauseHotkeys != nullptr)
            g_hooks.pauseHotkeys(false);
        InvalidateRect(field, nullptr, FALSE);
    }

    void StartRecording(int index)
    {
        if (g_keyFields[index].action == Shortcuts::Action::Count)
            return;
        StopRecording();
        g_recording = index;
        g_recordModifier = 0;
        g_recordOnlyModifier = false;
        // So the field gets Ctrl+Shift+Q rather than the shortcut acting.
        if (g_hooks.pauseHotkeys != nullptr)
            g_hooks.pauseHotkeys(true);
        SetFocus(g_keyFields[index].field);
        SetKeysMessage(L"", false);
        InvalidateRect(g_keyFields[index].field, nullptr, FALSE);
    }

    // The key recorded: kept if it may do the action, else why not.
    void Recorded(Shortcuts::Key key)
    {
        Shortcuts::Action action = g_keyFields[g_recording].action;
        StopRecording();
        bool german = TrayText::German();
        std::wstring name = Shortcuts::Name(key, german, TrayText::Italian());
        if (key == Shortcuts::Key{VK_TAB, 0} && LanguageState::AcceptWithTab())
        {
            SetKeysMessage(L"Tab in uso. Disattiva prima Accetta con Tab.", true);
            return;
        }
        switch (Shortcuts::Check(action, key))
        {
        case Shortcuts::Problem::None:
        {
            bool ok = g_hooks.setShortcut != nullptr ? g_hooks.setShortcut(action, key) : (Shortcuts::Write(action, key), true);
            if (ok)
                SetKeysMessage(L"", false);
            else
                SetKeysMessage(name + Pick(L" is in use by another app. The old key stays.",
                    L" ist von einer anderen App belegt. Die alte Taste bleibt.", L" \u00e8 in uso in un\u2019altra app. Il comando resta invariato."), true);
            break;
        }
        case Shortcuts::Problem::TypesText:
            SetKeysMessage(name + Pick(L" types a character. Take one with Ctrl or Alt, Tab or an F key.",
                L" tippt ein Zeichen. Nimm eine mit Strg oder Alt, Tab oder eine F-Taste.", L" inserisce testo. Prova con Ctrl, Alt o un tasto funzione."), true);
            break;
        case Shortcuts::Problem::Reserved:
            SetKeysMessage(name + Pick(L" is needed for typing. Take another key.",
                L" braucht man zum Schreiben. Nimm eine andere Taste.", L" serve per scrivere. Scegli un altro tasto."), true);
            break;
        case Shortcuts::Problem::NeedsModifier:
            SetKeysMessage(Pick(L"This one needs Ctrl or Alt with it, like Ctrl+Shift+Q, or an F key.",
                L"Hier braucht es Strg oder Alt dazu, wie Strg+Umschalt+Q, oder eine F-Taste.", L"Usa Ctrl o Alt insieme a un altro tasto, oppure un tasto funzione."), true);
            break;
        case Shortcuts::Problem::NotATap:
            SetKeysMessage(Pick(L"Alt or the Windows key alone open menus. Take another key.",
                L"Alt oder die Windows-Taste allein \x00F6" L"ffnen Men\x00FCs. Nimm eine andere Taste.", L"Alt e Windows da soli aprono i menu. Scegli un altro tasto."), true);
            break;
        case Shortcuts::Problem::TakenByOther:
            SetKeysMessage(name + Pick(L" already does \x201C", L" macht schon \x201E", L" \u00e8 gi\u00e0 assegnato a \u00ab") +
                ActionName(Shortcuts::Holder(key, action)) + Pick(L"\x201D.", L"\x201C.", L"\u00bb."), true);
            break;
        }
        UpdateStates();
    }

    int FieldIndex(HWND hwnd)
    {
        for (int i = 0; i < kKeyFieldCount; ++i)
        {
            if (g_keyFields[i].field == hwnd)
                return i;
        }
        return -1;
    }

    UINT HeldModifiers()
    {
        return (GetKeyState(VK_CONTROL) < 0 ? MOD_CONTROL : 0) | (GetKeyState(VK_SHIFT) < 0 ? MOD_SHIFT : 0) |
            (GetKeyState(VK_MENU) < 0 ? MOD_ALT : 0);
    }

    UINT GenericModifier(WPARAM vk)
    {
        switch (vk)
        {
        case VK_CONTROL: case VK_LCONTROL: case VK_RCONTROL: return VK_CONTROL;
        case VK_SHIFT: case VK_LSHIFT: case VK_RSHIFT: return VK_SHIFT;
        case VK_MENU: case VK_LMENU: case VK_RMENU: return VK_MENU;
        case VK_LWIN: case VK_RWIN: return VK_LWIN;
        default: return 0;
        }
    }

    void DrawKeyField(HWND hwnd, HDC dc)
    {
        int index = FieldIndex(hwnd);
        RECT r{};
        GetClientRect(hwnd, &r);
        FillRect(dc, &r, g_whiteBrush);
        if (index < 0)
            return;
        bool fixed = g_keyFields[index].action == Shortcuts::Action::Count;
        bool recording = index == g_recording;
        bool focused = GetFocus() == hwnd;
        bool broken = !fixed && !ShortcutWorks(g_keyFields[index].action);
        {
            Gdiplus::Graphics graphics(dc);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            Gdiplus::SolidBrush fill(fixed ? Gdiplus::Color(255, 245, 245, 246) : Gdiplus::Color(255, 251, 251, 252));
            float width = recording || focused ? static_cast<float>(Scale(2)) : 1.0f;
            Gdiplus::Pen edge(recording || focused ? Argb(kAccent) : Gdiplus::Color(255, 200, 200, 204), width);
            FillRoundRect(graphics, &fill, &edge, Gdiplus::RectF(width / 2, width / 2,
                static_cast<float>(r.right) - width - 1, static_cast<float>(r.bottom) - width - 1), static_cast<float>(Scale(5)));
        }
        std::wstring text = FieldText(index);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, recording ? kAccent : fixed ? kSecondaryText : broken ? RGB(196, 43, 28) : RGB(26, 26, 26));
        HGDIOBJ old = SelectObject(dc, g_font);
        DrawTextW(dc, text.c_str(), -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(dc, old);
    }

    LRESULT CALLBACK KeyFieldProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        int index = FieldIndex(hwnd);
        bool recording = index >= 0 && index == g_recording;
        switch (msg)
        {
        case WM_PRINTCLIENT:
            DrawKeyField(hwnd, reinterpret_cast<HDC>(wParam));
            return 0;
        case WM_PAINT:
        {
            PAINTSTRUCT paint;
            HDC dc = BeginPaint(hwnd, &paint);
            DrawKeyField(hwnd, dc);
            EndPaint(hwnd, &paint);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_LBUTTONDOWN:
            if (index >= 0)
                StartRecording(index);
            return 0;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            if (msg == WM_KILLFOCUS && recording)
                StopRecording();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_GETDLGCODE:
        {
            if (recording)
                return DLGC_WANTALLKEYS;
            // Space or Enter on the focused field starts recording.
            auto *message = reinterpret_cast<const MSG *>(lParam);
            if (message != nullptr && message->message == WM_KEYDOWN &&
                (message->wParam == VK_SPACE || message->wParam == VK_RETURN))
            {
                return DLGC_WANTMESSAGE;
            }
            return 0;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        {
            if (!recording)
            {
                if (index >= 0 && (wParam == VK_SPACE || wParam == VK_RETURN))
                    StartRecording(index);
                return msg == WM_SYSKEYDOWN ? DefWindowProcW(hwnd, msg, wParam, lParam) : 0;
            }
            if (lParam & (1 << 30))
                return 0; // held down: repeats
            if (wParam == VK_PROCESSKEY)
            {
                // An input method took the key; ask for the one pressed.
                wParam = ImmGetVirtualKey(hwnd);
                if (wParam == 0 || wParam == VK_PROCESSKEY)
                    return 0;
            }
            UINT modifier = GenericModifier(wParam);
            if (modifier != 0)
            {
                // The first modifier may become a tap; a second one makes
                // it a combination still to come.
                g_recordOnlyModifier = g_recordModifier == 0;
                g_recordModifier = g_recordModifier == 0 ? modifier : g_recordModifier;
                return 0;
            }
            UINT held = HeldModifiers();
            if (wParam == VK_ESCAPE && held == 0)
            {
                StopRecording();
                return 0;
            }
            g_recordOnlyModifier = false;
            Recorded(Shortcuts::Key{ static_cast<UINT>(wParam), held });
            return 0;
        }
        case WM_KEYUP:
        case WM_SYSKEYUP:
        {
            if (!recording)
                return msg == WM_SYSKEYUP ? DefWindowProcW(hwnd, msg, wParam, lParam) : 0;
            UINT modifier = GenericModifier(wParam);
            if (modifier != 0 && g_recordOnlyModifier && modifier == g_recordModifier)
                Recorded(Shortcuts::Key{ modifier, 0 });
            else if (modifier != 0 && HeldModifiers() == 0)
            {
                g_recordModifier = 0; // several modifiers and no key: try again
                g_recordOnlyModifier = false;
            }
            return 0;
        }
        case WM_CHAR:
        case WM_SYSCHAR:
            return recording ? 0 : DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    void OnCommand(int id, int code)
    {
        switch (id)
        {
        case kIdNav:
            if (code == LBN_SELCHANGE)
            {
                LRESULT index = SendMessageW(g_nav, LB_GETCURSEL, 0, 0);
                if (index != LB_ERR)
                    ShowPage(static_cast<int>(SendMessageW(g_nav, LB_GETITEMDATA, index, 0)));
            }
            break;
        case kIdEnabled: Send(kMenuIdEnabled); break;
        case kIdAutoStart: Send(kMenuIdAutoStart); break;
        case kIdShowPopup: Send(kMenuIdShowPopup); break;
        case kIdMobile:
            LanguageState::WriteMobileCompletion(!LanguageState::MobileCompletion());
            SetToggle(g_rowMobile.control, LanguageState::MobileCompletion());
            break;
        case kIdSequences:
            if (TypingMemory::Enabled() && !TypingMemory::SetSequencesEnabled(!TypingMemory::SequencesEnabled()))
                MessageBoxW(g_window, L"Impossibile aggiornare la memoria personale.", L"OpenCorrect", MB_OK | MB_ICONWARNING);
            UpdateStates();
            break;
        case kIdAdaptive:
        case kIdResetMemory:
        {
            bool reset = id == kIdResetMemory;
            bool italianUi = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ITALIAN;
            if (reset && MessageBoxW(g_window, italianUi ? L"Azzerare preferenze, frequenze e sequenze di scrittura? Il dizionario personale rimane invariato."
                : L"Clear typing preferences, frequencies and sequences? Your personal dictionary will be preserved.",
                L"OpenCorrect", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) break;
            bool enabled = TypingMemory::Enabled();
            if (!TypingMemory::Configure(reset ? enabled : !enabled, reset))
                MessageBoxW(g_window, L"Impossibile aggiornare la memoria personale.", L"OpenCorrect", MB_OK | MB_ICONWARNING);
            UpdateStates();
            break;
        }
        case kIdGuide: Send(kMenuIdGuide); break;
        case kIdAutoDetect: Send(kMenuIdAutoDetect); break;
        case kIdLanguage:
            if (code == CBN_SELCHANGE)
            {
                LRESULT index = SendMessageW(g_rowLanguage.control, CB_GETCURSEL, 0, 0);
                if (index >= 0 && static_cast<size_t>(index) < g_languageChoices.size())
                {
                    LanguageState::Language language = g_languageChoices[index];
                    Send(language == LanguageState::Language::German ? kMenuIdGerman
                        : language == LanguageState::Language::Spanish ? kMenuIdSpanish
                        : language == LanguageState::Language::Italian ? kMenuIdItalian : kMenuIdEnglish);
                }
            }
            break;
        case kIdWrittenBase:
        case kIdWrittenBase + 1:
        case kIdWrittenBase + 2:
        case kIdWrittenBase + 3:
            Send(kMenuIdWrittenBase + static_cast<UINT>(g_writtenOrder[id - kIdWrittenBase]));
            FillShortcuts();
            break;
        case kIdTheme: case kIdOpacity: case kIdSize:
            if (code == CBN_SELCHANGE)
            {
                unsigned value = 0;
                for (int j=2; j>=0; --j)
                    value = 3*value + static_cast<unsigned>(SendMessageW(g_styleFields[j],CB_GETCURSEL,0,0));
                LanguageState::WriteBarStyle(value);
                InvalidateRect(g_preview,nullptr,TRUE);
            }
            break;
        case kIdStrong: Send(kMenuIdHighlightStrong); break;
        case kIdAppsSort:
            if (code == CBN_SELCHANGE)
            {
                WriteSortOrder(kSortAppsValue, SendMessageW(g_appsSort, CB_GETCURSEL, 0, 0) == 1
                    ? SortOrder::Alphabetical : SortOrder::Newest);
                FillApps();
            }
            break;
        case kIdWordsSort:
            if (code == CBN_SELCHANGE)
            {
                WriteSortOrder(kSortWordsValue, SendMessageW(g_wordsSort, CB_GETCURSEL, 0, 0) == 1
                    ? SortOrder::Alphabetical : SortOrder::Newest);
                FillWords();
            }
            break;
        case kIdTab:
        {
            bool enable = !LanguageState::AcceptWithTab();
            if (enable && Shortcuts::Holder({VK_TAB, 0}, Shortcuts::Action::Count) != Shortcuts::Action::Count)
            {
                SetKeysMessage(L"Tab in uso. Cambia prima la scorciatoia esistente.", true);
                break;
            }
            LanguageState::WriteAcceptWithTab(enable);
            bool saved = LanguageState::AcceptWithTab() == enable;
            SetKeysMessage(saved ? L"" : L"Impossibile salvare la preferenza Tab.", !saved);
            UpdateStates();
            break;
        }
        case kIdKeysReset:
        {
            LanguageState::WriteAcceptWithTab(false);
            std::wstring failed;
            for (int i = 0; i < static_cast<int>(Shortcuts::Action::Count); ++i)
            {
                auto action = static_cast<Shortcuts::Action>(i);
                Shortcuts::Key key = Shortcuts::Default(action);
                bool ok = g_hooks.setShortcut != nullptr ? g_hooks.setShortcut(action, key) : (Shortcuts::Write(action, key), true);
                if (!ok)
                    failed = Shortcuts::Name(key, TrayText::German(), TrayText::Italian());
            }
            SetKeysMessage(failed.empty() ? Pick(L"The default keys are back.", L"Die Standardtasten sind zur\x00FC" L"ck.", L"Tasti predefiniti ripristinati.")
                : failed + Pick(L" is in use by another app.", L" ist von einer anderen App belegt.", L" \u00e8 in uso in un\u2019altra app."), !failed.empty());
            UpdateStates();
            break;
        }
        case kIdShortcutsOn:
            LanguageState::WriteShortcuts(!LanguageState::IsShortcutsSetting());
            UpdateStates();
            break;
        case kIdShortcutAdd: AddShortcut(); break;
        case kIdShortcutRemove: RemoveCheckedShortcuts(); break;
        case kIdShortcutRestore: RestoreShippedShortcuts(); break;
        case kIdForget:
        {
            if (g_checkedWords.empty() || g_hooks.forgetWords == nullptr)
                break;
            std::vector<std::wstring> words = g_checkedWords;
            g_hooks.forgetWords(words);
            g_checkedWords.clear();
            g_listedWords.clear();
            FillWords();
            break;
        }
        case kIdForgetAll:
            Send(kMenuIdForgetAll);
            g_checkedWords.clear();
            g_listedWords.clear();
            FillWords();
            break;
        case kIdCheckUpdates: Send(kMenuIdCheckForUpdates); break;
        case kIdUpdateNow: Send(kMenuIdUpdateNow); break;
        case kIdDiagnostics: Send(kMenuIdDiagnostics); break;
        case kIdDiagnosticsOpen: Send(kMenuIdDiagnosticsOpen); break;
        case kIdDiagnosticsFolder: Send(kMenuIdDiagnosticsFolder); break;
        case kIdDiagnosticsClear: Send(kMenuIdDiagnosticsClear); break;
        case IDCANCEL:
            DestroyWindow(g_window);
            break;
        default:
            if (id >= kIdSwatchBase && id < kIdSwatchBase + HighlightColors::kCount)
            {
                Send(kMenuIdHighlightBase + (id - kIdSwatchBase));
                for (HWND swatch : g_swatches)
                    InvalidateRect(swatch, nullptr, FALSE);
            }
            break;
        }
    }

    LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
    {
        switch (msg)
        {
        case WM_COMMAND:
            OnCommand(LOWORD(wParam), HIWORD(wParam));
            return 0;

        case WM_NOTIFY:
        {
            auto *header = reinterpret_cast<NMHDR *>(lParam);
            if (header->hwndFrom == g_apps && header->code == LVN_ITEMCHANGED && !g_filling)
            {
                auto *change = reinterpret_cast<NMLISTVIEW *>(lParam);
                bool checkChanged = (change->uChanged & LVIF_STATE) &&
                    ((change->uNewState ^ change->uOldState) & LVIS_STATEIMAGEMASK) && change->uOldState != 0;
                if (checkChanged && change->iItem >= 0 && static_cast<size_t>(change->iItem) < g_listedApps.size() &&
                    g_hooks.setExcluded != nullptr)
                {
                    g_hooks.setExcluded(g_listedApps[change->iItem], ListView_GetCheckState(g_apps, change->iItem) != 0);
                }
            }
            if (header->hwndFrom == g_words && header->code == LVN_ITEMCHANGED && !g_filling)
            {
                auto *change = reinterpret_cast<NMLISTVIEW *>(lParam);
                bool checkChanged = (change->uChanged & LVIF_STATE) &&
                    ((change->uNewState ^ change->uOldState) & LVIS_STATEIMAGEMASK) && change->uOldState != 0;
                if (checkChanged && change->iItem >= 0 && static_cast<size_t>(change->iItem) < g_listedWords.size())
                {
                    const std::wstring &word = g_listedWords[change->iItem];
                    std::erase(g_checkedWords, word);
                    if (ListView_GetCheckState(g_words, change->iItem))
                        g_checkedWords.push_back(word);
                    UpdateForgetButton();
                }
            }
            if (header->hwndFrom == g_shortcutList && header->code == LVN_ITEMCHANGED && !g_filling)
            {
                auto *change = reinterpret_cast<NMLISTVIEW *>(lParam);
                bool checkChanged = (change->uChanged & LVIF_STATE) &&
                    ((change->uNewState ^ change->uOldState) & LVIS_STATEIMAGEMASK) && change->uOldState != 0;
                if (checkChanged && change->iItem >= 0 && static_cast<size_t>(change->iItem) < g_listedShortcuts.size())
                {
                    size_t index = static_cast<size_t>(change->iItem);
                    std::erase(g_checkedShortcuts, index);
                    if (ListView_GetCheckState(g_shortcutList, change->iItem))
                        g_checkedShortcuts.push_back(index);
                    UpdateShortcutButtons();
                }
            }
            if (header->hwndFrom == g_shortcutList && header->code == NM_CLICK)
            {
                auto *click = reinterpret_cast<NMITEMACTIVATE *>(lParam);
                LVHITTESTINFO hit{};
                hit.pt = click->ptAction;
                int index = ListView_SubItemHitTest(g_shortcutList, &hit);
                if (index >= 0 && !(hit.flags & LVHT_ONITEMSTATEICON))
                    ListView_SetCheckState(g_shortcutList, index, !ListView_GetCheckState(g_shortcutList, index));
            }
            // A click on the word itself checks it too, not only on the box.
            if (header->hwndFrom == g_words && header->code == NM_CLICK)
            {
                auto *click = reinterpret_cast<NMITEMACTIVATE *>(lParam);
                LVHITTESTINFO hit{};
                hit.pt = click->ptAction;
                int index = ListView_SubItemHitTest(g_words, &hit);
                if (index >= 0 && !(hit.flags & LVHT_ONITEMSTATEICON))
                    ListView_SetCheckState(g_words, index, !ListView_GetCheckState(g_words, index));
            }
            return 0;
        }

        case WM_DRAWITEM:
        {
            auto *item = reinterpret_cast<const DRAWITEMSTRUCT *>(lParam);
            if (item->CtlID == kIdPreview)
            {
                auto dc = item->hDC;
                int saved = SaveDC(dc);
                RECT r = item->rcItem;
                FillRect(dc,&r,GetSysColorBrush(COLOR_WINDOW));
                unsigned style = LanguageState::BarStyle();
                auto b = HighlightColors::Theme(style%3);
                auto h = LanguageState::HighlightSetting();
                auto colors = HighlightColors::Resolve(h.color,h.strong);
                int diameter = style % 3 == 0 ? r.bottom * 5 / 6 : r.bottom * 4 / 9;
                auto clip = CreateRoundRectRgn(0,0,r.right,r.bottom,diameter,diameter);
                SelectClipRgn(dc,clip);
                DeleteObject(clip);
                HighlightColors::Surface(dc,r,b);
                SetBkMode(dc,TRANSPARENT);
                HFONT font = CreateFontW(-Scale(13+3*static_cast<int>(style/9)),0,0,0,FW_MEDIUM,0,0,0,
                    DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
                SelectObject(dc,font);
                const wchar_t *sample[] = {L"giorn",L"giornata",L"giorno"};
                for (int j=0; j<3; ++j)
                {
                    RECT box{j*r.right/3,0,(j+1)*r.right/3,r.bottom};
                    if (j==1) HighlightColors::Pill(dc,box,h.color ? colors.fill : b.accent,style%3==0);
                    SetTextColor(dc,j==1 ? (h.color ? colors.text : b.onAccent) : b.ink);
                    DrawTextW(dc,sample[j],-1,&box,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
                }
                RestoreDC(dc,saved);
                DeleteObject(font);
            }
            else if (item->CtlType == ODT_LISTBOX)
                DrawNavItem(item);
            else if (item->CtlID >= kIdSwatchBase && item->CtlID < kIdSwatchBase + HighlightColors::kCount)
                DrawSwatch(item, static_cast<int>(item->CtlID - kIdSwatchBase));
            else
                DrawToggle(item);
            return TRUE;
        }

        case WM_CTLCOLORSTATIC:
        {
            HDC dc = reinterpret_cast<HDC>(wParam);
            HWND control = reinterpret_cast<HWND>(lParam);
            bool secondary = std::find(g_secondary.begin(), g_secondary.end(), control) != g_secondary.end();
            bool error = control == g_keysMessage && g_keysMessageIsError;
            SetTextColor(dc, error ? RGB(196, 43, 28) : secondary ? kSecondaryText : RGB(26, 26, 26));
            SetBkColor(dc, RGB(255, 255, 255));
            return reinterpret_cast<LRESULT>(g_whiteBrush);
        }

        case WM_CTLCOLORLISTBOX:
            if (reinterpret_cast<HWND>(lParam) == g_nav)
            {
                SetBkColor(reinterpret_cast<HDC>(wParam), kNavBackground);
                return reinterpret_cast<LRESULT>(g_navBrush);
            }
            break;

        case WM_ERASEBKGND:
        {
            HDC dc = reinterpret_cast<HDC>(wParam);
            RECT client{};
            GetClientRect(hwnd, &client);
            RECT nav = client;
            nav.right = Scale(kNavWidth);
            FillRect(dc, &nav, g_navBrush);
            RECT content = client;
            content.left = nav.right;
            FillRect(dc, &content, g_whiteBrush);
            return 1;
        }

        case WM_DPICHANGED:
        {
            g_dpi = HIWORD(wParam);
            MakeFonts();
            SetFonts();
            auto *suggested = reinterpret_cast<const RECT *>(lParam);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
            Layout();
            InvalidateRect(hwnd, nullptr, TRUE);
            return 0;
        }

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            StopRecording();
            g_window = nullptr;
            g_controls.clear();
            g_secondary.clear();
            g_listedApps.clear();
            g_listedWords.clear();
            g_checkedWords.clear();
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

namespace SettingsWindow
{
    void Show(HINSTANCE instance, const Hooks &hooks)
    {
        g_hooks = hooks;
        if (g_window != nullptr)
        {
            ShowWindow(g_window, SW_RESTORE);
            SetForegroundWindow(g_window);
            UpdateStates();
            return;
        }

        static bool registered = false;
        if (!registered)
        {
            INITCOMMONCONTROLSEX controls{ sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES };
            InitCommonControlsEx(&controls);
            WNDCLASSEXW windowClass{};
            windowClass.cbSize = sizeof(windowClass);
            windowClass.lpfnWndProc = WindowProc;
            windowClass.hInstance = instance;
            windowClass.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_OPENCORRECT));
            windowClass.hIconSm = static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_OPENCORRECT),
                IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED));
            windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            windowClass.lpszClassName = L"CorrettoreItalianoSettings";
            RegisterClassExW(&windowClass);
            WNDCLASSEXW fieldClass{};
            fieldClass.cbSize = sizeof(fieldClass);
            fieldClass.lpfnWndProc = KeyFieldProc;
            fieldClass.hInstance = instance;
            fieldClass.hCursor = LoadCursorW(nullptr, IDC_HAND);
            fieldClass.lpszClassName = kKeyFieldClass;
            RegisterClassExW(&fieldClass);
            registered = true;
        }
        if (g_whiteBrush == nullptr)
            g_whiteBrush = CreateSolidBrush(RGB(255, 255, 255));
        if (g_navBrush == nullptr)
            g_navBrush = CreateSolidBrush(kNavBackground);

        // On the monitor the mouse is on (the tray icon's), at its DPI.
        POINT cursor{};
        GetCursorPos(&cursor);
        HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{ sizeof(info) };
        GetMonitorInfoW(monitor, &info);
        UINT dpiX = 96, dpiY = 96;
        GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
        g_dpi = dpiX;

        DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
        RECT frame{ 0, 0, Scale(kClientWidth), Scale(kClientHeight) };
        AdjustWindowRectExForDpi(&frame, style, FALSE, WS_EX_CONTROLPARENT, g_dpi);
        int width = frame.right - frame.left;
        int height = frame.bottom - frame.top;
        int x = info.rcWork.left + (info.rcWork.right - info.rcWork.left - width) / 2;
        int y = info.rcWork.top + (info.rcWork.bottom - info.rcWork.top - height) / 2;
        if (g_offScreen)
        {
            x = info.rcMonitor.left - width - 100;
            y = info.rcMonitor.top;
        }
        std::wstring title = std::wstring(Product::kDisplayName) + (TrayText::Italian() ? L" 2.0 (anteprima) \u2014 " : L" 2.0 Preview - ") +
            (Pick(L"settings", L"Einstellungen", L"Impostazioni"));
        g_window = CreateWindowExW(WS_EX_CONTROLPARENT, L"CorrettoreItalianoSettings", title.c_str(), style, x, y, width, height,
            nullptr, nullptr, instance, nullptr);
        if (g_window == nullptr)
            return;
        // Created on the monitor's DPI already; a different one moves it there.
        g_dpi = GetDpiForWindow(g_window);
        MakeFonts();
        CreateControls();
        SetFonts();
        Layout();
        ShowPage(kGeneral);
        if (g_offScreen)
        {
            ShowWindow(g_window, SW_SHOWNOACTIVATE);
            return;
        }
        ShowWindow(g_window, SW_SHOW);
        SetForegroundWindow(g_window);
        SetFocus(g_nav);
    }

    void Refresh()
    {
        if (g_window != nullptr)
            UpdateStates();
    }

    bool HandleDialogMessage(MSG *msg)
    {
        // Recording a key: every key goes to the field as it is, untranslated
        // (no Alt menu, no Tab to the next control, no characters).
        if (g_window != nullptr && g_recording >= 0 && msg->message >= WM_KEYFIRST && msg->message <= WM_KEYLAST)
        {
            SendMessageW(g_keyFields[g_recording].field, msg->message, msg->wParam, msg->lParam);
            return true;
        }
        return g_window != nullptr && IsDialogMessageW(g_window, msg) != FALSE;
    }

    bool SaveScreenshots(HINSTANCE instance, const Hooks &hooks, const std::wstring &folder)
    {
        static const wchar_t *const kFiles[kPageCount] = { L"general", L"language", L"appearance", L"keys", L"shortcuts",
            L"apps", L"words", L"updates", L"diagnostics" };
        CLSID png{};
        UINT count = 0, size = 0;
        Gdiplus::GetImageEncodersSize(&count, &size);
        std::vector<BYTE> buffer(size);
        auto *encoders = reinterpret_cast<Gdiplus::ImageCodecInfo *>(buffer.data());
        bool found = size > 0 && Gdiplus::GetImageEncoders(count, size, encoders) == Gdiplus::Ok;
        for (UINT i = 0; found && i < count; ++i)
        {
            if (wcscmp(encoders[i].MimeType, L"image/png") == 0)
                png = encoders[i].Clsid;
        }
        g_offScreen = true;
        Show(instance, hooks);
        g_offScreen = false;
        if (g_window == nullptr || !found)
            return false;
        bool saved = true;
        for (int page = 0; page < kPageCount; ++page)
        {
            if (!PageExists(page))
                continue;
            ShowPage(page);
            // Two words checked, to show what that looks like.
            if (page == kWords)
            {
                for (int i = 0; i < 3 && i < ListView_GetItemCount(g_words); i += 2)
                    ListView_SetCheckState(g_words, i, TRUE);
            }
            RedrawWindow(g_window, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
            RECT client{};
            GetClientRect(g_window, &client);
            HDC screen = GetDC(nullptr);
            HDC memory = CreateCompatibleDC(screen);
            HBITMAP bitmap = CreateCompatibleBitmap(screen, client.right, client.bottom);
            HGDIOBJ old = SelectObject(memory, bitmap);
            // Draw the current page directly. PrintWindow can reuse tiles
            // from an earlier page before the compositor has presented it.
            SendMessageW(g_window, WM_ERASEBKGND, reinterpret_cast<WPARAM>(memory), 0);
            for (const auto &control : g_controls)
            {
                if (!IsWindowVisible(control.hwnd)) continue;
                RECT box{};
                GetWindowRect(control.hwnd, &box);
                MapWindowPoints(nullptr, g_window, reinterpret_cast<POINT *>(&box), 2);
                int state = SaveDC(memory);
                IntersectClipRect(memory, box.left, box.top, box.right, box.bottom);
                SetViewportOrgEx(memory, box.left, box.top, nullptr);
                SendMessageW(control.hwnd, WM_PRINT, reinterpret_cast<WPARAM>(memory),
                    PRF_NONCLIENT | PRF_CLIENT | PRF_ERASEBKGND | PRF_CHILDREN);
                RestoreDC(memory, state);
            }
            SelectObject(memory, old);
            Gdiplus::Bitmap image(bitmap, nullptr);
            std::wstring path = folder + L"\\" + kFiles[page] + L".png";
            saved = image.Save(path.c_str(), &png, nullptr) == Gdiplus::Ok && saved;
            DeleteObject(bitmap);
            DeleteDC(memory);
            ReleaseDC(nullptr, screen);
        }
        DestroyWindow(g_window);
        return saved;
    }
}
