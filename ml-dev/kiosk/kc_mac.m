/* macOS's own folder chooser, in the kiosk's own process (kc_sys.c calls it).
 *
 * A folder chosen in it is one the person chose for this program, which macOS takes as leave to
 * read it: a memory card included, with no entry in Privacy & Security needed, and none to be
 * made there by hand (an app only appears in Files and Folders once it has asked). AppleScript's
 * chooser, which the kiosk used before, runs in osascript: the leave went to osascript, and the
 * kiosk still couldn't look in the card. */

#import <Cocoa/Cocoa.h>
#include <stdio.h>

int kc_pick_folder_mac(const char *title, const char *start, char *out, int size)
{
    @autoreleasepool
    {
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        panel.canChooseDirectories = YES;
        panel.canChooseFiles = NO;
        panel.allowsMultipleSelection = NO;
        panel.canCreateDirectories = YES;
        panel.message = [NSString stringWithUTF8String:title ? title : ""];
        panel.prompt = @"Choose";
        /* where it opens: the card asked about, else the cards plugged in */
        NSString *from = start && start[0] ? [NSString stringWithUTF8String:start] : @"/Volumes";
        panel.directoryURL = [NSURL fileURLWithPath:from isDirectory:YES];
        NSWindow *was = [NSApp keyWindow];
        NSModalResponse r = [panel runModal];
        [was makeKeyAndOrderFront:nil];         /* the kiosk's window back in front */
        if (r != NSModalResponseOK || !panel.URL) return 0;
        const char *path = panel.URL.path.fileSystemRepresentation;
        if (!path) return 0;
        snprintf(out, (size_t) size, "%s", path);
        return 1;
    }
}
