#include "../macos/Session.h"
#include <iostream>
#include <stdexcept>
using namespace MacTyping;

static int passed;
static void check(bool result, const char *test)
{
    if (!result) throw std::runtime_error(test);
    ++passed;
}

int main(int argc, char **argv)
{
    SuggestionEngine engine;
    check(argc == 2 && engine.Load(Utf8ToWide(argv[1]), L"it_IT"), "dictionary");
    check(engine.NextItalian(L"Abbiamo ").at(0) == L"bisogno", "public model");
    TypingMemory::Profile memory;
    Session s;
    auto show = [&](std::wstring text, bool mobile = true) {
        s.update(engine, memory, text, text.size(), mobile);
    };
    s.update(engine, memory, L"anch", 120, true);
    check(!s.active && s.labels[1].empty(), "do not replace partial words on truncated reads");
    show(L"voglio anch");
    check(s.labels[1] == L"anche" && s.active, "center");
    check(!s.matches(L"voglio anca", 11) && !s.matches(L"voglio anch", 15), "stale snapshot");
    auto change = s.key(L' ');
    check(change.remove == 4 && change.insert == L"anche ", "space");
    show(L"voglio anche ");
    s.applied(change);
    check(s.key(L'.').remove == 1 && s.key(L'.').insert == L".", "punctuation");
    auto undo = s.key(27);
    check(undo.remove == 6 && undo.insert == L"anch" && undo.learn, "undo");
    memory.Add(undo.learn);
    memory.Add(undo.learn);
    show(L"voglio anch");
    check(!s.active && s.key(L' ').insert == L" ", "two rejections");
    memory = {};
    show(L"voglio anch", false);
    check(!s.active, "completion disabled");
    show(L"1 perche");
    check(s.key(L' ').insert == L"perch\u00e9 ", "accent");
    show(L"Buona ");
    check(s.labels[1] == L"giornata" && s.key(L' ').insert == L" ", "next is click only");
    auto pick = s.pick(0);
    check(pick.insert == L"serata " && pick.learn, "explicit choice");
    memory.Add(pick.learn);
    memory.Add(pick.learn);
    show(L"Buona ");
    check(s.labels[1] == L"serata", "personal ranking");
    show(L"Buona");
    auto mark = s.key(L'!');
    check(mark.learn != 0, "valid punctuation");
    for (int i=0; i<3; ++i) memory.Add(mark.learn);
    show(L"Buona ");
    check(s.pick(2).insert == L"! " && s.pick(2).remove == 1, "mark replaces blank");
    show(L"nome@anch");
    check(!s.active && !s.key(L',').learn, "structured input");
    show(L"Oggi \u00e8 una splendida giorn");
    check(s.labels[1] == L"giornata", "phrase");
    s = {};
    check(!s.matches(L"", 0) && s.pick(1).insert.empty() && s.key(27).insert.empty(), "focus loss");
    std::cout << passed << " macOS session checks passed\n";
}
