// Compiled into a separate test binary. No live input sources are changed.
#define OC_TESTING 1
#import "../macos/OpenCorrect.mm"
#include <cassert>

// Use a real AppKit text storage and replacement implementation. Only
// the range query needs adapting from NSTextInputClient to IMKTextInput.
@interface TextDocument : NSTextView
@end
@implementation TextDocument
- (NSAttributedString *)attributedSubstringFromRange:(NSRange)range {
    return [self attributedSubstringForProposedRange:range actualRange:nullptr];
}
- (NSInteger)length { return (NSInteger)self.string.length; }
@end

@interface Probe : NSObject
@property(copy) NSString *text;
@property NSRange selection;
@property BOOL marked;
@property BOOL reject;
@end
@implementation Probe
- (NSRange)selectedRange { return _selection; }
- (NSRange)markedRange { return NSMakeRange(_marked ? 0 : NSNotFound, _marked ? 1 : 0); }
- (BOOL)hasMarkedText { return _marked; }
- (NSAttributedString *)attributedSubstringFromRange:(NSRange)range {
    if (NSMaxRange(range) > _text.length) return nil;
    return [[NSAttributedString alloc] initWithString:[_text substringWithRange:range]];
}
- (void)insertText:(NSString *)s replacementRange:(NSRange)r {
    if (_reject) return;
    if (r.location == NSNotFound) r = _selection;
    self.text = [_text stringByReplacingCharactersInRange:r withString:s];
    _selection = NSMakeRange(r.location+s.length, 0);
}
@end

int main(int argc, char **argv) {
    @autoreleasepool {
        assert(argc == 2 && engine.Load(Utf8ToWide(argv[1]), L"it_IT"));
        NSString *suite = [@"OpenCorrect.tests." stringByAppendingString:NSUUID.UUID.UUIDString];
        prefs = [[NSUserDefaults alloc] initWithSuiteName:suite];
        configure();
        assert(![prefs boolForKey:@"Personal"]);
        [NSApplication sharedApplication];
        TextDocument *doc = [[TextDocument alloc] initWithFrame:NSMakeRect(0,0,500,180)];
        doc.automaticSpellingCorrectionEnabled = NO;
        doc.automaticTextReplacementEnabled = NO;
        doc.string = @"👋 voglio ";
        doc.selectedRange = NSMakeRange(doc.string.length,0);
        OCEditor *native = [OCEditor new];
        for (auto c : std::wstring(L"anch ")) assert([native type:c client:doc]);
        assert([doc.string isEqual:@"👋 voglio anche "]);
        assert([native type:'.' client:doc] && [doc.string isEqual:@"👋 voglio anche."]);
        doc.selectedRange = NSMakeRange(5,0);
        assert(![native type:' ' client:doc]);
        puts("PASS: real NSTextView, completion, punctuation and mid-word guard");
        Probe *p = [Probe new];
        p.text = @"👋 voglio ";
        p.selection = NSMakeRange(p.text.length, 0);
        OCEditor *editor = [OCEditor new];
        for (auto c : std::wstring(L"anch ")) assert([editor type:c client:p]);
        assert([p.text isEqual:@"👋 voglio anche "]);
        assert([editor type:27 client:p] && [p.text isEqual:@"👋 voglio anch"]);
        assert(![prefs objectForKey:@"Profile"]);
        p.text = @"Buona";
        p.selection = NSMakeRange(5, 0);
        assert([editor type:' ' client:p]);
        p.selection = NSMakeRange(1, 0);
        assert(![editor choose:1 client:p] && [p.text isEqual:@"Buona "]);
        p.selection = NSMakeRange(0, 3);
        assert(![editor type:'a' client:p]);
        p.marked = YES;
        p.selection = NSMakeRange(p.text.length, 0);
        assert(![editor type:'a' client:p]);
        p.marked = NO;
        [prefs setBool:YES forKey:@"Personal"];
        p.text = @"Buona";
        p.selection = NSMakeRange(5,0);
        assert([editor type:' ' client:p]);
        p.reject = YES;
        [editor choose:0 client:p];
        assert(![prefs objectForKey:@"Profile"] && [p.text isEqual:@"Buona "]);
        p.reject = NO;
        for (int i=0; i<2; ++i) {
            p.text = @"Buona";
            p.selection = NSMakeRange(5,0);
            assert([editor type:' ' client:p] && [editor choose:0 client:p]);
            assert([p.text isEqual:@"Buona serata "]);
        }
        assert([prefs dataForKey:@"Profile"].length == 2048);
        profile = {};
        configure();
        assert(profile.Count(TypingMemory::Key(TypingMemory::Kind::Choice,L"buona",L"serata")) == 2);
        [prefs setBool:NO forKey:@"Personal"];
        configure();
        assert(!profile.entries.back());
        [prefs setBool:YES forKey:@"Personal"];
        resetMemory();
        configure();
        assert(!profile.entries.back() && ![prefs objectForKey:@"Profile"]);
        [prefs removePersistentDomainForName:suite];
        puts("PASS: synthetic AppKit client, UTF-16, Space, undo, focus, selection, marked text and preferences");
    }
}
