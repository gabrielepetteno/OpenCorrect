#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#import <InputMethodKit/InputMethodKit.h>
#import <Carbon/Carbon.h>
#include "Session.h"
#include <cstring>

using namespace MacTyping;
static SuggestionEngine engine;
static NSUserDefaults *prefs;
static TypingMemory::Profile profile;
static NSUInteger generation;

static void configure() {
    ++generation;
    [prefs registerDefaults:@{@"Enabled":@YES, @"Bar":@YES, @"Mobile":@YES, @"Personal":@NO}];
    profile = {};
    if (![prefs boolForKey:@"Personal"]) return;
    NSData *data = [prefs dataForKey:@"Profile"];
    if (data.length == sizeof(profile.entries))
        std::memcpy(profile.entries.data(), data.bytes, data.length);
}

static void resetMemory() {
    ++generation;
    profile = {};
    [prefs removeObjectForKey:@"Profile"];
}

static NSString *nativeString(const std::wstring &s) {
    auto bytes = WideToUtf8(s);
    return [[NSString alloc] initWithBytes:bytes.data() length:bytes.size() encoding:NSUTF8StringEncoding];
}

static bool allowed(id client) {
    if (!client || IsSecureEventInputEnabled() || ![prefs boolForKey:@"Enabled"]) return false;
    if ([client respondsToSelector:@selector(hasMarkedText)] && [client hasMarkedText]) return false;
    return [(id<IMKTextInput>)client markedRange].length == 0;
}

// Never request a full document. Read at most 96 UTF-16 units before an
// insertion point. Defer to the host for selections and mid-word edits.
static bool snapshot(id<IMKTextInput> client, std::wstring &text, NSUInteger &pos) {
    if (!allowed(client)) return false;
    NSRange sel = [client selectedRange];
    if (sel.length || sel.location == NSNotFound || sel.location > NSIntegerMax-256) return false;
    pos = sel.location;
    NSUInteger count = MIN(pos, 96UL);
    text.clear();
    if (count) {
        NSString *s = [client attributedSubstringFromRange:NSMakeRange(pos-count, count)].string;
        if (s.length != count) return false;
        text.reserve(count);
        for (NSUInteger i=0; i<count; ++i) text.push_back([s characterAtIndex:i]);
    }
    if ([(id)client respondsToSelector:@selector(length)] && [client length] > (NSInteger)pos) {
        NSString *after = [client attributedSubstringFromRange:NSMakeRange(pos,1)].string;
        if (after.length != 1 || ![[NSCharacterSet whitespaceAndNewlineCharacterSet]
                                    characterIsMember:[after characterAtIndex:0]]) return false;
    }
    return YES;
}

@interface OCEditor : NSObject {
@public
    Session state;
    NSUInteger cursor;
    NSUInteger revision;
}
- (BOOL)type:(wchar_t)c client:(id)client;
- (BOOL)choose:(NSUInteger)i client:(id)client;
@end

