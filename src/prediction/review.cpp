#include "writing.h"
#include "casing.h"
#include <algorithm>
#include <array>

namespace Writing {
namespace {
using View=std::wstring_view;
bool alpha(wchar_t c) {
    auto base=Casing::Base(Casing::Lower(c));
    return base>=L'a' && base<=L'z';
}
struct Tip { View original,rewrite; };
constexpr Tip tips[]={
    {L"al fine di",L"per"}, {L"nel caso in cui",L"se"}, {L"in data odierna",L"oggi"},
    {L"effettuare una verifica",L"verificare"}, {L"dare comunicazione",L"comunicare"},
    {L"salire su",L"salire"}, {L"collaborare insieme",L"collaborare"},
    {L"scendere giù",L"scendere"}, {L"entrare dentro",L"entrare"},
    {L"uscire fuori",L"uscire"}, {L"ritornare indietro",L"tornare"},
    {L"prendere una decisione",L"decidere"}, {L"con la presente siamo a comunicare",L"comunichiamo"},
    {L"ti faccio sapere",L"ti aggiornerò"}, {L"fammi sapere",L"attendo un tuo riscontro"},
    {L"appena possibile",L"entro una data concordata"}, {L"mi serve subito",L"potresti inviarmelo oggi?"},
    {L"alla luce del fatto che",L"poiché"}, {L"procedere con il pagamento",L"pagare"}
};
bool containsWords(View text, View item) {
    for (size_t i=0;(i=text.find(item,i))!=View::npos;++i) {
        size_t end=i+item.size();
        if ((!i || !alpha(text[i-1])) && (end==text.size() || !alpha(text[end]))) return true;
    }
    return false;
}
}

// The review is opt-in. Return only counts and built-in advice, never excerpts.
std::wstring Review(View text) {
    if (text.size()>16000) return L"Il limite è di 16.000 caratteri. Dividi il testo in più parti.";
    std::wstring lower(text);
    std::transform(lower.begin(),lower.end(),lower.begin(),Casing::Lower);
    size_t words=0, sentences=0, longest=0, current=0, longCount=0, repeatedStarts=0, run=0;
    View initial, prior;
    auto close=[&]{
        if (!current) return;
        ++sentences;
        longest=std::max(longest,current);
        if (current>30) ++longCount;
        run=initial==prior ? run+1 : 1;
        if (run==3) ++repeatedStarts;
        prior=initial;
        current=0;
    };
    bool extraSpace=false;
    for (size_t i=0;i<lower.size();) {
        auto c=lower[i];
        if (alpha(c)) {
            size_t begin=i++;
            while (i<lower.size() && (alpha(lower[i]) ||
                ((lower[i]==L'\'' || lower[i]==0x2019) && i+1<lower.size() && alpha(lower[i+1])))) ++i;
            if (!current) initial=View(lower).substr(begin,i-begin);
            ++words;
            ++current;
        } else {
            if (i && lower[i-1]==L' ' && View(L",.;:!?").find(c)!=View::npos) extraSpace=true;
            if (c==L'!' || c==L'?' || c==L'\n' ||
                (c==L'.' && (i+1==lower.size() || View(L" \t\r\n").find(lower[i+1])!=View::npos))) close();
            ++i;
        }
    }
    close();
    if (!words) return L"Inserisci un testo in italiano da analizzare.";
    auto has=[&](View item){return containsWords(lower,item);};
    bool informal=has(L"ciao") || has(L"ehi") || has(L"fammi sapere") || lower.find(L"!!")!=View::npos;
    bool formal=has(L"gentile") || has(L"egregio") || has(L"cordiali saluti") || has(L"distinti saluti");
    std::wstring result=L"Parole "+std::to_wstring(words)+L"    Frasi "+std::to_wstring(sentences)+
        L"    Media "+std::to_wstring((words+sentences/2)/sentences)+L" parole per frase\n";
    result+=L"Leggibilità · frase più lunga di "+std::to_wstring(longest)+L" parole\n";
    result+=L"Tono indicativo · ";
    result+=formal && informal ? L"misto" : formal ? L"formale" : informal ? L"informale" : L"neutro";
    result+=L"\n\n";
    size_t start=result.size();
    if (longCount) result+=L"Prova a dividere le frasi oltre 30 parole ("+std::to_wstring(longCount)+L").\n";
    if (repeatedStarts) result+=L"Tre o più frasi consecutive iniziano con la stessa parola. Prova a variare l’attacco.\n";
    if (extraSpace) result+=L"Controlla gli spazi prima dei segni di punteggiatura.\n";
    if (lower.find(L"!!")!=View::npos) result+=L"Per un tono professionale, valuta un solo punto esclamativo.\n";
    if (formal && informal) result+=L"Verifica che saluto e congedo usino lo stesso registro.\n";
    bool first=true;
    for (auto &tip : tips) {
        if (!has(tip.original)) continue;
        if (first) result+=L"Alternative da valutare nel contesto\n";
        first=false;
        result+=std::wstring(tip.original)+L" → "+std::wstring(tip.rewrite)+L"\n";
    }
    if (result.size()==start) result+=L"Nessun suggerimento di stile per le regole disponibili.";
    return result;
}
}
