#include "suggestion_engine.h"
// The WPF dispatcher serializes calls. Return three labels and a mode:
 // 0 = passive, 1 = Space accepts the middle candidate, 2 = next word.
 // The caller supplies 2048 UTF-16 code units. No C++ exception crosses the ABI.
extern "C" __declspec(dllexport) int Query(const wchar_t* dir,const wchar_t* input,const wchar_t* language,wchar_t* out) noexcept {
 try {
 static std::unique_ptr<SuggestionEngine> engine;
 static std::wstring loaded;
 if(!engine || loaded!=language){
 auto candidate=std::make_unique<SuggestionEngine>();
 if(!candidate->Load(dir,language))return 0;
 engine=std::move(candidate); loaded=language;
 }
 std::wstring text(input);
 auto s=engine->Suggest(text,true,true);
 auto n=engine->NextItalian(text);
 std::wstring line;
 if(n.size()==3)line=n[1]+L"|"+n[0]+L"|"+n[2]+L"|2";
 else if(s.word.find(L'|')==std::wstring::npos)line=s.word+L"|"+s.middle+L"|"+s.right+(s.middleIsActive?L"|1":L"|0");
 else line=L"|||0";
 return wcscpy_s(out,2048,line.c_str())==0;
 }catch(...){return 0;}
}