@implementation OCEditor
- (BOOL)apply:(const Edit &)e client:(id<IMKTextInput>)client text:(std::wstring &)text
     position:(NSUInteger)pos {
    if (e.insert.empty() || e.remove > text.size()) { state = {}; return NO; }
    NSString *value = nativeString(e.insert);
    NSRange target = e.remove ? NSMakeRange(pos-e.remove,e.remove) : NSMakeRange(NSNotFound,0);
    if (!value || !NSEqualRanges([client selectedRange], NSMakeRange(pos,0)) || !allowed(client)) {
        state = {};
        return NO;
    }
    // A client may reject a replacement or normalize text. Do not retry
    // ambiguously delivered edits or learn anything until we see the result.
    state = {};
    [client insertText:value replacementRange:target];
    text.replace(text.size()-e.remove,e.remove,e.insert);
    if (text.size()>96) text.erase(0,text.size()-96);
    std::wstring actual;
    if (!snapshot(client,actual,cursor) || cursor != pos-e.remove+value.length || !actual.ends_with(text))
        return YES;
    if (e.learn && [prefs boolForKey:@"Personal"]) {
        profile.Add(e.learn);
        [prefs setObject:[NSData dataWithBytes:profile.entries.data() length:sizeof(profile.entries)]
                  forKey:@"Profile"];
    }
    state.update(engine,profile,actual,cursor,[prefs boolForKey:@"Mobile"]);
    state.applied(e);
    revision = generation;
    return YES;
}
- (BOOL)type:(wchar_t)c client:(id)client {
    std::wstring text;
    NSUInteger pos;
    if (!snapshot(client,text,pos)) { state = {}; return NO; }
    if (generation != revision || !state.matches(text,pos)) state = {};
    auto edit = state.key(c);
    if (c == 27 && edit.insert.empty()) {
        bool visible = !state.labels[1].empty() && [prefs boolForKey:@"Bar"];
        state = {};
        return visible;
    }
    BOOL handled = [self apply:edit client:client text:text position:pos];
    if (c == 27) state = {};
    return handled;
}
- (BOOL)choose:(NSUInteger)i client:(id)client {
    std::wstring text;
    NSUInteger pos;
    if (revision != generation || !snapshot(client,text,pos) || !state.matches(text,pos)) {
        state = {};
        return NO;
    }
    auto edit = state.pick(i);
    return [self apply:edit client:client text:text position:pos];
}
@end

@interface OCPreferences : NSObject
@property(strong) NSPanel *panel;
@end

@implementation OCPreferences
- (void)toggle:(NSButton *)button {
    [prefs setBool:button.state == NSControlStateValueOn forKey:button.identifier];
    configure();
}
- (void)reset:(id)sender {
    NSAlert *alert = [NSAlert new];
    alert.messageText = @"Azzera la memoria personale?";
    alert.informativeText = @"Le preferenze apprese su questo Mac saranno eliminate.";
    [alert addButtonWithTitle:@"Annulla"];
    [alert addButtonWithTitle:@"Azzera"];
    [alert beginSheetModalForWindow:_panel completionHandler:^(NSModalResponse result) {
        if (result == NSAlertSecondButtonReturn) resetMemory();
    }];
}
- (void)open {
    if (!_panel) {
        _panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,410,342)
            styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
            backing:NSBackingStoreBuffered defer:NO];
        _panel.title = @"OpenCorrect";
        _panel.releasedWhenClosed = NO;
        _panel.hidesOnDeactivate = NO;
        NSStackView *stack = [NSStackView new];
        stack.orientation = NSUserInterfaceLayoutOrientationVertical;
        stack.alignment = NSLayoutAttributeLeading;
        stack.spacing = 14;
        stack.translatesAutoresizingMaskIntoConstraints = NO;
        [_panel.contentView addSubview:stack];
        [stack.leadingAnchor constraintEqualToAnchor:_panel.contentView.leadingAnchor constant:24].active = YES;
        [stack.topAnchor constraintEqualToAnchor:_panel.contentView.topAnchor constant:22].active = YES;
        NSTextField *header = [NSTextField labelWithString:@"Scrittura in italiano"];
        header.font = [NSFont systemFontOfSize:22 weight:NSFontWeightSemibold];
        [stack addArrangedSubview:header];
        NSArray *keys = @[@"Enabled", @"Bar", @"Mobile", @"Personal"];
        NSArray *titles = @[@"Correggi mentre scrivo", @"Mostra la barra dei suggerimenti",
            @"Completa con Spazio e proponi la parola successiva", @"Memoria personale"];
        for (NSUInteger i=0; i<keys.count; ++i) {
            NSButton *b = [NSButton checkboxWithTitle:titles[i] target:self action:@selector(toggle:)];
            b.identifier = keys[i];
            b.state = [prefs boolForKey:keys[i]] ? NSControlStateValueOn : NSControlStateValueOff;
            [stack addArrangedSubview:b];
        }
        NSTextField *hint = [NSTextField wrappingLabelWithString:
            @"Scelte, punteggiatura e correzioni annullate con Esc restano su questo Mac. Disattivare la memoria conserva i dati."];
        hint.textColor = NSColor.secondaryLabelColor;
        hint.font = [NSFont systemFontOfSize:12];
        [hint.widthAnchor constraintEqualToConstant:354].active = YES;
        [stack addArrangedSubview:hint];
        [stack addArrangedSubview:[NSButton buttonWithTitle:@"Azzera memoria…" target:self action:@selector(reset:)]];
        [_panel center];
    }
    [NSApp activate];
    [_panel makeKeyAndOrderFront:nil];
}
@end

