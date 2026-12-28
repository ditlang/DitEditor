// DitEditor / desktop/main.m
// Thin native macOS AppKit host for the pure-Dit editor engine (dit build --lib).
// All buffer edits, undo/redo, syntax token classification, theme colors, tabs,
// diagnostics, and command dispatch execute inside compiled Dit code (dit_f*).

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
extern int32_t dit_f124(int32_t buf);                                  // diag_total_errors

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
@property (nonatomic, assign) NSInteger scrollLine;
@property (nonatomic, copy) NSString *workspaceDir;
@property (nonatomic, assign) BOOL cursorVisible;
@property (nonatomic, strong) NSTimer *blinkTimer;
- (void)openFilePath:(NSString *)path;
- (void)saveActiveFile;
@end

static const CGFloat kActivityW = 46.0;
static const CGFloat kSidebarW  = 210.0;
static const CGFloat kTabH      = 34.0;
static const CGFloat kCrumbH    = 24.0;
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

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        _tabs = [NSMutableArray array];
        _explorerFiles = [NSMutableArray array];
        _tabMgr = dit_f100(16);
        _scrollLine = 0;
        _cursorVisible = YES;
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
        } else {
            [self createScratchTabWithTitle:@"welcome.dt" text:@";; Welcome to DitEditor!\n;; Pure Dit engine + native macOS AppKit host.\n\nf0 >v@i P\"Hello, DitEditor!\\n\"\n"];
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
    [self setNeedsDisplay:YES];
}

- (void)openFilePath:(NSString *)path {
    for (NSUInteger i = 0; i < self.tabs.count; i++) {
        if ([self.tabs[i].path isEqualToString:path]) {
            dit_f106(self.tabMgr, (int32_t)i);
            self.scrollLine = 0;
            [self setNeedsDisplay:YES];
            return;
        }
    }
    NSString *content = [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil];
    if (!content) return;
    [self createScratchTabWithTitle:[path lastPathComponent] text:content];
    DitTab *tab = [self activeTab];
    tab.path = path;
    [[self window] setTitle:[NSString stringWithFormat:@"DitEditor — %@", tab.title]];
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
    int32_t len = dit_f14(tab.buf);
    NSMutableData *data = [NSMutableData dataWithCapacity:(NSUInteger)len];
    for (int32_t i = 0; i < len; i++) {
        uint8_t c = (uint8_t)(dit_f19(tab.buf, i) & 0xFF);
        [data appendBytes:&c length:1];
    }
    if ([data writeToFile:tab.path atomically:YES]) {
        dit_f87(tab.ed, 7, 0); // pure-Dit mark_saved
        [[self window] setTitle:[NSString stringWithFormat:@"DitEditor — %@", tab.title]];
        [self setNeedsDisplay:YES];
    }
}

- (void)openFileDialog {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = YES;
    panel.canChooseDirectories = NO;
    if ([panel runModal] == NSModalResponseOK && panel.URL.path) {
        [self openFilePath:panel.URL.path];
    }
}

- (void)ensureCursorVisible {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t line = dit_f24(tab.buf);
    CGFloat editorH = MAX(1, self.bounds.size.height - kTabH - kCrumbH - kStatusH - 12);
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
    int32_t target  = curLine + delta;
    if (target < 0) target = 0;
    if (target > maxLine) target = maxLine;
    int32_t ls = dit_f21(tab.buf, target);
    int32_t le = dit_f22(tab.buf, target);
    int32_t pos = ls + curCol;
    if (pos > le) pos = le;
    dit_f26(tab.buf, pos);
    [self ensureCursorVisible];
}

