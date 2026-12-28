// DitEditor / desktop/main.m
// Native macOS AppKit host for the pure-Dit editor engine (dit build --lib).
// Features:
//   - Multi-tab bar with close (x) & Cmd+W via dit_f100..f108
//   - Clickable Explorer sidebar (src/, examples/, tests/)
//   - Syntax highlighting via dit_f58 + dit_f59 (Dark+ / Light+)
//   - Text selection (drag, Cmd+A), Copy/Paste (Cmd+C/V) via dit_f31..f36
//   - Undo/Redo (Cmd+Z / Cmd+Shift+Z) via dit_f40..f47
//   - Live Find bar (Cmd+F) with highlight & match navigation
//   - Command Palette overlay (Cmd+Shift+P) powered by dit_f140..f147
//   - Live Minimap on right edge with click-to-scroll
//   - Integrated Terminal / Problems / Output panel (Cmd+J, Cmd+R run dit check)
//   - Live bracket diagnostics from dit_f121..f124
//   - Full macOS menu bar & status bar (#007ACC)

#import <Cocoa/Cocoa.h>
#include <stdint.h>

// Pure-Dit C-ABI exports from src/engine.dt
extern int32_t dit_f10(int32_t cap);                                   // buf_new
extern int32_t dit_f12(int32_t buf);                                   // buf_gap_start (cursor)
extern int32_t dit_f14(int32_t buf);                                   // buf_len
extern int32_t dit_f15(int32_t buf, int32_t ch);                       // buf_insert_char
extern int32_t dit_f19(int32_t buf, int32_t pos);                      // buf_char_at
extern int32_t dit_f20(int32_t buf);                                   // line_count
extern int32_t dit_f21(int32_t buf, int32_t line);                     // line_start
extern int32_t dit_f22(int32_t buf, int32_t line);                     // line_end
extern int32_t dit_f24(int32_t buf);                                   // cursor_line
extern int32_t dit_f25(int32_t buf);                                   // cursor_col
extern int32_t dit_f26(int32_t buf, int32_t pos);                      // buf_move_to
extern int32_t dit_f30(void);                                          // sel_new
extern int32_t dit_f31(int32_t sel, int32_t anchor, int32_t head);     // sel_set
extern int32_t dit_f32(int32_t sel);                                   // sel_clear
extern int32_t dit_f33(int32_t sel);                                   // sel_has
extern int32_t dit_f34(int32_t sel);                                   // sel_start
extern int32_t dit_f35(int32_t sel);                                   // sel_end
extern int32_t dit_f37(int32_t h, int32_t w);                          // vp_new
extern int32_t dit_f38(int32_t vp, int32_t line);                      // vp_scroll_to
extern int32_t dit_f40(int32_t cap);                                   // hist_new
extern int32_t dit_f58(int32_t ch);                                    // tok_classify
extern int32_t dit_f59(int32_t kind);                                  // tok_color
extern int32_t dit_f70(int32_t mode);                                  // theme_bg
extern int32_t dit_f71(int32_t mode);                                  // theme_fg
extern int32_t dit_f72(int32_t mode);                                  // theme_sidebar
extern int32_t dit_f73(int32_t mode);                                  // theme_status_bg
extern int32_t dit_f74(int32_t mode);                                  // theme_active_line
extern int32_t dit_f75(int32_t mode);                                  // theme_accent
extern int32_t dit_f76(int32_t mode);                                  // theme_gutter_fg
extern int32_t dit_f80(int32_t buf, int32_t hist, int32_t sel, int32_t vp); // ed_new
extern int32_t dit_f81(int32_t ed);                                    // ed_is_dirty
extern int32_t dit_f82(int32_t ed);                                    // ed_theme
extern int32_t dit_f83(int32_t ed);                                    // ed_sidebar
extern int32_t dit_f86(int32_t ed);                                    // ed_mark_saved
extern int32_t dit_f87(int32_t ed, int32_t cmd, int32_t arg);          // ed_dispatch
extern int32_t dit_f100(int32_t cap);                                  // tabs_new
extern int32_t dit_f101(int32_t tm);                                   // tabs_count
extern int32_t dit_f102(int32_t tm);                                   // tabs_active_idx
extern int32_t dit_f103(int32_t tm, int32_t ed);                       // tabs_open
extern int32_t dit_f106(int32_t tm, int32_t idx);                      // tabs_switch
extern int32_t dit_f108(int32_t tm, int32_t idx);                      // tabs_close
extern int32_t dit_f121(int32_t buf);                                  // diag_paren_errors
extern int32_t dit_f122(int32_t buf);                                  // diag_bracket_errors
extern int32_t dit_f123(int32_t buf);                                  // diag_brace_errors
extern int32_t dit_f124(int32_t buf);                                  // diag_total_errors
extern int32_t dit_f140(int32_t count);                                // pal_new
extern int32_t dit_f141(int32_t pal);                                  // pal_is_open
extern int32_t dit_f142(int32_t pal);                                  // pal_toggle
extern int32_t dit_f143(int32_t pal);                                  // pal_selected
extern int32_t dit_f144(int32_t pal);                                  // pal_move_down
extern int32_t dit_f145(int32_t pal);                                  // pal_move_up
extern int32_t dit_f147(int32_t pal, int32_t ed);                      // pal_execute

static NSColor *colorFromRGB(int32_t rgb) {
    CGFloat r = ((rgb >> 16) & 0xFF) / 255.0;
    CGFloat g = ((rgb >> 8) & 0xFF) / 255.0;
    CGFloat b = (rgb & 0xFF) / 255.0;
    return [NSColor colorWithCalibratedRed:r green:g blue:b alpha:1.0];
}

@interface DitTab : NSObject
@property (nonatomic, assign) int32_t buf;
@property (nonatomic, assign) int32_t hist;
@property (nonatomic, assign) int32_t sel;
@property (nonatomic, assign) int32_t vp;
@property (nonatomic, assign) int32_t ed;
@property (nonatomic, copy) NSString *path;
@property (nonatomic, copy) NSString *title;
@end
@implementation DitTab
@end