static OCPreferences *settings;

@interface OCBar : NSPanel
@property(strong) NSSegmentedControl *choices;
@end
@implementation OCBar
- (BOOL)canBecomeKey { return NO; }
- (BOOL)canBecomeMain { return NO; }
- (instancetype)init {
    self = [super initWithContentRect:NSMakeRect(0,0,360,44)
        styleMask:NSWindowStyleMaskBorderless | NSWindowStyleMaskNonactivatingPanel
        backing:NSBackingStoreBuffered defer:NO];
    if (self) {
        self.opaque = NO;
        self.backgroundColor = NSColor.clearColor;
        self.hasShadow = YES;
        self.hidesOnDeactivate = NO;
        self.level = NSPopUpMenuWindowLevel;
        self.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces |
            NSWindowCollectionBehaviorFullScreenAuxiliary | NSWindowCollectionBehaviorTransient;
        NSVisualEffectView *glass = [[NSVisualEffectView alloc] initWithFrame:self.contentView.bounds];
        glass.material = NSVisualEffectMaterialPopover;
        glass.state = NSVisualEffectStateActive;
        glass.wantsLayer = YES;
        glass.layer.cornerRadius = 16;
        glass.layer.masksToBounds = YES;
        self.contentView = glass;
        _choices = [[NSSegmentedControl alloc] initWithFrame:NSInsetRect(glass.bounds,6,6)];
        _choices.segmentCount = 3;
        _choices.trackingMode = NSSegmentSwitchTrackingSelectOne;
        _choices.segmentStyle = NSSegmentStyleRounded;
        _choices.controlSize = NSControlSizeLarge;
        _choices.font = [NSFont systemFontOfSize:15 weight:NSFontWeightMedium];
        _choices.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        [glass addSubview:_choices];
    }
    return self;
}
@end

@interface OCController : IMKInputController
@property(strong) OCEditor *editor;
@property(strong) OCBar *bar;
@end