- (void)keyDown:(NSEvent *)event {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    self.cursorVisible = YES;

    NSEventModifierFlags mods = event.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask;
    NSString *chars = event.charactersIgnoringModifiers;
    unsigned short keyCode = event.keyCode;

    if (mods & NSEventModifierFlagCommand) {
        if ([chars isEqualToString:@"s"]) { [self saveActiveFile]; return; }
        if ([chars isEqualToString:@"o"]) { [self openFileDialog]; return; }
        if ([chars isEqualToString:@"z"]) {
            dit_f87(tab.ed, (mods & NSEventModifierFlagShift) ? 6 : 5, 0);
            [self ensureCursorVisible]; [self setNeedsDisplay:YES]; return;
        }
        if ([chars isEqualToString:@"b"]) { dit_f87(tab.ed, 9, 0); [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"t"]) { dit_f87(tab.ed, 8, 0); [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"n"]) { [self createScratchTabWithTitle:@"untitled.dt" text:@""]; return; }
        return;
    }

    switch (keyCode) {
        case 123: dit_f87(tab.ed, 3, 0); [self ensureCursorVisible]; break;  // Left
        case 124: dit_f87(tab.ed, 4, 0); [self ensureCursorVisible]; break;  // Right
        case 125: [self moveCursorVertical:1]; break;                         // Down
        case 126: [self moveCursorVertical:-1]; break;                        // Up
        case 51:  dit_f87(tab.ed, 2, 0); [self ensureCursorVisible]; break;  // Backspace
        case 36:  dit_f87(tab.ed, 1, 10); [self ensureCursorVisible]; break; // Return
        case 48:  dit_f87(tab.ed, 1, 32); dit_f87(tab.ed, 1, 32); break;     // Tab (2 spaces)
        case 115: dit_f87(tab.ed, 10, 0); break;                              // Home
        case 119: dit_f87(tab.ed, 11, 0); break;                              // End
        default: {
            NSString *typed = event.characters;
            if (typed.length > 0) {
                unichar uc = [typed characterAtIndex:0];
                if (uc >= 32 && uc <= 126) {
                    dit_f87(tab.ed, 1, (int32_t)uc);
                    [self ensureCursorVisible];
                }
            }
            break;
        }
    }
    [self setNeedsDisplay:YES];
}

- (void)scrollWheel:(NSEvent *)event {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t lines = dit_f20(tab.buf);
    if (event.scrollingDeltaY < 0) self.scrollLine++;
    else if (event.scrollingDeltaY > 0) self.scrollLine--;
    if (self.scrollLine < 0) self.scrollLine = 0;
    if (self.scrollLine > lines - 1) self.scrollLine = MAX(0, lines - 1);
    [self setNeedsDisplay:YES];
}