@interface DitEditorView : NSView
@property (nonatomic, strong) NSMutableArray<DitTab *> *tabs;
@property (nonatomic, strong) NSMutableArray<NSString *> *explorerFiles;
@property (nonatomic, assign) int32_t tabMgr;
@property (nonatomic, assign) int32_t palette;
@property (nonatomic, assign) NSInteger scrollLine;
@property (nonatomic, copy) NSString *workspaceDir;
@property (nonatomic, assign) BOOL cursorVisible;
@property (nonatomic, strong) NSTimer *blinkTimer;
@property (nonatomic, assign) BOOL draggingSelection;
@property (nonatomic, assign) int32_t dragAnchor;

// Integrated bottom panel state
@property (nonatomic, assign) BOOL panelOpen;
@property (nonatomic, assign) NSInteger panelTab; // 0=TERMINAL, 1=PROBLEMS, 2=OUTPUT
@property (nonatomic, copy) NSString *terminalOutput;

// In-file find bar state
@property (nonatomic, assign) BOOL findOpen;
@property (nonatomic, strong) NSMutableString *findQuery;
@property (nonatomic, strong) NSMutableArray<NSNumber *> *findMatches;
@property (nonatomic, assign) NSInteger findCurrent;

- (void)openFilePath:(NSString *)path;
- (void)openFileDialog;
- (void)newScratchTab;
- (void)saveActiveFile;
- (void)closeActiveTab;
- (void)toggleSidebar;
- (void)toggleTheme;
- (void)togglePanel;
- (void)toggleFind;
- (void)togglePalette;
- (void)runDitCheck;
- (void)copySelection;
- (void)pasteClipboard;
- (void)selectAllText;
- (void)doUndo;
- (void)doRedo;
@end

static const CGFloat kActivityW = 46.0;
static const CGFloat kSidebarW  = 212.0;
static const CGFloat kMinimapW  = 86.0;
static const CGFloat kTabW      = 148.0;
static const CGFloat kTabH      = 34.0;
static const CGFloat kCrumbH    = 24.0;
static const CGFloat kPanelH    = 155.0;
static const CGFloat kStatusH   = 24.0;
static const CGFloat kGutterW   = 52.0;
static const CGFloat kLineH     = 20.0;

@implementation DitEditorView

- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }

- (DitTab *)activeTab {
    if (self.tabs.count == 0) return nil;
    int32_t idx = dit_f102(self.tabMgr);
    if (idx < 0 || idx >= (int32_t)self.tabs.count) idx = 0;
    return self.tabs[idx];
}

- (NSFont *)codeFont {
    return [NSFont fontWithName:@"Menlo" size:13.0] ?: [NSFont monospacedSystemFontOfSize:13.0 weight:NSFontWeightRegular];
}

- (CGFloat)charWidth {
    return [@"M" sizeWithAttributes:@{NSFontAttributeName: [self codeFont]}].width;
}

- (NSString *)bufferText:(int32_t)buf {
    int32_t len = dit_f14(buf);
    NSMutableData *data = [NSMutableData dataWithCapacity:(NSUInteger)MAX(0, len)];
    for (int32_t i = 0; i < len; i++) {
        uint8_t c = (uint8_t)(dit_f19(buf, i) & 0xFF);
        [data appendBytes:&c length:1];
    }
    return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: @"";
}

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        _tabs = [NSMutableArray array];
        _explorerFiles = [NSMutableArray array];
        _tabMgr = dit_f100(16);
        _palette = dit_f140(6); // 6 pure-Dit commands: Save, Undo, Redo, Theme, Sidebar, Home
        _scrollLine = 0;
        _cursorVisible = YES;
        _panelOpen = YES;
        _panelTab = 0;
        _terminalOutput = @"DitEditor v0.3.0 (pure Dit ARM64 C-ABI engine)\nPress Cmd+R to run `dit check` on active file, Cmd+Shift+P for Command Palette.\n";
        _findOpen = NO;
        _findQuery = [NSMutableString string];
        _findMatches = [NSMutableArray array];
        _findCurrent = 0;

        _workspaceDir = [[NSFileManager defaultManager] currentDirectoryPath];
        if (![[NSFileManager defaultManager] fileExistsAtPath:[_workspaceDir stringByAppendingPathComponent:@"src"]]) {
            NSString *bundleParent = [[[[[NSBundle mainBundle] bundlePath] stringByDeletingLastPathComponent] stringByDeletingLastPathComponent] stringByStandardizingPath];
            if ([[NSFileManager defaultManager] fileExistsAtPath:[bundleParent stringByAppendingPathComponent:@"src"]]) {
                _workspaceDir = bundleParent;
            }
        }
        [self scanWorkspaceFiles];

        NSString *defaultFile = [_workspaceDir stringByAppendingPathComponent:@"examples/demo.dt"];
        if ([[NSFileManager defaultManager] fileExistsAtPath:defaultFile]) {
            [self openFilePath:defaultFile];
            NSString *bufFile = [_workspaceDir stringByAppendingPathComponent:@"src/buffer.dt"];
            if ([[NSFileManager defaultManager] fileExistsAtPath:bufFile]) {
                [self openFilePath:bufFile];
                dit_f106(self.tabMgr, 0);
            }
        } else {
            [self newScratchTab];
        }

        _blinkTimer = [NSTimer scheduledTimerWithTimeInterval:0.55 repeats:YES block:^(NSTimer * _Nonnull t) {
            self.cursorVisible = !self.cursorVisible;
            [self setNeedsDisplay:YES];
        }];
    }
    return self;
}

- (void)scanWorkspaceFiles {
    [self.explorerFiles removeAllObjects];
    NSArray<NSString *> *dirs = @[@"src", @"examples", @"tests"];
    NSFileManager *fm = [NSFileManager defaultManager];
    for (NSString *sub in dirs) {
        NSString *full = [self.workspaceDir stringByAppendingPathComponent:sub];
        NSArray<NSString *> *items = [[fm contentsOfDirectoryAtPath:full error:nil] sortedArrayUsingSelector:@selector(compare:)];
        for (NSString *name in items) {
            if ([name hasSuffix:@".dt"]) {
                [self.explorerFiles addObject:[sub stringByAppendingPathComponent:name]];
            }
        }
    }
}

- (void)updateWindowTitle {
    DitTab *tab = [self activeTab];
    if (!tab) { [[self window] setTitle:@"DitEditor"]; return; }
    NSString *dirty = dit_f81(tab.ed) ? @"● " : @"";
    [[self window] setTitle:[NSString stringWithFormat:@"%@%@ — DitEditor", dirty, tab.title ?: @"untitled.dt"]];
}