@implementation OCController
- (void)clearSession {
    [_bar orderOut:nil];
    _editor = nil;
}
- (void)activateServer:(id)sender {
    [super activateServer:sender];
    [self clearSession];
}
- (void)deactivateServer:(id)sender {
    [self clearSession];
    [super deactivateServer:sender];
}
- (void)inputControllerWillClose {
    [self clearSession];
    _bar = nil;
    [super inputControllerWillClose];
}
- (void)hidePalettes { [_bar orderOut:nil]; }
- (void)showPreferences:(id)sender {
    [self clearSession];
    [settings open];
}
- (NSMenu *)menu {
    NSMenu *menu = [[NSMenu alloc] initWithTitle:@"OpenCorrect"];
    NSMenuItem *item = [menu addItemWithTitle:@"Impostazioni OpenCorrect…" action:@selector(showPreferences:) keyEquivalent:@""];
    item.target = self;
    return menu;
}
- (void)refresh:(id<IMKTextInput>)client {
    if (!_editor || ![prefs boolForKey:@"Bar"] || !allowed(client) ||
        (_editor->state.labels[1].empty() && _editor->state.labels[2].empty())) {
        [_bar orderOut:nil];
        return;
    }
    NSRect caret = NSZeroRect;
    [client attributesForCharacterIndex:_editor->cursor lineHeightRectangle:&caret];
    if (caret.size.height <= 0) { [_bar orderOut:nil]; return; }
    NSScreen *screen = nil;
    for (NSScreen *s in NSScreen.screens)
        if (NSIntersectsRect(NSInsetRect(caret,-1,-1), s.frame)) { screen = s; break; }
    if (!screen) { [_bar orderOut:nil]; return; }
    if (!_bar) {
        _bar = [OCBar new];
        _bar.choices.target = self;
        _bar.choices.action = @selector(choose:);
    }
    NSRect area = screen.visibleFrame;
    CGFloat width = 24;
    for (int i=0; i<3; ++i) {
        NSString *word = nativeString(_editor->state.labels[i]) ?: @"";
        [_bar.choices setLabel:word forSegment:i];
        [_bar.choices setEnabled:word.length > 0 forSegment:i];
        CGFloat w = MIN(220,MAX(64,ceil([word sizeWithAttributes:@{NSFontAttributeName:_bar.choices.font}].width)+26));
        [_bar.choices setWidth:w forSegment:i];
        width += w;
    }
    _bar.choices.selectedSegment = _editor->state.active ? 1 : -1;
    CGFloat x = MAX(NSMinX(area), MIN(NSMaxX(area)-width,NSMinX(caret)-width/2));
    CGFloat y = NSMaxY(caret)+7;
    if (y+44>NSMaxY(area)) y = NSMinY(caret)-51;
    [_bar setFrame:NSMakeRect(x,MAX(NSMinY(area),y),width,44) display:YES];
    [_bar orderFrontRegardless];
}
- (void)choose:(NSSegmentedControl *)sender {
    @try {
        if (!_editor || ![_editor choose:sender.selectedSegment client:self.client]) {
            [self clearSession];
            return;
        }
        [self refresh:self.client];
    } @catch (NSException *exception) { [self clearSession]; }
}
- (NSUInteger)recognizedEvents:(id)sender { return NSEventMaskKeyDown; }
- (BOOL)handleEvent:(NSEvent *)event client:(id)sender {
    BOOL handled = NO;
    @try {
        if (event.type != NSEventTypeKeyDown || [NSApp.keyWindow isEqual:settings.panel] ||
            (event.modifierFlags & (NSEventModifierFlagCommand | NSEventModifierFlagControl |
                                    NSEventModifierFlagOption | NSEventModifierFlagFunction)) ||
            IsSecureEventInputEnabled() || event.characters.length != 1) {
            [self clearSession];
            return NO;
        }
        unichar c = [event.characters characterAtIndex:0];
        if (c != 27 && (c < 32 || c == 127 || (c >= 0xD800 && c <= 0xF8FF))) {
            [self clearSession];
            return NO;
        }
        if (!_editor) _editor = [OCEditor new];
        handled = [_editor type:c client:sender];
        [self refresh:sender];
    } @catch (NSException *exception) { [self clearSession]; }
    return handled;
}
@end

#ifndef OC_TESTING
int main(int argc, char **argv) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSBundle *bundle = NSBundle.mainBundle;
        NSString *dir = [bundle.resourcePath stringByAppendingString:@"/dictionaries/"];
        if (!engine.Load(Utf8ToWide(dir.fileSystemRepresentation),L"it_IT")) return 1;
        prefs = NSUserDefaults.standardUserDefaults;
        configure();
        settings = [OCPreferences new];
        IMKServer *server __attribute__((objc_precise_lifetime)) =
            [[IMKServer alloc] initWithName:[bundle objectForInfoDictionaryKey:@"InputMethodConnectionName"]
                          bundleIdentifier:bundle.bundleIdentifier];
        if (!server) return 3;
        if (argc == 2 && !strcmp(argv[1],"--check")) {
            OCBar *bar = [OCBar new];
            auto words = engine.NextItalian(L"Abbiamo ");
            if (bar.choices.segmentCount != 3 || words.empty() || words.front() != L"bisogno") return 2;
            puts("PASS: IMKServer, AppKit suggestion panel and bundled Italian model");
            return 0;
        }
        [NSApp run];
    }
    return 0;
}
#endif