- (void)mouseDown:(NSEvent *)event {
    [[self window] makeFirstResponder:self];
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    DitTab *tab = [self activeTab];
    if (!tab) return;

    int32_t sidebarOpen = dit_f83(tab.ed);
    CGFloat edX = kActivityW + (sidebarOpen ? kSidebarW : 0);

    // Activity bar clicks
    if (p.x < kActivityW) {
        if (p.y >= 12 && p.y <= 52) dit_f87(tab.ed, 9, 0);     // Toggle sidebar
        else if (p.y >= 62 && p.y <= 102) [self openFileDialog]; // Open file
        else if (p.y >= 112 && p.y <= 152) dit_f87(tab.ed, 8, 0); // Toggle theme
        [self setNeedsDisplay:YES];
        return;
    }

    // Sidebar file clicks
    if (sidebarOpen && p.x < edX && p.y >= 34) {
        NSInteger idx = (NSInteger)((p.y - 34) / 22.0);
        if (idx >= 0 && idx < (NSInteger)self.explorerFiles.count) {
            NSString *rel = self.explorerFiles[idx];
            [self openFilePath:[self.workspaceDir stringByAppendingPathComponent:rel]];
        }
        return;
    }

    // Tab bar clicks
    if (p.x >= edX && p.y < kTabH) {
        NSInteger tidx = (NSInteger)((p.x - edX) / 140.0);
        if (tidx >= 0 && tidx < (NSInteger)self.tabs.count) {
            dit_f106(self.tabMgr, (int32_t)tidx);
            self.scrollLine = 0;
            [[self window] setTitle:[NSString stringWithFormat:@"DitEditor — %@", [self activeTab].title]];
            [self setNeedsDisplay:YES];
        }
        return;
    }

    // Editor area click -> position cursor via pure-Dit line/col
    if (p.x >= edX + kGutterW && p.y >= kTabH + kCrumbH && p.y < self.bounds.size.height - kStatusH) {
        NSInteger clickedLine = self.scrollLine + (NSInteger)((p.y - kTabH - kCrumbH - 6) / kLineH);
        int32_t maxLine = dit_f20(tab.buf) - 1;
        if (clickedLine < 0) clickedLine = 0;
        if (clickedLine > maxLine) clickedLine = maxLine;
        CGFloat charW = [@"M" sizeWithAttributes:@{NSFontAttributeName: [NSFont fontWithName:@"Menlo" size:13.0] ?: [NSFont monospacedSystemFontOfSize:13.0 weight:NSFontWeightRegular]}].width;
        NSInteger col = (NSInteger)round((p.x - (edX + kGutterW + 10)) / MAX(1.0, charW));
        if (col < 0) col = 0;
        int32_t ls = dit_f21(tab.buf, (int32_t)clickedLine);
        int32_t le = dit_f22(tab.buf, (int32_t)clickedLine);
        int32_t target = ls + (int32_t)col;
        if (target > le) target = le;
        dit_f26(tab.buf, target);
        self.cursorVisible = YES;
        [self setNeedsDisplay:YES];
    }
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

    NSColor *bgColor      = colorFromRGB(dit_f70(mode));
    NSColor *fgColor      = colorFromRGB(dit_f71(mode));
    NSColor *sidebarColor = colorFromRGB(dit_f72(mode));
    NSColor *statusColor  = colorFromRGB(dit_f73(mode));
    NSColor *activeLineBg = colorFromRGB(dit_f74(mode));
    NSColor *accentColor  = colorFromRGB(dit_f75(mode));
    NSColor *gutterFg     = colorFromRGB(dit_f76(mode));
    NSColor *borderColor  = mode == 0 ? colorFromRGB(0x1B1B1C) : colorFromRGB(0xD4D4D4);
    NSColor *activityBg   = mode == 0 ? colorFromRGB(0x333333) : colorFromRGB(0x2C2C2C);

    NSFont *uiFont   = [NSFont systemFontOfSize:12.0 weight:NSFontWeightRegular];
    NSFont *uiBold   = [NSFont systemFontOfSize:11.0 weight:NSFontWeightSemibold];
    NSFont *codeFont = [NSFont fontWithName:@"Menlo" size:13.0] ?: [NSFont monospacedSystemFontOfSize:13.0 weight:NSFontWeightRegular];
    CGFloat charW    = [@"M" sizeWithAttributes:@{NSFontAttributeName: codeFont}].width;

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
    NSDictionary *iconAttrs = @{NSFontAttributeName: [NSFont systemFontOfSize:16.0], NSForegroundColorAttributeName: [NSColor colorWithWhite:0.85 alpha:1.0]};
    [@"▤" drawAtPoint:NSMakePoint(14, 20) withAttributes:iconAttrs];
    [@"⊕" drawAtPoint:NSMakePoint(14, 70) withAttributes:iconAttrs];
    [@"◐" drawAtPoint:NSMakePoint(14, 120) withAttributes:iconAttrs];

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
            NSColor *tc = isActive ? fgColor : gutterFg;
            [rel drawAtPoint:NSMakePoint(kActivityW + 14, fy + 3)
              withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: tc}];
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
        NSRect tr = NSMakeRect(tx, 0, 140, kTabH);
        [(act ? bgColor : sidebarColor) setFill];
        NSRectFill(tr);
        if (act) {
            [accentColor setFill];
            NSRectFill(NSMakeRect(tx, 0, 140, 2));
        }
        [borderColor setFill];
        NSRectFill(NSMakeRect(tx + 139, 0, 1, kTabH));
        NSString *lbl = dit_f81(t.ed) ? [NSString stringWithFormat:@"%@ ●", t.title] : t.title;
        [lbl drawAtPoint:NSMakePoint(tx + 14, 9)
          withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: act ? fgColor : gutterFg}];
        tx += 140;
    }
    [borderColor setFill];
    NSRectFill(NSMakeRect(edX, kTabH - 1, W - edX, 1));

    // 5. Breadcrumb Bar
    NSString *crumb = tab.title ? [NSString stringWithFormat:@"DitEditor  ›  %@", tab.title] : @"DitEditor";
    [crumb drawAtPoint:NSMakePoint(edX + 14, kTabH + 4)
        withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: gutterFg}];
    [borderColor setFill];
    NSRectFill(NSMakeRect(edX, kTabH + kCrumbH - 1, W - edX, 1));

    // 6. Editor Lines (syntax highlighted via pure-Dit dit_f58 + dit_f59)
    int32_t totalLines = dit_f20(tab.buf);
    int32_t curLine    = dit_f24(tab.buf);
    int32_t curCol     = dit_f25(tab.buf);
    int32_t curPos     = dit_f12(tab.buf);
    CGFloat edTop      = kTabH + kCrumbH + 6;
    CGFloat edH        = H - edTop - kStatusH;
    NSInteger visLines = MAX(1, (NSInteger)(edH / kLineH));

    for (NSInteger r = 0; r < visLines; r++) {
        int32_t lineIdx = (int32_t)(self.scrollLine + r);
        if (lineIdx >= totalLines) break;
        CGFloat y = edTop + r * kLineH;

        if (lineIdx == curLine) {
            [activeLineBg setFill];
            NSRectFill(NSMakeRect(edX, y, W - edX, kLineH));
        }

        // Line number
        NSString *ln = [NSString stringWithFormat:@"%3d", lineIdx + 1];
        NSColor *lnc = (lineIdx == curLine) ? fgColor : gutterFg;
        [ln drawAtPoint:NSMakePoint(edX + 10, y + 2)
         withAttributes:@{NSFontAttributeName: codeFont, NSForegroundColorAttributeName: lnc}];

        // Characters
        int32_t ls = dit_f21(tab.buf, lineIdx);
        int32_t le = dit_f22(tab.buf, lineIdx);
        BOOL inComment = NO;
        BOOL inString  = NO;
        CGFloat cx = edX + kGutterW + 10;

        for (int32_t p = ls; p < le; p++) {
            int32_t ch = dit_f19(tab.buf, p);
            if (ch < 0) break;
            if (!inString && (ch == ';' || ch == '#')) inComment = YES;
            NSColor *cc;
            if (inComment) {
                cc = colorFromRGB(dit_f59(4));
            } else if (inString) {
                cc = colorFromRGB(dit_f59(3));
                if (ch == '"') inString = NO;
            } else {
                int32_t kind = dit_f58(ch);
                if (ch == '"') inString = YES;
                cc = (mode == 0) ? colorFromRGB(dit_f59(kind)) : fgColor;
            }
            NSString *s = [NSString stringWithFormat:@"%c", (char)ch];
            [s drawAtPoint:NSMakePoint(cx, y + 2)
            withAttributes:@{NSFontAttributeName: codeFont, NSForegroundColorAttributeName: cc}];
            cx += charW;
            if (cx > W - 12) break;
        }

        // Cursor bar
        if (self.cursorVisible && lineIdx == curLine) {
            CGFloat curX = edX + kGutterW + 10 + curCol * charW;
            [accentColor setFill];
            NSRectFill(NSMakeRect(curX, y + 1, 2.0, kLineH - 2));
        }
    }

    // 7. VS Code Blue Status Bar (#007ACC)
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
    (void)curPos;
}

@end

@interface DitAppDelegate : NSObject <NSApplicationDelegate>
@property (nonatomic, strong) NSWindow *window;
@property (nonatomic, strong) DitEditorView *editorView;
@end

@implementation DitAppDelegate
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    NSRect frame = NSMakeRect(0, 0, 1080, 680);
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