- (void)createScratchTabWithTitle:(NSString *)title text:(NSString *)text {
    DitTab *tab = [DitTab new];
    tab.buf = dit_f10(16384);
    tab.hist = dit_f40(256);
    tab.sel = dit_f30();
    tab.vp = dit_f37(30, 100);
    tab.ed = dit_f80(tab.buf, tab.hist, tab.sel, tab.vp);
    tab.title = title;
    tab.path = nil;

    NSData *utf8 = [text dataUsingEncoding:NSUTF8StringEncoding];
    const uint8_t *bytes = utf8.bytes;
    for (NSUInteger i = 0; i < utf8.length && i < 16000; i++) {
        dit_f15(tab.buf, (int32_t)bytes[i]);
    }
    dit_f26(tab.buf, 0);
    dit_f86(tab.ed);
    [self.tabs addObject:tab];
    dit_f103(self.tabMgr, tab.ed);
    self.scrollLine = 0;
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (void)newScratchTab {
    [self createScratchTabWithTitle:@"untitled.dt" text:@";; New Dit file\nf0 >v@i P\"Hello, Dit!\\n\"\n"];
}

- (void)openFilePath:(NSString *)path {
    for (NSUInteger i = 0; i < self.tabs.count; i++) {
        if ([self.tabs[i].path isEqualToString:path]) {
            dit_f106(self.tabMgr, (int32_t)i);
            self.scrollLine = 0;
            [self updateWindowTitle];
            [self setNeedsDisplay:YES];
            return;
        }
    }
    NSString *content = [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil];
    if (!content) return;
    [self createScratchTabWithTitle:[path lastPathComponent] text:content];
    DitTab *tab = [self activeTab];
    tab.path = path;
    [self updateWindowTitle];
}

- (void)saveActiveFile {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    if (!tab.path) {
        NSSavePanel *panel = [NSSavePanel savePanel];
        panel.nameFieldStringValue = tab.title ?: @"untitled.dt";
        if ([panel runModal] == NSModalResponseOK && panel.URL.path) {
            tab.path = panel.URL.path;
            tab.title = [tab.path lastPathComponent];
        } else {
            return;
        }
    }
    NSString *text = [self bufferText:tab.buf];
    if ([text writeToFile:tab.path atomically:YES encoding:NSUTF8StringEncoding error:nil]) {
        dit_f87(tab.ed, 7, 0);
        self.terminalOutput = [NSString stringWithFormat:@"Saved: %@ (%d bytes)\n", tab.title, dit_f14(tab.buf)];
        [self updateWindowTitle];
        [self setNeedsDisplay:YES];
    }
}

- (void)closeTabAtIndex:(NSInteger)idx {
    if (self.tabs.count <= 1 || idx < 0 || idx >= (NSInteger)self.tabs.count) return;
    [self.tabs removeObjectAtIndex:(NSUInteger)idx];
    dit_f108(self.tabMgr, (int32_t)idx);
    self.scrollLine = 0;
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (void)closeActiveTab {
    [self closeTabAtIndex:dit_f102(self.tabMgr)];
}

- (void)openFileDialog {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = NO;
    if ([panel runModal] == NSModalResponseOK && panel.URL.path) {
        [self openFilePath:panel.URL.path];
    }
}

- (void)toggleSidebar { DitTab *t = [self activeTab]; if (t) { dit_f87(t.ed, 9, 0); [self setNeedsDisplay:YES]; } }
- (void)toggleTheme   { DitTab *t = [self activeTab]; if (t) { dit_f87(t.ed, 8, 0); [self setNeedsDisplay:YES]; } }
- (void)togglePanel   { self.panelOpen = !self.panelOpen; [self setNeedsDisplay:YES]; }
- (void)togglePalette { dit_f142(self.palette); [self setNeedsDisplay:YES]; }
- (void)doUndo        { DitTab *t = [self activeTab]; if (t) { dit_f87(t.ed, 5, 0); [self ensureCursorVisible]; [self updateWindowTitle]; [self setNeedsDisplay:YES]; } }
- (void)doRedo        { DitTab *t = [self activeTab]; if (t) { dit_f87(t.ed, 6, 0); [self ensureCursorVisible]; [self updateWindowTitle]; [self setNeedsDisplay:YES]; } }

- (void)toggleFind {
    self.findOpen = !self.findOpen;
    if (self.findOpen) [self recomputeFindMatches];
    [self setNeedsDisplay:YES];
}

- (void)recomputeFindMatches {
    [self.findMatches removeAllObjects];
    self.findCurrent = 0;
    DitTab *tab = [self activeTab];
    if (!tab || self.findQuery.length == 0) return;
    NSString *text = [self bufferText:tab.buf];
    NSRange searchRange = NSMakeRange(0, text.length);
    while (searchRange.location < text.length) {
        NSRange found = [text rangeOfString:self.findQuery options:NSCaseInsensitiveSearch range:searchRange];
        if (found.location == NSNotFound) break;
        [self.findMatches addObject:@(found.location)];
        searchRange.location = found.location + 1;
        searchRange.length = text.length - searchRange.location;
    }
}

- (void)jumpToNextMatch {
    DitTab *tab = [self activeTab];
    if (!tab || self.findMatches.count == 0) return;
    NSInteger pos = self.findMatches[self.findCurrent % self.findMatches.count].integerValue;
    dit_f26(tab.buf, (int32_t)pos);
    dit_f31(tab.sel, (int32_t)pos, (int32_t)(pos + self.findQuery.length));
    self.findCurrent = (self.findCurrent + 1) % (NSInteger)self.findMatches.count;
    [self ensureCursorVisible];
    [self setNeedsDisplay:YES];
}

- (void)selectAllText {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    dit_f31(tab.sel, 0, dit_f14(tab.buf));
    [self setNeedsDisplay:YES];
}

- (void)copySelection {
    DitTab *tab = [self activeTab];
    if (!tab || !dit_f33(tab.sel)) return;
    int32_t s = dit_f34(tab.sel), e = dit_f35(tab.sel);
    NSMutableData *d = [NSMutableData dataWithCapacity:(NSUInteger)MAX(0, e - s)];
    for (int32_t i = s; i < e; i++) {
        uint8_t c = (uint8_t)(dit_f19(tab.buf, i) & 0xFF);
        [d appendBytes:&c length:1];
    }
    NSString *str = [[NSString alloc] initWithData:d encoding:NSUTF8StringEncoding];
    if (str) {
        [[NSPasteboard generalPasteboard] clearContents];
        [[NSPasteboard generalPasteboard] setString:str forType:NSPasteboardTypeString];
    }
}

- (void)pasteClipboard {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSString *str = [[NSPasteboard generalPasteboard] stringForType:NSPasteboardTypeString];
    if (!str) return;
    NSData *utf8 = [str dataUsingEncoding:NSUTF8StringEncoding];
    const uint8_t *bytes = utf8.bytes;
    for (NSUInteger i = 0; i < utf8.length; i++) {
        dit_f87(tab.ed, 1, (int32_t)bytes[i]);
    }
    dit_f32(tab.sel);
    [self ensureCursorVisible];
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (void)runDitCheck {
    self.panelOpen = YES;
    self.panelTab = 2; // OUTPUT
    DitTab *tab = [self activeTab];
    NSString *cmd = [NSString stringWithFormat:@"cd \"%@\" && ./diteditor check 2>&1 | tail -n 12", self.workspaceDir];
    if (tab && tab.path) {
        NSString *rel = [tab.path hasPrefix:self.workspaceDir]
            ? [tab.path substringFromIndex:self.workspaceDir.length + 1]
            : tab.path;
        cmd = [NSString stringWithFormat:@"cd \"%@\" && (command -v dit || [ -x ../Dit/dit ] && echo ../Dit/dit || echo /Users/akivaron/.gemini/antigravity-cli/brain/009b5024-7a21-4ca1-b586-7f5468c2a2b3/scratch/Dit/dit) | xargs -I{} {} check \"%@\" 2>&1", self.workspaceDir, rel];
    }
    NSTask *task = [NSTask new];
    task.launchPath = @"/bin/sh";
    task.arguments = @[@"-c", cmd];
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = pipe;
    @try {
        [task launch];
        NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
        [task waitUntilExit];
        NSString *out = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: @"(no output)";
        self.terminalOutput = [NSString stringWithFormat:@"$ dit check %@\n%@", tab.title ?: @"", out];
    } @catch (NSException *ex) {
        self.terminalOutput = [NSString stringWithFormat:@"error: %@\n", ex.reason];
    }
    [self setNeedsDisplay:YES];
}

- (void)ensureCursorVisible {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t line = dit_f24(tab.buf);
    CGFloat bottomH = kStatusH + (self.panelOpen ? kPanelH : 0);
    CGFloat editorH = MAX(1, self.bounds.size.height - kTabH - kCrumbH - bottomH - 12);
    NSInteger visLines = MAX(1, (NSInteger)(editorH / kLineH));
    if (line < self.scrollLine) self.scrollLine = line;
    if (line >= self.scrollLine + visLines) self.scrollLine = line - visLines + 1;
    dit_f38(tab.vp, line);
}

- (void)moveCursorVertical:(int)delta {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t curLine = dit_f24(tab.buf);
    int32_t curCol  = dit_f25(tab.buf);
    int32_t maxLine = dit_f20(tab.buf) - 1;
    int32_t target  = MAX(0, MIN(maxLine, curLine + delta));
    int32_t ls = dit_f21(tab.buf, target);
    int32_t le = dit_f22(tab.buf, target);
    dit_f26(tab.buf, MIN(le, ls + curCol));
    dit_f32(tab.sel);
    [self ensureCursorVisible];
}

- (void)keyDown:(NSEvent *)event {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    self.cursorVisible = YES;

    NSEventModifierFlags mods = event.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask;
    NSString *chars = [event.charactersIgnoringModifiers lowercaseString];
    unsigned short keyCode = event.keyCode;

    // 1. Command Palette modal handling (powered by pure-Dit dit_f140..f147)
    if (dit_f141(self.palette)) {
        if (keyCode == 53) { dit_f142(self.palette); [self setNeedsDisplay:YES]; return; } // Esc
        if (keyCode == 125) { dit_f144(self.palette); [self setNeedsDisplay:YES]; return; } // Down
        if (keyCode == 126) { dit_f145(self.palette); [self setNeedsDisplay:YES]; return; } // Up
        if (keyCode == 36) {
            dit_f147(self.palette, tab.ed);
            [self updateWindowTitle];
            [self ensureCursorVisible];
            [self setNeedsDisplay:YES];
            return;
        }
        return;
    }

    // 2. Find Bar input handling
    if (self.findOpen && !(mods & NSEventModifierFlagCommand)) {
        if (keyCode == 53) { self.findOpen = NO; dit_f32(tab.sel); [self setNeedsDisplay:YES]; return; }
        if (keyCode == 36) { [self jumpToNextMatch]; return; }
        if (keyCode == 51 && self.findQuery.length > 0) {
            [self.findQuery deleteCharactersInRange:NSMakeRange(self.findQuery.length - 1, 1)];
            [self recomputeFindMatches];
            [self setNeedsDisplay:YES];
            return;
        }
        NSString *typed = event.characters;
        if (typed.length > 0) {
            unichar uc = [typed characterAtIndex:0];
            if (uc >= 32 && uc <= 126) {
                [self.findQuery appendFormat:@"%c", (char)uc];
                [self recomputeFindMatches];
                [self setNeedsDisplay:YES];
                return;
            }
        }
    }

    // 3. Global Cmd shortcuts
    if (mods & NSEventModifierFlagCommand) {
        if ([chars isEqualToString:@"p"] && (mods & NSEventModifierFlagShift)) { [self togglePalette]; return; }
        if ([chars isEqualToString:@"s"]) { [self saveActiveFile]; return; }
        if ([chars isEqualToString:@"o"]) { [self openFileDialog]; return; }
        if ([chars isEqualToString:@"n"]) { [self newScratchTab]; return; }
        if ([chars isEqualToString:@"w"]) { [self closeActiveTab]; return; }
        if ([chars isEqualToString:@"z"]) { (mods & NSEventModifierFlagShift) ? [self doRedo] : [self doUndo]; return; }
        if ([chars isEqualToString:@"b"]) { [self toggleSidebar]; return; }
        if ([chars isEqualToString:@"t"]) { [self toggleTheme]; return; }
        if ([chars isEqualToString:@"j"]) { [self togglePanel]; return; }
        if ([chars isEqualToString:@"f"]) { [self toggleFind]; return; }
        if ([chars isEqualToString:@"r"]) { [self runDitCheck]; return; }
        if ([chars isEqualToString:@"a"]) { [self selectAllText]; return; }
        if ([chars isEqualToString:@"c"]) { [self copySelection]; return; }
        if ([chars isEqualToString:@"v"]) { [self pasteClipboard]; return; }
        return;
    }

    // 4. Normal editing routed through pure-Dit dit_f87
    switch (keyCode) {
        case 123: dit_f87(tab.ed, 3, 0); dit_f32(tab.sel); [self ensureCursorVisible]; break;
        case 124: dit_f87(tab.ed, 4, 0); dit_f32(tab.sel); [self ensureCursorVisible]; break;
        case 125: [self moveCursorVertical:1]; break;
        case 126: [self moveCursorVertical:-1]; break;
        case 51:  dit_f87(tab.ed, 2, 0); dit_f32(tab.sel); [self ensureCursorVisible]; break;
        case 36:  dit_f87(tab.ed, 1, 10); dit_f32(tab.sel); [self ensureCursorVisible]; break;
        case 48:  dit_f87(tab.ed, 1, 32); dit_f87(tab.ed, 1, 32); dit_f32(tab.sel); break;
        case 115: dit_f87(tab.ed, 10, 0); dit_f32(tab.sel); break;
        case 119: dit_f87(tab.ed, 11, 0); dit_f32(tab.sel); break;
        default: {
            NSString *typed = event.characters;
            if (typed.length > 0) {
                unichar uc = [typed characterAtIndex:0];
                if (uc >= 32 && uc <= 126) {
                    dit_f87(tab.ed, 1, (int32_t)uc);
                    dit_f32(tab.sel);
                    [self ensureCursorVisible];
                }
            }
            break;
        }
    }
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (void)scrollWheel:(NSEvent *)event {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t lines = dit_f20(tab.buf);
    if (event.scrollingDeltaY < 0) self.scrollLine++;
    else if (event.scrollingDeltaY > 0) self.scrollLine--;
    self.scrollLine = MAX(0, MIN(MAX(0, lines - 1), self.scrollLine));
    [self setNeedsDisplay:YES];
}

- (int32_t)bufferPosFromPoint:(NSPoint)p edX:(CGFloat)edX {
    DitTab *tab = [self activeTab];
    if (!tab) return 0;
    NSInteger clickedLine = self.scrollLine + (NSInteger)((p.y - kTabH - kCrumbH - 6) / kLineH);
    int32_t maxLine = dit_f20(tab.buf) - 1;
    clickedLine = MAX(0, MIN(maxLine, clickedLine));
    CGFloat cw = [self charWidth];
    NSInteger col = MAX(0, (NSInteger)round((p.x - (edX + kGutterW + 10)) / MAX(1.0, cw)));
    int32_t ls = dit_f21(tab.buf, (int32_t)clickedLine);
    int32_t le = dit_f22(tab.buf, (int32_t)clickedLine);
    return MIN(le, ls + (int32_t)col);
}

- (void)mouseDown:(NSEvent *)event {
    [[self window] makeFirstResponder:self];
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    DitTab *tab = [self activeTab];
    if (!tab) return;

    CGFloat W = self.bounds.size.width;
    CGFloat H = self.bounds.size.height;
    int32_t sidebarOpen = dit_f83(tab.ed);
    CGFloat edX = kActivityW + (sidebarOpen ? kSidebarW : 0);
    CGFloat bottomH = kStatusH + (self.panelOpen ? kPanelH : 0);

    // Activity bar clicks
    if (p.x < kActivityW) {
        if (p.y >= 12 && p.y <= 52) [self toggleSidebar];
        else if (p.y >= 60 && p.y <= 98) [self toggleFind];
        else if (p.y >= 106 && p.y <= 144) [self openFileDialog];
        else if (p.y >= 152 && p.y <= 190) [self togglePalette];
        else if (p.y >= 198 && p.y <= 236) [self toggleTheme];
        else if (p.y >= 244 && p.y <= 282) [self runDitCheck];
        return;
    }

    // Sidebar file clicks
    if (sidebarOpen && p.x < edX && p.y >= 34 && p.y < H - kStatusH) {
        NSInteger idx = (NSInteger)((p.y - 34) / 22.0);
        if (idx >= 0 && idx < (NSInteger)self.explorerFiles.count) {
            [self openFilePath:[self.workspaceDir stringByAppendingPathComponent:self.explorerFiles[idx]]];
        }
        return;
    }

    // Tab bar clicks (switch or close 'x')
    if (p.x >= edX && p.y < kTabH) {
        NSInteger tidx = (NSInteger)((p.x - edX) / kTabW);
        CGFloat localX = (p.x - edX) - tidx * kTabW;
        if (tidx >= 0 && tidx < (NSInteger)self.tabs.count) {
            if (localX > kTabW - 24 && self.tabs.count > 1) {
                [self closeTabAtIndex:tidx];
            } else {
                dit_f106(self.tabMgr, (int32_t)tidx);
                self.scrollLine = 0;
                [self updateWindowTitle];
                [self setNeedsDisplay:YES];
            }
        }
        return;
    }

    // Bottom panel tab clicks
    if (self.panelOpen && p.x >= edX && p.y >= H - bottomH && p.y < H - bottomH + 28) {
        CGFloat lx = p.x - edX;
        if (lx < 100) self.panelTab = 0;
        else if (lx < 200) self.panelTab = 1;
        else if (lx < 290) self.panelTab = 2;
        else if (lx > W - edX - 90) [self runDitCheck];
        [self setNeedsDisplay:YES];
        return;
    }

    // Minimap click -> jump scroll
    if (p.x >= W - kMinimapW && p.y >= kTabH + kCrumbH && p.y < H - bottomH) {
        int32_t totalLines = MAX(1, dit_f20(tab.buf));
        CGFloat ratio = (p.y - (kTabH + kCrumbH)) / MAX(1.0, H - bottomH - kTabH - kCrumbH);
        self.scrollLine = MAX(0, MIN(totalLines - 1, (NSInteger)(ratio * totalLines)));
        [self setNeedsDisplay:YES];
        return;
    }

    // Editor area click -> position cursor & start drag selection
    if (p.x >= edX + kGutterW && p.x < W - kMinimapW && p.y >= kTabH + kCrumbH && p.y < H - bottomH) {
        int32_t pos = [self bufferPosFromPoint:p edX:edX];
        dit_f26(tab.buf, pos);
        dit_f32(tab.sel);
        self.draggingSelection = YES;
        self.dragAnchor = pos;
        self.cursorVisible = YES;
        [self setNeedsDisplay:YES];
    }
}

- (void)mouseDragged:(NSEvent *)event {
    if (!self.draggingSelection) return;
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    CGFloat edX = kActivityW + (dit_f83(tab.ed) ? kSidebarW : 0);
    int32_t pos = [self bufferPosFromPoint:p edX:edX];
    dit_f26(tab.buf, pos);
    dit_f31(tab.sel, self.dragAnchor, pos);
    [self setNeedsDisplay:YES];
}

- (void)mouseUp:(NSEvent *)event {
    self.draggingSelection = NO;
}

- (void)drawRect:(NSRect)dirtyRect {
    DitTab *tab = [self activeTab];
    if (!tab) return;

    NSRect bounds = self.bounds;
    CGFloat W = bounds.size.width;
    CGFloat H = bounds.size.height;
    int32_t mode = dit_f82(tab.ed);
    int32_t sidebarOpen = dit_f83(tab.ed);
    CGFloat edX = kActivityW + (sidebarOpen ? kSidebarW : 0);
    CGFloat bottomH = kStatusH + (self.panelOpen ? kPanelH : 0);

    NSColor *bgColor      = colorFromRGB(dit_f70(mode));
    NSColor *fgColor      = colorFromRGB(dit_f71(mode));
    NSColor *sidebarColor = colorFromRGB(dit_f72(mode));
    NSColor *statusColor  = colorFromRGB(dit_f73(mode));
    NSColor *activeLineBg = colorFromRGB(dit_f74(mode));
    NSColor *accentColor  = colorFromRGB(dit_f75(mode));
    NSColor *gutterFg     = colorFromRGB(dit_f76(mode));
    NSColor *borderColor  = mode == 0 ? colorFromRGB(0x1B1B1C) : colorFromRGB(0xD4D4D4);
    NSColor *activityBg   = mode == 0 ? colorFromRGB(0x333333) : colorFromRGB(0x2C2C2C);
    NSColor *selBg        = mode == 0 ? colorFromRGB(0x264F78) : colorFromRGB(0xADD6FF);
    NSColor *findBg       = colorFromRGB(0x515C6A);

    NSFont *uiFont   = [NSFont systemFontOfSize:12.0 weight:NSFontWeightRegular];
    NSFont *uiBold   = [NSFont systemFontOfSize:11.0 weight:NSFontWeightSemibold];
    NSFont *codeFont = [self codeFont];
    CGFloat charW    = [self charWidth];

    // 1. Background
    [bgColor setFill];
    NSRectFill(bounds);

    // 2. Activity Bar
    [activityBg setFill];
    NSRectFill(NSMakeRect(0, 0, kActivityW, H - kStatusH));
    if (sidebarOpen) {
        [accentColor setFill];
        NSRectFill(NSMakeRect(0, 14, 2.5, 32));
    }
    NSDictionary *iconAttrs = @{NSFontAttributeName: [NSFont systemFontOfSize:15.5], NSForegroundColorAttributeName: [NSColor colorWithWhite:0.86 alpha:1.0]};
    [@"▤" drawAtPoint:NSMakePoint(14, 20)  withAttributes:iconAttrs]; // Explorer
    [@"⌕" drawAtPoint:NSMakePoint(14, 68)  withAttributes:iconAttrs]; // Find
    [@"⊕" drawAtPoint:NSMakePoint(14, 114) withAttributes:iconAttrs]; // Open
    [@"⌘" drawAtPoint:NSMakePoint(14, 160) withAttributes:iconAttrs]; // Palette
    [@"◐" drawAtPoint:NSMakePoint(14, 206) withAttributes:iconAttrs]; // Theme
    [@"▶" drawAtPoint:NSMakePoint(15, 252) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:13.5], NSForegroundColorAttributeName: colorFromRGB(0x4EC9B0)}]; // Run check

    // 3. Explorer Sidebar
    if (sidebarOpen) {
        [sidebarColor setFill];
        NSRectFill(NSMakeRect(kActivityW, 0, kSidebarW, H - kStatusH));
        [borderColor setFill];
        NSRectFill(NSMakeRect(kActivityW + kSidebarW - 1, 0, 1, H - kStatusH));

        [@"EXPLORER" drawAtPoint:NSMakePoint(kActivityW + 14, 10)
                  withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: gutterFg}];

        CGFloat fy = 34.0;
        for (NSString *rel in self.explorerFiles) {
            if (fy > H - kStatusH - 22) break;
            BOOL isActive = tab.path && [tab.path hasSuffix:rel];
            if (isActive) {
                [activeLineBg setFill];
                NSRectFill(NSMakeRect(kActivityW, fy, kSidebarW - 1, 22));
            }
            [rel drawAtPoint:NSMakePoint(kActivityW + 14, fy + 3)
              withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: isActive ? fgColor : gutterFg}];
            fy += 22.0;
        }
    }

    // 4. Tab Bar
    [sidebarColor setFill];
    NSRectFill(NSMakeRect(edX, 0, W - edX, kTabH));
    int32_t activeIdx = dit_f102(self.tabMgr);
    CGFloat tx = edX;
    for (NSUInteger i = 0; i < self.tabs.count; i++) {
        DitTab *t = self.tabs[i];
        BOOL act = ((int32_t)i == activeIdx);
        [(act ? bgColor : sidebarColor) setFill];
        NSRectFill(NSMakeRect(tx, 0, kTabW, kTabH));
        if (act) {
            [accentColor setFill];
            NSRectFill(NSMakeRect(tx, 0, kTabW, 2));
        }
        [borderColor setFill];
        NSRectFill(NSMakeRect(tx + kTabW - 1, 0, 1, kTabH));
        NSString *lbl = dit_f81(t.ed) ? [NSString stringWithFormat:@"%@ ●", t.title] : t.title;
        [lbl drawAtPoint:NSMakePoint(tx + 12, 9)
          withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: act ? fgColor : gutterFg}];
        if (self.tabs.count > 1) {
            [@"×" drawAtPoint:NSMakePoint(tx + kTabW - 18, 8)
               withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:13.0], NSForegroundColorAttributeName: gutterFg}];
        }
        tx += kTabW;
    }
    [borderColor setFill];
    NSRectFill(NSMakeRect(edX, kTabH - 1, W - edX, 1));

    // 5. Breadcrumb Bar
    NSString *crumb = tab.title ? [NSString stringWithFormat:@"DitEditor  ›  %@", tab.title] : @"DitEditor";
    [crumb drawAtPoint:NSMakePoint(edX + 14, kTabH + 4)
        withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: gutterFg}];
    [borderColor setFill];
    NSRectFill(NSMakeRect(edX, kTabH + kCrumbH - 1, W - edX, 1));

    // 6. Editor Lines + Selection + Find Highlights (via pure-Dit dit_f58/f59/f33..f35)
    int32_t totalLines = dit_f20(tab.buf);
    int32_t curLine    = dit_f24(tab.buf);
    int32_t curCol     = dit_f25(tab.buf);
    BOOL hasSel        = dit_f33(tab.sel) != 0;
    int32_t selStart   = hasSel ? dit_f34(tab.sel) : -1;
    int32_t selEnd     = hasSel ? dit_f35(tab.sel) : -1;

    CGFloat edTop      = kTabH + kCrumbH + 6;
    CGFloat edH        = H - edTop - bottomH;
    CGFloat edRight    = W - kMinimapW;
    NSInteger visLines = MAX(1, (NSInteger)(edH / kLineH));

    for (NSInteger r = 0; r < visLines; r++) {
        int32_t lineIdx = (int32_t)(self.scrollLine + r);
        if (lineIdx >= totalLines) break;
        CGFloat y = edTop + r * kLineH;

        if (lineIdx == curLine) {
            [activeLineBg setFill];
            NSRectFill(NSMakeRect(edX, y, edRight - edX, kLineH));
        }

        NSString *ln = [NSString stringWithFormat:@"%3d", lineIdx + 1];
        [ln drawAtPoint:NSMakePoint(edX + 10, y + 2)
         withAttributes:@{NSFontAttributeName: codeFont, NSForegroundColorAttributeName: (lineIdx == curLine) ? fgColor : gutterFg}];

        int32_t ls = dit_f21(tab.buf, lineIdx);
        int32_t le = dit_f22(tab.buf, lineIdx);
        BOOL inComment = NO;
        BOOL inString  = NO;
        CGFloat cx = edX + kGutterW + 10;

        for (int32_t p = ls; p < le; p++) {
            if (hasSel && p >= selStart && p < selEnd) {
                [selBg setFill];
                NSRectFill(NSMakeRect(cx, y, charW + 0.5, kLineH));
            } else if (self.findOpen && self.findQuery.length > 0) {
                for (NSNumber *mn in self.findMatches) {
                    int32_t mp = mn.intValue;
                    if (p >= mp && p < mp + (int32_t)self.findQuery.length) {
                        [findBg setFill];
                        NSRectFill(NSMakeRect(cx, y, charW + 0.5, kLineH));
                        break;
                    }
                }
            }

            int32_t ch = dit_f19(tab.buf, p);
            if (ch < 0) break;
            if (!inString && (ch == ';' || ch == '#')) inComment = YES;
            NSColor *cc;
            if (inComment) cc = colorFromRGB(dit_f59(4));
            else if (inString) { cc = colorFromRGB(dit_f59(3)); if (ch == '"') inString = NO; }
            else {
                int32_t kind = dit_f58(ch);
                if (ch == '"') inString = YES;
                cc = (mode == 0) ? colorFromRGB(dit_f59(kind)) : fgColor;
            }
            NSString *s = [NSString stringWithFormat:@"%c", (char)ch];
            [s drawAtPoint:NSMakePoint(cx, y + 2)
            withAttributes:@{NSFontAttributeName: codeFont, NSForegroundColorAttributeName: cc}];
            cx += charW;
            if (cx > edRight - 8) break;
        }

        if (self.cursorVisible && lineIdx == curLine) {
            CGFloat curX = edX + kGutterW + 10 + curCol * charW;
            [accentColor setFill];
            NSRectFill(NSMakeRect(curX, y + 1, 2.0, kLineH - 2));
        }
    }

    // 7. Live Minimap
    [bgColor setFill];
    NSRectFill(NSMakeRect(edRight, kTabH + kCrumbH, kMinimapW, H - bottomH - kTabH - kCrumbH));
    [borderColor setFill];
    NSRectFill(NSMakeRect(edRight, kTabH + kCrumbH, 1, H - bottomH - kTabH - kCrumbH));
    CGFloat mmY = edTop;
    for (int32_t li = 0; li < totalLines && mmY < H - bottomH - 4; li++) {
        int32_t ls = dit_f21(tab.buf, li);
        int32_t le = dit_f22(tab.buf, li);
        CGFloat bw = MIN(kMinimapW - 14, (le - ls) * 1.15);
        if (bw > 2) {
            int32_t fc = dit_f19(tab.buf, ls);
            NSColor *mc = (fc == ';' || fc == '#') ? colorFromRGB(dit_f59(4)) : colorFromRGB(dit_f59(1));
            [[mc colorWithAlphaComponent:0.55] setFill];
            NSRectFill(NSMakeRect(edRight + 7, mmY, bw, 2.2));
        }
        mmY += 4.0;
    }

    // 8. Find Bar Overlay (Cmd+F)
    if (self.findOpen) {
        CGFloat fw = 280, fh = 32;
        NSRect fr = NSMakeRect(edRight - fw - 12, kTabH + kCrumbH + 6, fw, fh);
        [sidebarColor setFill];
        NSRectFill(fr);
        [accentColor setFill];
        NSRectFill(NSMakeRect(fr.origin.x, fr.origin.y, fw, 1.5));
        NSString *fLabel = [NSString stringWithFormat:@"Find: %@_", self.findQuery];
        [fLabel drawAtPoint:NSMakePoint(fr.origin.x + 10, fr.origin.y + 8)
             withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: fgColor}];
        NSString *mInfo = self.findMatches.count > 0
            ? [NSString stringWithFormat:@"%ld/%lu", (long)(self.findCurrent % (NSInteger)self.findMatches.count) + 1, (unsigned long)self.findMatches.count]
            : @"0/0";
        [mInfo drawAtPoint:NSMakePoint(fr.origin.x + fw - 44, fr.origin.y + 8)
            withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: gutterFg}];
    }

    // 9. Integrated Bottom Panel (TERMINAL / PROBLEMS / OUTPUT)
    if (self.panelOpen) {
        CGFloat py = H - bottomH;
        [bgColor setFill];
        NSRectFill(NSMakeRect(edX, py, W - edX, kPanelH));
        [borderColor setFill];
        NSRectFill(NSMakeRect(edX, py, W - edX, 1));

        NSArray<NSString *> *ptabs = @[@"TERMINAL", @"PROBLEMS", @"OUTPUT"];
        CGFloat ptx = edX + 14;
        for (NSInteger i = 0; i < 3; i++) {
            BOOL act = (self.panelTab == i);
            [ptabs[i] drawAtPoint:NSMakePoint(ptx, py + 7)
                   withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: act ? fgColor : gutterFg}];
            if (act) {
                [accentColor setFill];
                NSRectFill(NSMakeRect(ptx, py + 24, 62, 1.5));
            }
            ptx += 92;
        }
        [@"▶ Run Check" drawAtPoint:NSMakePoint(W - 92, py + 7)
                     withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x4EC9B0)}];

        NSString *bodyText = self.terminalOutput;
        if (self.panelTab == 1) {
            int32_t pe = dit_f121(tab.buf), be = dit_f122(tab.buf), ce = dit_f123(tab.buf), te = dit_f124(tab.buf);
            if (te == 0) {
                bodyText = [NSString stringWithFormat:@"No problems detected in %@.\nAll brackets (), [], {} are balanced.", tab.title];
            } else {
                bodyText = [NSString stringWithFormat:@"%d problem(s) detected in %@:\n  • Unbalanced () : %d\n  • Unbalanced [] : %d\n  • Unbalanced {} : %d", te, tab.title, pe, be, ce];
            }
        }
        [bodyText drawInRect:NSMakeRect(edX + 14, py + 34, W - edX - 28, kPanelH - 42)
              withAttributes:@{NSFontAttributeName: [NSFont fontWithName:@"Menlo" size:12.0] ?: codeFont,
                               NSForegroundColorAttributeName: fgColor}];
    }

    // 10. Command Palette Overlay (Cmd+Shift+P, powered by pure-Dit dit_f140..f147)
    if (dit_f141(self.palette)) {
        CGFloat pw = 420, ph = 200;
        NSRect pr = NSMakeRect((W - pw) / 2, kTabH + 14, pw, ph);
        [sidebarColor setFill];
        NSRectFill(pr);
        [accentColor setFill];
        NSRectFill(NSMakeRect(pr.origin.x, pr.origin.y, pw, 2));
        [@"Command Palette  (↑/↓, Enter, Esc)" drawAtPoint:NSMakePoint(pr.origin.x + 14, pr.origin.y + 10)
                                            withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: fgColor}];
        NSArray<NSString *> *cmds = @[
            @"File: Save Active File               Cmd+S",
            @"Edit: Undo                           Cmd+Z",
            @"Edit: Redo                     Cmd+Shift+Z",
            @"View: Toggle Dark+ / Light+ Theme    Cmd+T",
            @"View: Toggle Explorer Sidebar        Cmd+B",
            @"Navigate: Go to Line Start            Home"
        ];
        int32_t selIdx = dit_f143(self.palette);
        CGFloat iy = pr.origin.y + 38;
        for (NSInteger i = 0; i < (NSInteger)cmds.count; i++) {
            if ((int32_t)i == selIdx) {
                [statusColor setFill];
                NSRectFill(NSMakeRect(pr.origin.x + 4, iy - 2, pw - 8, 24));
            }
            [cmds[i] drawAtPoint:NSMakePoint(pr.origin.x + 14, iy + 2)
                  withAttributes:@{NSFontAttributeName: [NSFont fontWithName:@"Menlo" size:11.5] ?: uiFont,
                                   NSForegroundColorAttributeName: ((int32_t)i == selIdx) ? [NSColor whiteColor] : fgColor}];
            iy += 25;
        }
    }

    // 11. VS Code Blue Status Bar (#007ACC)
    [statusColor setFill];
    NSRectFill(NSMakeRect(0, H - kStatusH, W, kStatusH));
    int32_t errs = dit_f124(tab.buf);
    int32_t bytes = dit_f14(tab.buf);
    NSDictionary *stAttrs = @{NSFontAttributeName: [NSFont systemFontOfSize:11.5 weight:NSFontWeightMedium],
                              NSForegroundColorAttributeName: [NSColor whiteColor]};
    NSString *leftStatus = [NSString stringWithFormat:@"  ⎇ main    ⊗ %d  |  Tabs %d/%d", errs, dit_f102(self.tabMgr) + 1, dit_f101(self.tabMgr)];
    [leftStatus drawAtPoint:NSMakePoint(8, H - kStatusH + 4) withAttributes:stAttrs];

    NSString *rightStatus = [NSString stringWithFormat:@"Ln %d, Col %d   %d B   %@   Pure Dit  ",
                             curLine + 1, curCol + 1, bytes, mode == 0 ? @"Dark+" : @"Light+"];
    NSSize rs = [rightStatus sizeWithAttributes:stAttrs];
    [rightStatus drawAtPoint:NSMakePoint(W - rs.width - 10, H - kStatusH + 4) withAttributes:stAttrs];
}

@end

@interface DitAppDelegate : NSObject <NSApplicationDelegate>
@property (nonatomic, strong) NSWindow *window;
@property (nonatomic, strong) DitEditorView *editorView;
@end

@implementation DitAppDelegate
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    NSRect frame = NSMakeRect(0, 0, 1140, 720);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                              NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    self.window = [[NSWindow alloc] initWithContentRect:frame
                                              styleMask:style
                                                backing:NSBackingStoreBuffered
                                                  defer:NO];
    self.window.title = @"DitEditor — Pure Dit Code Editor";
    self.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    [self.window center];

    self.editorView = [[DitEditorView alloc] initWithFrame:frame];
    self.window.contentView = self.editorView;
    [self.window makeKeyAndOrderFront:nil];
    [self.window makeFirstResponder:self.editorView];
    [NSApp activateIgnoringOtherApps:YES];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    return YES;
}
@end

int main(int argc, const char *argv[]) {
    @autoreleasepool {
        NSApplication *app = [NSApplication sharedApplication];
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        DitAppDelegate *del = [DitAppDelegate new];
        app.delegate = del;
        [app run];
    }
    return 0;
}
