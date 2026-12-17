// Run only on a disposable GitHub runner. Registration is intentionally
// separate from building. Do not select or enable a user's input source.
#import <Carbon/Carbon.h>
#import <Foundation/Foundation.h>

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc != 2 || !getenv("GITHUB_ACTIONS")) return 1;
        NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]];
        NSString *identifier = [NSBundle bundleWithURL:url].bundleIdentifier;
        if (![identifier isEqual:@"io.github.gabrielepetteno.inputmethod.OpenCorrect"]) return 2;
        OSStatus status = TISRegisterInputSource((__bridge CFURLRef)url);
        if (status != noErr) {
            fprintf(stderr, "TISRegisterInputSource: %d\n", (int)status);
            return 3;
        }
        NSDictionary *query = @{(__bridge NSString *)kTISPropertyBundleID:identifier};
        NSArray *matches = CFBridgingRelease(TISCreateInputSourceList((__bridge CFDictionaryRef)query,true));
        if (!matches.count) return 4;
        for (id match in matches) {
            TISInputSourceRef source = (__bridge TISInputSourceRef)match;
            CFStringRef kind = (CFStringRef)TISGetInputSourceProperty(source,kTISPropertyInputSourceType);
            if (kind && CFEqual(kind, kTISTypeKeyboardInputMethodWithoutModes)) {
                puts("PASS: macOS registered and discovered the OpenCorrect input method");
                return 0;
            }
        }
        return 5;
    }
}
