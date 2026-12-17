#include "../src/prediction/suggestion_engine.h"
#include "../src/prediction/utf8.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>

static int passed, failed;
static void check(bool ok, const std::string &name) {
    if (ok) ++passed;
    else { ++failed; std::cerr << "FAIL " << name << '\n'; }
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    auto dir = Utf8ToWide(argv[1]);
    SuggestionEngine engine;
    if (!engine.Load(dir, L"it_IT")) return 3;
    auto corrected = [&](std::wstring text, std::wstring target) {
        for (bool mobile : {false,true}) {
            auto s = engine.Suggest(text,true,mobile);
            check(s.middleIsActive && s.middle == target, WideToUtf8(text)+" -> "+WideToUtf8(target));
        }
    };
    corrected(L"sono daccordo",L"d'accordo");
    corrected(L"scrivo perche",L"perch\u00e9");
    corrected(L"non so perch\u00e8",L"perch\u00e9");
    corrected(L"va piu",L"pi\u00f9");
    corrected(L"ho gia",L"gi\u00e0");
    corrected(L"un caffe",L"caff\u00e8");
    corrected(L"scrivo cioe",L"cio\u00e8");
    corrected(L"ti scrivo affinche",L"affinch\u00e9");
    for (auto text : {L"il pero", L"lui da", L"casa e", L"si vede", L"il po", L"vai piano piano",
                      L"su https://example.com/piu", L"mail@caffe", L"un po'", L"la casa"})
        check(!engine.Suggest(text,true).middleIsActive,WideToUtf8(text));
    std::ifstream input(std::string(argv[1])+"it_IT_contractions.txt");
    std::set<std::string> keys, targets;
    for (std::string line; std::getline(input,line);) {
        std::istringstream row(line);
        std::string from,to,extra;
        if (!(row>>from>>to)) { check(false,"invalid row"); continue; }
        check(!(row>>extra) && from!=to && keys.insert(from).second,"mapping "+from);
        targets.insert(to);
        corrected(L"test "+Utf8ToWide(from), Utf8ToWide(to));
    }
    check(keys.size()>=300,"300+ explicit corrections");
    for (const auto &t : targets) check(!keys.count(t),"no chained correction "+t);
    auto phrase = [&](std::wstring before, std::wstring original, std::wstring replacement, bool active) {
        auto s = engine.Suggest(before,true,true);
        check(s.word==original && s.middle==replacement && s.middleIsActive==active &&
              s.wordStart+original.size()==before.size() && before.ends_with(original) && (!s.learnIfKept || original==L"p\u00f2"),
              WideToUtf8(before)+" => "+WideToUtf8(replacement));
    };
    phrase(L"un p\u00f2",L"p\u00f2",L"po'",true);
    phrase(L"Qual'\u00e8",L"Qual'\u00e8",L"Qual \u00e8",true);
    phrase(L"Non so qual\u2019\u00e8",L"qual\u2019\u00e8",L"qual \u00e8",true);
    phrase(L"Ho un amica",L"un amica",L"un'amica",false);
    phrase(L"Io o fatto",L"Io o fatto",L"Io ho fatto",false);
    phrase(L"Lui a detto",L"Lui a detto",L"Lui ha detto",false);
    phrase(L"Loro anno fatto",L"Loro anno fatto",L"Loro hanno fatto",false);
    phrase(L"Mi ai chiamato",L"Mi ai chiamato",L"Mi hai chiamato",false);
    phrase(L"Lo visto",L"Lo visto",L"L'ho visto",false);
    phrase(L"Ce qualcuno",L"Ce qualcuno",L"C'\u00e8 qualcuno",false);
    phrase(L"Se e vero",L"Se e vero",L"Se \u00e8 vero",false);
    phrase(L"un altra",L"un altra",L"un'altra",false);
    phrase(L"ho visto il il",L"il il",L"il",false);
    phrase(L"parla perch\u00e9 perch\u00e9",L"perch\u00e9 perch\u00e9",L"perch\u00e9",false);
    phrase(L"Ciao,come",L"Ciao,come",L"Ciao, come",false);
    phrase(L"Ciao ,come",L"Ciao ,come",L"Ciao, come",false);
    phrase(L"Ciao  Marco",L"Ciao  Marco",L"Ciao Marco",false);
    for(auto text : {L"piano piano", L"man mano", L"cos\u00ec cos\u00ec", L"quasi quasi",
         L"un amico",L"il mio anno", L"casa e lavoro",L"via via", L"il ilx", L"\u20ac 1,23",
         L"example.com", L"mail@host,come",L"c:/un amica",L"foo_un amica",L"v2.0.4",L"12:30"})
        check(engine.Suggest(text,true).word.find_first_of(L" ,:")==std::wstring::npos, "guard "+WideToUtf8(text));
    check(engine.Suggest(L"un amica",false).word!=L"un amica","truncated left boundary");
    Writing::Options opts;
    check(Writing::Parse(L"test frase => forma nuova\r\n-ripetizione\r\n@posta.exe=professionale",L"POSTA.EXE",opts) &&
          opts.mode==Writing::Mode::Professional,"per-app configuration");
    engine.SetWriting(opts);
    phrase(L"test frase", L"test frase",L"forma nuova",false);
    check(!engine.Suggest(L"ho il il",true).phrase,"disabled rule");
    check(!engine.Suggest(L"mail@test frase",true).phrase,"no custom match in an address");
    check(!Writing::Parse(L"a.* => input",L"",opts) && !Writing::Parse(L"-inesistente",L"",opts) &&
          !Writing::Parse(std::wstring(4097,L'a'),L"",opts) && !Writing::Parse(L"@app=bad",L"",opts) &&
          !Writing::Parse(L"foo => bar\nfoo => spam",L"",opts),"invalid directives rejected");
    check(Writing::Parse(L"",L"Code.exe",opts) && opts.mode==Writing::Mode::Technical,"IDE preset");
    engine.SetWriting(opts);
    check(!engine.Suggest(L"Ciao,come",true).phrase,"technical mode avoids punctuation");
    check(Writing::Parse(L"",L"whatsapp.exe",opts) && opts.mode==Writing::Mode::Chat,"chat preset");
    engine.SetWriting(opts);
    check(!engine.Suggest(L"il il",true).phrase,"chat keeps repetitions");
    check(Writing::Parse(L"@editor.exe=off",L"editor.exe",opts),"off profile");
    engine.SetWriting(opts);
    check(engine.WritingOff() && engine.Suggest(L"va piu",true).word.empty() &&
          engine.NextItalian(L"Buona ").empty(),"off means no suggestions");
    check(Writing::Parse(L"-parola piu",L"",opts),"disable a single correction");
    engine.SetWriting(opts);
    check(!engine.Suggest(L"va piu",true).middleIsActive,"disabled exact mapping");
    engine.SetWriting({});
    check(Writing::Parse(L"@predictiveinputtray.exe=generale",L"PredictiveInputTray.exe",opts)
          && opts.mode==Writing::Mode::Off,"never learn in the review window");
    check(Writing::Review(L"   ").find(L"Inserisci")!=std::wstring::npos,"empty text");
    check(Writing::Review(std::wstring(16001,L'a')).find(L"16.000")!=std::wstring::npos,"length limit");
    auto report=Writing::Review(L"In data odierna devo effettuare una verifica al fine di collaborare insieme.");
    for (auto item : {L"oggi", L"verificare", L"per", L"collaborare", L"Leggibilità", L"Tono", L"Parole"})
        check(report.find(item)!=std::wstring::npos,"review "+WideToUtf8(item));
    check(Writing::Review(L"Ciao!!!").find(L"informale")!=std::wstring::npos,"informal tone");
    check(Writing::Review(L"Gentile cliente, cordiali saluti.").find(L"formale")!=std::wstring::npos,"formal tone");
    check(Writing::Review(L"Ciao. Domani parto.").find(L"Frasi 2")!=std::wstring::npos,"sentence count");
    check(Writing::Review(L"Il totale è 12,40 euro.").find(L"Frasi 1")!=std::wstring::npos,"decimal");
    check(Writing::Review(L"Domani vado. Domani torno. Domani parto.").find(L"iniziano")!=std::wstring::npos,"repeated starts");
    std::wstring longText;
    for (int i=0;i<42;++i) longText+=L"parola ";
    check(Writing::Review(longText).find(L"dividere")!=std::wstring::npos,"long sentence");
    auto clean=Writing::Review(L"tramite mail@esempio.it e https://example.com");
    check(clean.find(L"mail@")==std::wstring::npos,"no echo of private text");
    phrase(L"Tutto bene .",L"bene .",L"bene.",false);
    phrase(L"Come stai ?",L"stai ?",L"stai?",false);
    phrase(L"Va bene...ci",L"bene...ci",L"bene... ci",false);
    check(!engine.Suggest(L"v2.0 .",true).phrase,"version guard");
    check(!engine.Suggest(L"foo@bar .",true).phrase,"email guard");
    check(!engine.Suggest(L"123,45",true).phrase,"decimal guard");
    check(!engine.Suggest(L"codice/qual'è",true).phrase,"path guard");
    check(!engine.Suggest(L"il il",false).phrase,"uncertain beginning of duplicate");
    check(Writing::Parse(L"-un amica",L"",opts),"disable individual phrase");
    engine.SetWriting(opts);
    check(!engine.Suggest(L"un amica",true).phrase && engine.Suggest(L"un altra",true).phrase,"sibling rule remains");
    check(Writing::Parse(L"",L"outlook.exe",opts),"mail preset");
    engine.SetWriting(opts);
    phrase(L"Buongiorno Marco",L"Buongiorno Marco",L"Buongiorno, Marco",false);
    engine.SetWriting({});
    auto before=std::chrono::steady_clock::now();
    for (unsigned i=0;i<5000;i++) (void)engine.Suggest(L"Loro anno fatto",true,true);
    auto us=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-before).count()/5000;
    std::cout << "Mean Italian phrase query (us): " << us << '\n';
    std::cout << keys.size() << " mappings, " << passed << " passed, " << failed << " failed\n";
    return failed ? 1 : 0;
}
