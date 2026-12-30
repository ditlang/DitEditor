// DitEditor / desktop/main.m
// Native macOS AppKit host for the pure-Dit editor engine (dit build --lib).
// Pure-Dit engine drives: gap buffer, lines, cursor/selection, undo/redo, syntax
// highlighting, themes, multi-tabs, split-pane layout (dit_f110..f117),
// bracket diagnostics (dit_f121..f124), and command palette (dit_f140..f147).

#import <Cocoa/Cocoa.h>
#include <stdint.h>
#include <dlfcn.h>

// Pure-Dit C-ABI exports from src/engine.dt (shared cross-platform header)
#include "../src/dit_engine.h"

static NSColor *colorFromRGB(int32_t rgb) {
    return [NSColor colorWithCalibratedRed:((rgb >> 16) & 0xFF) / 255.0
                                     green:((rgb >> 8) & 0xFF) / 255.0
                                      blue:(rgb & 0xFF) / 255.0
                                     alpha:1.0];
}

// Crisp CoreGraphics / NSBezierPath vector icons (zero blurry Unicode glyphs)
static void drawRoundedBox(NSRect r, CGFloat rad, NSColor *fill, NSColor *stroke) {
    NSBezierPath *p = [NSBezierPath bezierPathWithRoundedRect:r xRadius:rad yRadius:rad];
    if (fill) { [fill setFill]; [p fill]; }
    if (stroke) { [stroke setStroke]; p.lineWidth = 1.0; [p stroke]; }
}

static NSColor *fileBadgeColor(NSString *name) {
    if ([name hasSuffix:@".dt"]) return colorFromRGB(0x4FC1FF);
    if ([name hasSuffix:@".m"])  return colorFromRGB(0xC586C0);
    if ([name hasSuffix:@".md"]) return colorFromRGB(0xDCDCAA);
    if ([name hasSuffix:@".json"]) return colorFromRGB(0xB5CEA8);
    return colorFromRGB(0x888888);
}

static void drawIconFiles(NSPoint o, NSColor *c) {
    [c setStroke];
    NSBezierPath *back = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(o.x + 5, o.y + 1, 11, 14) xRadius:1.5 yRadius:1.5];
    back.lineWidth = 1.4; [back stroke];
    [colorFromRGB(0x2B2B2D) setFill];
    NSRectFill(NSMakeRect(o.x + 2, o.y + 4, 11, 14));
    NSBezierPath *front = [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(o.x + 2, o.y + 4, 11, 14) xRadius:1.5 yRadius:1.5];
    front.lineWidth = 1.4; [front stroke];
}

static void drawIconSearch(NSPoint o, NSColor *c) {
    [c setStroke];
    NSBezierPath *ring = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(o.x + 2, o.y + 2, 11, 11)];
    ring.lineWidth = 1.6; [ring stroke];
    NSBezierPath *h = [NSBezierPath bezierPath];
    [h moveToPoint:NSMakePoint(o.x + 11.5, o.y + 11.5)];
    [h lineToPoint:NSMakePoint(o.x + 16.5, o.y + 16.5)];
    h.lineWidth = 1.8; h.lineCapStyle = NSLineCapStyleRound; [h stroke];
}

static void drawIconGit(NSPoint o, NSColor *c) {
    [c setStroke]; [c setFill];
    NSBezierPath *l1 = [NSBezierPath bezierPath];
    [l1 moveToPoint:NSMakePoint(o.x + 5, o.y + 5)]; [l1 lineToPoint:NSMakePoint(o.x + 5, o.y + 14)];
    [l1 moveToPoint:NSMakePoint(o.x + 5, o.y + 10)]; [l1 curveToPoint:NSMakePoint(o.x + 13, o.y + 6) controlPoint1:NSMakePoint(o.x + 9, o.y + 10) controlPoint2:NSMakePoint(o.x + 13, o.y + 9)];
    l1.lineWidth = 1.5; [l1 stroke];
    [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(o.x + 2.5, o.y + 2.5, 5, 5)] fill];
    [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(o.x + 2.5, o.y + 12.5, 5, 5)] fill];
    [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(o.x + 10.5, o.y + 3.5, 5, 5)] fill];
}

static void drawIconExtensions(NSPoint o, NSColor *c) {
    [c setStroke];
    NSRect rects[4] = {
        NSMakeRect(o.x + 2, o.y + 9, 6, 6),
        NSMakeRect(o.x + 10, o.y + 9, 6, 6),
        NSMakeRect(o.x + 2, o.y + 1.5, 6, 6),
        NSMakeRect(o.x + 11, o.y + 1, 6, 6)
    };
    for (int i = 0; i < 4; i++) {
        NSBezierPath *bp = [NSBezierPath bezierPathWithRoundedRect:rects[i] xRadius:1 yRadius:1];
        bp.lineWidth = 1.4; [bp stroke];
    }
}

static void drawIconBolt(NSPoint o, NSColor *c) {
    [c setStroke];
    NSBezierPath *p = [NSBezierPath bezierPath];
    [p moveToPoint:NSMakePoint(o.x + 10.5, o.y + 1.5)];
    [p lineToPoint:NSMakePoint(o.x + 3.5, o.y + 10)];
    [p lineToPoint:NSMakePoint(o.x + 9, o.y + 10)];
    [p lineToPoint:NSMakePoint(o.x + 7.5, o.y + 17)];
    [p lineToPoint:NSMakePoint(o.x + 14.5, o.y + 8)];
    [p lineToPoint:NSMakePoint(o.x + 9, o.y + 8)];
    [p closePath];
    p.lineWidth = 1.3; p.lineJoinStyle = NSLineJoinStyleRound; [p stroke];
}

static void drawIconPalette(NSPoint o, NSColor *c) {
    [c setStroke];
    NSBezierPath *p = [NSBezierPath bezierPath];
    [p moveToPoint:NSMakePoint(o.x + 3, o.y + 4.5)];
    [p lineToPoint:NSMakePoint(o.x + 8, o.y + 9)];
    [p lineToPoint:NSMakePoint(o.x + 3, o.y + 13.5)];
    [p moveToPoint:NSMakePoint(o.x + 9.5, o.y + 13.5)];
    [p lineToPoint:NSMakePoint(o.x + 15.5, o.y + 13.5)];
    p.lineWidth = 1.6; p.lineCapStyle = NSLineCapStyleRound; p.lineJoinStyle = NSLineJoinStyleRound; [p stroke];
}

static void drawIconTheme(NSPoint o, NSColor *c) {
    [c setStroke]; [c setFill];
    NSBezierPath *circ = [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(o.x + 2, o.y + 2, 14, 14)];
    circ.lineWidth = 1.5; [circ stroke];
    NSBezierPath *half = [NSBezierPath bezierPath];
    [half moveToPoint:NSMakePoint(o.x + 9, o.y + 2)];
    [half appendBezierPathWithArcWithCenter:NSMakePoint(o.x + 9, o.y + 9) radius:7 startAngle:90 endAngle:270 clockwise:NO];
    [half closePath];
    [half fill];
}

static void drawIconPlay(NSPoint o, NSColor *c) {
    [c setFill];
    NSBezierPath *p = [NSBezierPath bezierPath];
    [p moveToPoint:NSMakePoint(o.x + 4, o.y + 2.5)];
    [p lineToPoint:NSMakePoint(o.x + 15, o.y + 9)];
    [p lineToPoint:NSMakePoint(o.x + 4, o.y + 15.5)];
    [p closePath];
    [p fill];
}

static void drawIconPlus(NSPoint o, NSColor *c) {
    [c setStroke];
    NSBezierPath *p = [NSBezierPath bezierPath];
    [p moveToPoint:NSMakePoint(o.x + 6, o.y + 1)]; [p lineToPoint:NSMakePoint(o.x + 6, o.y + 11)];
    [p moveToPoint:NSMakePoint(o.x + 1, o.y + 6)]; [p lineToPoint:NSMakePoint(o.x + 11, o.y + 6)];
    p.lineWidth = 1.5; p.lineCapStyle = NSLineCapStyleRound; [p stroke];
}

static void drawIconFolder(NSPoint o, NSColor *c) {
    [c setStroke];
    NSBezierPath *p = [NSBezierPath bezierPath];
    [p moveToPoint:NSMakePoint(o.x + 1, o.y + 3)]; [p lineToPoint:NSMakePoint(o.x + 5, o.y + 3)];
    [p lineToPoint:NSMakePoint(o.x + 6.5, o.y + 5)]; [p lineToPoint:NSMakePoint(o.x + 12, o.y + 5)];
    [p lineToPoint:NSMakePoint(o.x + 12, o.y + 11)]; [p lineToPoint:NSMakePoint(o.x + 1, o.y + 11)];
    [p closePath]; p.lineWidth = 1.3; p.lineJoinStyle = NSLineJoinStyleRound; [p stroke];
}

static void drawIconTrash(NSPoint o, NSColor *c) {
    [c setStroke];
    NSBezierPath *p = [NSBezierPath bezierPath];
    [p moveToPoint:NSMakePoint(o.x + 1.5, o.y + 3)]; [p lineToPoint:NSMakePoint(o.x + 10.5, o.y + 3)];
    [p moveToPoint:NSMakePoint(o.x + 3, o.y + 3)]; [p lineToPoint:NSMakePoint(o.x + 3.5, o.y + 11)];
    [p lineToPoint:NSMakePoint(o.x + 8.5, o.y + 11)]; [p lineToPoint:NSMakePoint(o.x + 9, o.y + 3)];
    [p moveToPoint:NSMakePoint(o.x + 4.5, o.y + 1.5)]; [p lineToPoint:NSMakePoint(o.x + 7.5, o.y + 1.5)];
    p.lineWidth = 1.3; p.lineCapStyle = NSLineCapStyleRound; [p stroke];
}

static void drawIconPencil(NSPoint o, NSColor *c) {
    [c setStroke];
    NSBezierPath *p = [NSBezierPath bezierPath];
    [p moveToPoint:NSMakePoint(o.x + 2, o.y + 10.5)];
    [p lineToPoint:NSMakePoint(o.x + 9.5, o.y + 2.5)];
    [p lineToPoint:NSMakePoint(o.x + 11.5, o.y + 4.5)];
    [p lineToPoint:NSMakePoint(o.x + 4, o.y + 12)];
    [p closePath]; p.lineWidth = 1.2; p.lineJoinStyle = NSLineJoinStyleRound; [p stroke];
}

static NSString *runShell(NSString *cmd, NSString *cwd) {
    NSTask *task = [NSTask new];
    task.launchPath = @"/bin/sh";
    task.currentDirectoryPath = cwd ?: @"/";
    task.arguments = @[@"-c", cmd];
    NSPipe *pipe = [NSPipe pipe];
    task.standardOutput = pipe;
    task.standardError = pipe;
    @try {
        [task launch];
        NSData *data = [[pipe fileHandleForReading] readDataToEndOfFile];
        [task waitUntilExit];
        return [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: @"";
    } @catch (NSException *ex) {
        return [NSString stringWithFormat:@"error: %@\n", ex.reason];
    }
}

@interface DitTab : NSObject
@property (nonatomic, assign) int32_t buf;
@property (nonatomic, assign) int32_t hist;
@property (nonatomic, assign) int32_t sel;
@property (nonatomic, assign) int32_t vp;
@property (nonatomic, assign) int32_t ed;
@property (nonatomic, assign) int32_t fold;
@property (nonatomic, strong) NSMutableSet<NSNumber *> *gitAddedLines;
@property (nonatomic, strong) NSMutableSet<NSNumber *> *gitModLines;
@property (nonatomic, assign) BOOL pinned;
@property (nonatomic, assign) NSInteger savedScrollLine;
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
@property (nonatomic, assign) int32_t layoutGeo;
@property (nonatomic, assign) BOOL splitEnabled;
@property (nonatomic, assign) NSInteger scrollLine;
@property (nonatomic, copy) NSString *workspaceDir;
@property (nonatomic, assign) BOOL cursorVisible;
@property (nonatomic, strong) NSTimer *blinkTimer;
@property (nonatomic, assign) BOOL draggingSelection;
@property (nonatomic, assign) int32_t dragAnchor;

// Sidebar mode: 0=EXPLORER, 1=SEARCH, 2=GIT, 3=EXTENSIONS & MCP
@property (nonatomic, assign) NSInteger sidebarMode;

// Zen mode & multi-cursor
@property (nonatomic, assign) BOOL zenMode;
@property (nonatomic, strong) NSMutableArray<NSNumber *> *extraCursors;

// Settings / Profile (.diteditor.json)
@property (nonatomic, assign) CGFloat editorFontSize;
@property (nonatomic, assign) NSInteger tabSize;
@property (nonatomic, assign) BOOL showMinimap;
@property (nonatomic, assign) BOOL autoPair;
@property (nonatomic, assign) BOOL autoIndent;
@property (nonatomic, copy) NSString *profileName;

// Native .dylib micro-plugins
@property (nonatomic, strong) NSMutableArray<NSString *> *plugins;

// Workspace Trust & Local History
@property (nonatomic, assign) BOOL workspaceTrusted;
@property (nonatomic, strong) NSMutableArray<NSString *> *historyEntries;
@property (nonatomic, copy) NSString *lastTestStatus;
@property (nonatomic, assign) NSInteger stickyScrollTargetLine;

// Workspace search state
@property (nonatomic, assign) BOOL wsSearchFocused;
@property (nonatomic, strong) NSMutableString *wsQuery;
@property (nonatomic, strong) NSMutableArray<NSDictionary *> *wsResults;

// Git source control state
@property (nonatomic, copy) NSString *gitBranch;
@property (nonatomic, strong) NSMutableArray<NSString *> *gitChanges;

// Integrated bottom panel state
@property (nonatomic, assign) BOOL panelOpen;
@property (nonatomic, assign) NSInteger panelTab; // 0=TERMINAL, 1=PROBLEMS, 2=OUTPUT, 3=DEBUG, 4=TASKS/KANBAN, 5=MERGE, 6=AI
@property (nonatomic, copy) NSString *terminalOutput;

// Pure-Dit Debugger panel state (src/debug.dt: f155..f162)
@property (nonatomic, assign) int32_t dbgState;
@property (nonatomic, strong) NSMutableArray<NSDictionary *> *debugBreakpoints;

// Pure-Dit Tasks & Kanban board state (src/tasks.dt: f163..f167, src/kanban.dt: f187..f189)
@property (nonatomic, assign) int32_t tasksState;
@property (nonatomic, assign) int32_t kanbanState;
@property (nonatomic, strong) NSMutableArray<NSMutableDictionary *> *kanbanCards;
@property (nonatomic, strong) NSMutableArray<NSDictionary *> *kanbanHitBoxes;

// Pure-Dit 3-Way Merge panel state (src/merge.dt: f168..f172)
@property (nonatomic, assign) NSInteger mergeResolved;

// Pure-Dit AI ghost-text & chat/agent panel state (src/ai.dt: f178..f182)
@property (nonatomic, assign) int32_t aiState;
@property (nonatomic, assign) NSInteger aiMode; // 0=Ask, 1=Edit, 2=Agent
@property (nonatomic, assign) NSInteger aiTurns;
@property (nonatomic, assign) BOOL aiGhostActive;
@property (nonatomic, copy) NSString *aiGhostText;
@property (nonatomic, copy) NSString *aiLog;

// Pure-Dit Remote workspace state (src/remote.dt: f183..f186)
@property (nonatomic, assign) int32_t remoteState;
@property (nonatomic, assign) NSInteger remoteMode; // 0=Local, 1=SSH, 2=DevContainer, 3=Tunnel

// Loaded workspace configs (.diteditor/ or .vscode/)
@property (nonatomic, strong) NSMutableArray<NSDictionary *> *tasksConfig;
@property (nonatomic, strong) NSMutableArray<NSDictionary *> *launchConfigs;

// Find & Replace bar (Cmd+F / Cmd+H)
@property (nonatomic, assign) BOOL findOpen;
@property (nonatomic, assign) BOOL replaceFocus;
@property (nonatomic, strong) NSMutableString *findQuery;
@property (nonatomic, strong) NSMutableString *replaceQuery;
@property (nonatomic, strong) NSMutableArray<NSNumber *> *findMatches;
@property (nonatomic, assign) NSInteger findCurrent;

// Quick Open overlay (Cmd+P)
@property (nonatomic, assign) BOOL quickOpenVisible;
@property (nonatomic, strong) NSMutableString *quickOpenQuery;
@property (nonatomic, strong) NSMutableArray<NSString *> *quickOpenItems;
@property (nonatomic, assign) NSInteger quickOpenSel;

// Go to Line overlay (Ctrl+G)
@property (nonatomic, assign) BOOL gotoLineVisible;
@property (nonatomic, strong) NSMutableString *gotoLineQuery;
@property (nonatomic, assign) NSPoint hoverPoint;

// Power-user editor features (v0.7.0)
@property (nonatomic, assign) BOOL renderWhitespace;
@property (nonatomic, assign) BOOL wordWrap;
@property (nonatomic, assign) BOOL peekVisible;
@property (nonatomic, copy) NSString *peekTitle;
@property (nonatomic, copy) NSString *peekBody;
@property (nonatomic, assign) BOOL diffColoredMode;
@property (nonatomic, assign) NSInteger colorEditLine;
@property (nonatomic, assign) NSRange colorEditRange;
@property (nonatomic, copy) NSString *colorEditPrefix;

// v0.8.0 features: Markdown Preview, Screencast Mode, Centered Layout, Regex Find
@property (nonatomic, assign) BOOL mdPreviewOpen;
@property (nonatomic, assign) BOOL screencastMode;
@property (nonatomic, copy) NSString *lastKeyText;
@property (nonatomic, assign) CFAbsoluteTime lastKeyTime;
@property (nonatomic, assign) BOOL centeredLayout;
@property (nonatomic, assign) BOOL findRegex;
@property (nonatomic, assign) BOOL findRegexInvalid;

// v0.9.0 VS Code Core Parity: IntelliSense, Hover Docs, Nav History, Folder Tree
@property (nonatomic, assign) BOOL acVisible;
@property (nonatomic, strong) NSMutableArray<NSDictionary *> *acItems;
@property (nonatomic, assign) NSInteger acSel;
@property (nonatomic, strong) NSMutableString *acPrefix;
@property (nonatomic, copy) NSString *hoverDocText;
@property (nonatomic, assign) NSPoint hoverDocPos;
@property (nonatomic, strong) NSMutableArray<NSDictionary *> *navHistory;
@property (nonatomic, strong) NSMutableSet<NSString *> *collapsedFolders;
@property (nonatomic, strong) NSTextField *termInput;
@end

static const CGFloat kActivityW = 52.0;
static const CGFloat kSidebarW  = 242.0;
static const CGFloat kMinimapW  = 86.0;
static const CGFloat kTabW      = 158.0;
static const CGFloat kTabH      = 38.0;
static const CGFloat kCrumbH    = 28.0;
static const CGFloat kPanelH    = 160.0;
static const CGFloat kStatusH   = 26.0;
static const CGFloat kGutterW   = 54.0;
static const CGFloat kLineH     = 21.0;

@implementation DitEditorView

- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }

- (void)updateTrackingAreas {
    [super updateTrackingAreas];
    for (NSTrackingArea *ta in [self.trackingAreas copy]) [self removeTrackingArea:ta];
    NSTrackingArea *area = [[NSTrackingArea alloc] initWithRect:self.bounds
                                                        options:(NSTrackingMouseMoved | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect)
                                                          owner:self
                                                       userInfo:nil];
    [self addTrackingArea:area];
}

- (void)mouseMoved:(NSEvent *)event {
    self.hoverPoint = [self convertPoint:event.locationInWindow fromView:nil];
    DitTab *tab = [self activeTab];
    self.hoverDocText = nil;
    if (tab && !self.zenMode) {
        CGFloat edX = kActivityW + (dit_f83(tab.ed) ? kSidebarW : 0);
        CGFloat bottomH = kStatusH + (self.panelOpen ? kPanelH : 0);
        if (self.hoverPoint.x >= edX + kGutterW && self.hoverPoint.x < self.bounds.size.width - kMinimapW &&
            self.hoverPoint.y >= kTabH + kCrumbH && self.hoverPoint.y < self.bounds.size.height - bottomH) {
            int32_t pos = [self bufferPosFromPoint:self.hoverPoint edX:edX];
            NSString *tok = [self wordAtPos:pos inTab:tab startOut:nil endOut:nil];
            NSString *doc = [self hoverDocForToken:tok inTab:tab];
            if (doc) { self.hoverDocText = doc; self.hoverDocPos = self.hoverPoint; }
        }
    }
    [self setNeedsDisplay:YES];
}

- (DitTab *)activeTab {
    if (self.tabs.count == 0) return nil;
    int32_t idx = dit_f102(self.tabMgr);
    if (idx < 0 || idx >= (int32_t)self.tabs.count) idx = 0;
    return self.tabs[idx];
}

- (DitTab *)secondaryTab {
    if (self.tabs.count < 2) return [self activeTab];
    int32_t idx = dit_f102(self.tabMgr);
    return self.tabs[(idx + 1) % self.tabs.count];
}

- (NSFont *)codeFont {
    CGFloat sz = self.editorFontSize > 8 ? self.editorFontSize : 13.0;
    return [NSFont fontWithName:@"Menlo" size:sz] ?: [NSFont monospacedSystemFontOfSize:sz weight:NSFontWeightRegular];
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

- (void)switchToTabIndex:(NSInteger)idx {
    DitTab *cur = [self activeTab];
    if (cur) cur.savedScrollLine = self.scrollLine;
    dit_f106(self.tabMgr, (int32_t)idx);
    DitTab *nxt = [self activeTab];
    self.scrollLine = nxt ? nxt.savedScrollLine : 0;
    [self.extraCursors removeAllObjects];
    self.peekVisible = NO;
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (BOOL)deleteSelectionInTab:(DitTab *)tab {
    if (!tab || !dit_f33(tab.sel)) return NO;
    int32_t s = dit_f34(tab.sel), e = dit_f35(tab.sel);
    if (e <= s) { dit_f32(tab.sel); return NO; }
    dit_f26(tab.buf, e);
    for (int32_t i = s; i < e; i++) dit_f87(tab.ed, 2, 0);
    dit_f32(tab.sel);
    return YES;
}

- (void)replaceBufferText:(DitTab *)tab withText:(NSString *)text {
    int32_t len = dit_f14(tab.buf);
    dit_f26(tab.buf, len);
    for (int32_t i = 0; i < len; i++) dit_f87(tab.ed, 2, 0);
    NSData *utf8 = [text dataUsingEncoding:NSUTF8StringEncoding];
    const uint8_t *bytes = utf8.bytes;
    int32_t cap = dit_f14(tab.buf) + 1;
    (void)cap;
    for (NSUInteger i = 0; i < utf8.length && i < 120000; i++) {
        dit_f15(tab.buf, (int32_t)bytes[i]);
    }
    dit_f26(tab.buf, 0);
    dit_f32(tab.sel);
}

- (instancetype)initWithFrame:(NSRect)frame {
    self = [super initWithFrame:frame];
    if (self) {
        _tabs = [NSMutableArray array];
        _explorerFiles = [NSMutableArray array];
        _wsQuery = [NSMutableString string];
        _wsResults = [NSMutableArray array];
        _gitBranch = @"main";
        _gitChanges = [NSMutableArray array];
        _findQuery = [NSMutableString string];
        _replaceQuery = [NSMutableString string];
        _findMatches = [NSMutableArray array];
        _quickOpenQuery = [NSMutableString string];
        _quickOpenItems = [NSMutableArray array];
        _gotoLineQuery = [NSMutableString string];
        _extraCursors = [NSMutableArray array];
        _plugins = [NSMutableArray array];
        _editorFontSize = 13.0;
        _tabSize = 2;
        _showMinimap = YES;
        _autoPair = YES;
        _autoIndent = YES;
        _zenMode = NO;
        _profileName = @"default";
        _workspaceTrusted = YES;
        _historyEntries = [NSMutableArray array];
        _lastTestStatus = @"";
        _stickyScrollTargetLine = -1;
        _renderWhitespace = NO;
        _wordWrap = NO;
        _peekVisible = NO;
        _peekTitle = @"";
        _peekBody = @"";
        _diffColoredMode = NO;
        _mdPreviewOpen = NO;
        _screencastMode = NO;
        _lastKeyText = @"";
        _lastKeyTime = 0;
        _centeredLayout = NO;
        _findRegex = NO;
        _findRegexInvalid = NO;
        _acVisible = NO;
        _acItems = [NSMutableArray array];
        _acSel = 0;
        _acPrefix = [NSMutableString string];
        _hoverDocText = nil;
        _navHistory = [NSMutableArray array];
        _collapsedFolders = [NSMutableSet set];
        [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
        _termInput = [[NSTextField alloc] initWithFrame:NSZeroRect];
        _termInput.font = [NSFont fontWithName:@"Menlo" size:11.5] ?: [NSFont monospacedSystemFontOfSize:11.5 weight:NSFontWeightRegular];
        _termInput.backgroundColor = colorFromRGB(0x18181A);
        _termInput.textColor = [NSColor whiteColor];
        _termInput.bordered = YES;
        _termInput.placeholderString = @"Type command and press Enter (e.g. git status, ls, ./diteditor test)...";
        _termInput.target = self;
        _termInput.action = @selector(submitTerminalInput:);
        [self addSubview:_termInput];

        _tabMgr = dit_f100(24);
        _palette = dit_f140(6);
        _layoutGeo = dit_f110((int32_t)frame.size.width, (int32_t)frame.size.height, (int32_t)kSidebarW);
        _splitEnabled = NO;
        _sidebarMode = 0;
        _scrollLine = 0;
        _cursorVisible = YES;
        _panelOpen = YES;
        _panelTab = 0;
        _terminalOutput = @"DitEditor v0.4.0 (pure Dit ARM64 C-ABI engine)\nShortcuts: Cmd+P Quick Open | Cmd+F/H Find+Replace | Cmd+Shift+F Search | Cmd+\\ Split | Ctrl+G Go to Line | Cmd+R Run Check\n";

        _dbgState = dit_f155(64);
        _debugBreakpoints = [NSMutableArray array];
        _tasksState = dit_f163();
        _kanbanState = dit_f187(32);
        _kanbanHitBoxes = [NSMutableArray array];
        _kanbanCards = [NSMutableArray array];
        NSArray<NSDictionary *> *seedCards = @[
            @{@"title": @"Wire launch.json", @"col": @0},
            @{@"title": @"3-Way Merge diff", @"col": @1},
            @{@"title": @"Pure-Dit AI engine", @"col": @2},
            @{@"title": @"CI matrix 3 OS", @"col": @2}
        ];
        for (NSDictionary *sc in seedCards) {
            int32_t col = [sc[@"col"] intValue];
            int32_t cid = dit_f188(_kanbanState, col);
            [_kanbanCards addObject:[@{@"id": @(cid), @"title": sc[@"title"], @"col": @(col)} mutableCopy]];
        }
        _mergeResolved = 0;
        _aiState = dit_f178();
        _aiMode = 0;
        _aiTurns = 0;
        _aiGhostActive = NO;
        _aiGhostText = @"";
        _aiLog = @"Ready. Pick Ask / Edit / Agent or click Suggest to preview inline ghost text.";
        _remoteState = dit_f183();
        _remoteMode = 0;
        _tasksConfig = [NSMutableArray array];
        _launchConfigs = [NSMutableArray array];

        _workspaceDir = [[NSFileManager defaultManager] currentDirectoryPath];
        if (![[NSFileManager defaultManager] fileExistsAtPath:[_workspaceDir stringByAppendingPathComponent:@"src"]]) {
            NSString *bp = [[[[[NSBundle mainBundle] bundlePath] stringByDeletingLastPathComponent] stringByDeletingLastPathComponent] stringByStandardizingPath];
            if ([[NSFileManager defaultManager] fileExistsAtPath:[bp stringByAppendingPathComponent:@"src"]]) _workspaceDir = bp;
        }
        [self scanWorkspaceFiles];
        [self loadSettings];
        [self loadKanban];
        [self loadTasksConfig];
        [self loadLaunchConfig];
        [self scanPlugins];
        [self refreshGitStatus];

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
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray<NSString *> *dirs = @[@"src", @"examples", @"tests", @"desktop"];
    for (NSString *sub in dirs) {
        NSString *full = [self.workspaceDir stringByAppendingPathComponent:sub];
        NSArray<NSString *> *items = [[fm contentsOfDirectoryAtPath:full error:nil] sortedArrayUsingSelector:@selector(compare:)];
        for (NSString *name in items) {
            if ([name hasSuffix:@".dt"] || [name hasSuffix:@".m"] || [name hasSuffix:@".md"]) {
                [self.explorerFiles addObject:[sub stringByAppendingPathComponent:name]];
            }
        }
    }
    if (self.explorerFiles.count == 0) {
        NSArray<NSString *> *top = [[fm contentsOfDirectoryAtPath:self.workspaceDir error:nil] sortedArrayUsingSelector:@selector(compare:)];
        for (NSString *name in top) {
            if (![name hasPrefix:@"."]) [self.explorerFiles addObject:name];
        }
    }
}

- (void)refreshGitStatus {
    NSString *br = [runShell(@"git rev-parse --abbrev-ref HEAD 2>/dev/null", self.workspaceDir) stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    self.gitBranch = br.length > 0 ? br : @"git";
    [self.gitChanges removeAllObjects];
    NSString *st = runShell(@"git status --short 2>/dev/null", self.workspaceDir);
    for (NSString *line in [st componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
        if (line.length > 2) [self.gitChanges addObject:line];
    }
}

- (void)updateWindowTitle {
    DitTab *tab = [self activeTab];
    if (!tab) { [[self window] setTitle:@"DitEditor"]; return; }
    NSString *dirty = dit_f81(tab.ed) ? @"● " : @"";
    [[self window] setTitle:[NSString stringWithFormat:@"%@%@ — DitEditor", dirty, tab.title ?: @"untitled.dt"]];
}

- (void)loadSettings {
    NSString *cfgPath = [self.workspaceDir stringByAppendingPathComponent:@".diteditor.json"];
    NSData *data = [NSData dataWithContentsOfFile:cfgPath];
    if (!data) return;
    NSDictionary *json = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if (![json isKindOfClass:[NSDictionary class]]) return;
    if (json[@"fontSize"]) self.editorFontSize = [json[@"fontSize"] doubleValue];
    if (json[@"tabSize"]) self.tabSize = MAX(1, [json[@"tabSize"] integerValue]);
    if (json[@"minimap"]) self.showMinimap = [json[@"minimap"] boolValue];
    if (json[@"autoPair"]) self.autoPair = [json[@"autoPair"] boolValue];
    if (json[@"autoIndent"]) self.autoIndent = [json[@"autoIndent"] boolValue];
    if (json[@"profile"]) self.profileName = json[@"profile"];
}

- (NSString *)kanbanFilePath {
    return [self.workspaceDir stringByAppendingPathComponent:@".diteditor-kanban.json"];
}

- (void)loadKanban {
    NSData *data = [NSData dataWithContentsOfFile:[self kanbanFilePath]];
    if (!data) return;
    NSArray *arr = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if (![arr isKindOfClass:[NSArray class]] || arr.count == 0) return;
    self.kanbanState = dit_f187(64);
    [self.kanbanCards removeAllObjects];
    for (NSDictionary *item in arr) {
        if (![item isKindOfClass:[NSDictionary class]]) continue;
        NSString *title = [item[@"title"] isKindOfClass:[NSString class]] ? item[@"title"] : @"Task";
        int32_t col = [item[@"col"] intValue];
        int32_t cid = dit_f188(self.kanbanState, col);
        if (cid >= 0) [self.kanbanCards addObject:[@{@"id": @(cid), @"title": title, @"col": @(col)} mutableCopy]];
    }
}

- (void)saveKanban {
    NSMutableArray *out = [NSMutableArray array];
    for (NSDictionary *cd in self.kanbanCards) {
        [out addObject:@{@"title": cd[@"title"] ?: @"Task", @"col": cd[@"col"] ?: @0}];
    }
    NSData *data = [NSJSONSerialization dataWithJSONObject:out options:NSJSONWritingPrettyPrinted error:nil];
    if (data) [data writeToFile:[self kanbanFilePath] atomically:YES];
}

- (void)promptAddKanbanCard {
    NSAlert *al = [[NSAlert alloc] init];
    al.messageText = @"New Kanban Card";
    al.informativeText = @"Enter a task title (saved to .diteditor-kanban.json):";
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 260, 24)];
    tf.stringValue = [NSString stringWithFormat:@"Task #%lu", (unsigned long)(self.kanbanCards.count + 1)];
    al.accessoryView = tf;
    [al addButtonWithTitle:@"Add"];
    [al addButtonWithTitle:@"Cancel"];
    if ([al runModal] == NSAlertFirstButtonReturn) {
        NSString *title = [tf.stringValue stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
        if (title.length > 0) {
            int32_t cid = dit_f188(self.kanbanState, 0);
            if (cid >= 0) {
                [self.kanbanCards addObject:[@{@"id": @(cid), @"title": title, @"col": @0} mutableCopy]];
                [self saveKanban];
            }
        }
    }
}

- (void)promptEditKanbanCard:(NSInteger)idx {
    if (idx < 0 || idx >= (NSInteger)self.kanbanCards.count) return;
    NSAlert *al = [[NSAlert alloc] init];
    al.messageText = @"Edit Kanban Card";
    al.informativeText = @"Rename or delete this card:";
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 260, 24)];
    tf.stringValue = self.kanbanCards[idx][@"title"] ?: @"";
    al.accessoryView = tf;
    [al addButtonWithTitle:@"Save"];
    [al addButtonWithTitle:@"Delete"];
    [al addButtonWithTitle:@"Cancel"];
    NSModalResponse r = [al runModal];
    if (r == NSAlertFirstButtonReturn) {
        NSString *nt = [tf.stringValue stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
        if (nt.length > 0) {
            self.kanbanCards[idx][@"title"] = nt;
            [self saveKanban];
        }
    } else if (r == NSAlertSecondButtonReturn) {
        [self.kanbanCards removeObjectAtIndex:idx];
        [self saveKanban];
    }
}

- (NSData *)readWorkspaceConfigNamed:(NSString *)filename {
    NSString *p1 = [[self.workspaceDir stringByAppendingPathComponent:@".diteditor"] stringByAppendingPathComponent:filename];
    NSData *d = [NSData dataWithContentsOfFile:p1];
    if (d) return d;
    NSString *p2 = [[self.workspaceDir stringByAppendingPathComponent:@".vscode"] stringByAppendingPathComponent:filename];
    return [NSData dataWithContentsOfFile:p2];
}

- (void)loadTasksConfig {
    [self.tasksConfig removeAllObjects];
    NSData *data = [self readWorkspaceConfigNamed:@"tasks.json"];
    if (!data) return;
    NSDictionary *json = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if (![json isKindOfClass:[NSDictionary class]]) return;
    NSArray *tasks = json[@"tasks"];
    if (![tasks isKindOfClass:[NSArray class]]) return;
    for (NSDictionary *t in tasks) {
        if ([t isKindOfClass:[NSDictionary class]] && t[@"label"]) {
            [self.tasksConfig addObject:t];
        }
    }
}

- (void)loadLaunchConfig {
    [self.launchConfigs removeAllObjects];
    NSData *data = [self readWorkspaceConfigNamed:@"launch.json"];
    if (!data) return;
    NSDictionary *json = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if (![json isKindOfClass:[NSDictionary class]]) return;
    NSArray *cfgs = json[@"configurations"];
    if (![cfgs isKindOfClass:[NSArray class]]) return;
    for (NSDictionary *c in cfgs) {
        if ([c isKindOfClass:[NSDictionary class]] && c[@"name"]) {
            [self.launchConfigs addObject:c];
        }
    }
}

- (void)scanPlugins {
    [self.plugins removeAllObjects];
    NSString *pdir = [self.workspaceDir stringByAppendingPathComponent:@"plugins"];
    NSArray<NSString *> *items = [[[NSFileManager defaultManager] contentsOfDirectoryAtPath:pdir error:nil] sortedArrayUsingSelector:@selector(compare:)];
    for (NSString *name in items) {
        if ([name hasSuffix:@".dylib"] || [name hasSuffix:@".so"]) {
            [self.plugins addObject:name];
        }
    }
}

- (void)runPluginNamed:(NSString *)name {
    if (!self.workspaceTrusted) {
        self.panelOpen = YES; self.panelTab = 2;
        self.terminalOutput = @"Blocked: Workspace is in Restricted Mode. Click 'Restricted' in status bar to trust.\n";
        [self setNeedsDisplay:YES]; return;
    }
    NSString *full = [[self.workspaceDir stringByAppendingPathComponent:@"plugins"] stringByAppendingPathComponent:name];
    void *h = dlopen(full.UTF8String, RTLD_NOW);
    if (!h) {
        self.panelOpen = YES; self.panelTab = 2;
        self.terminalOutput = [NSString stringWithFormat:@"Plugin load failed: %s\n", dlerror()];
        [self setNeedsDisplay:YES]; return;
    }
    typedef int32_t (*dit_plugin_fn)(int32_t);
    dit_plugin_fn fn = (dit_plugin_fn)dlsym(h, "dit_f0");
    if (fn) {
        int32_t res = fn(21);
        self.panelOpen = YES; self.panelTab = 2;
        self.terminalOutput = [NSString stringWithFormat:@"Plugin '%@' executed via dlopen!\ndit_f0(21) = %d\n", name, res];
    } else {
        self.panelOpen = YES; self.panelTab = 2;
        self.terminalOutput = [NSString stringWithFormat:@"Plugin '%@' loaded (no dit_f0 symbol).\n", name];
    }
    dlclose(h);
    [self setNeedsDisplay:YES];
}

- (void)refreshGitDiffForTab:(DitTab *)tab {
    [tab.gitAddedLines removeAllObjects];
    [tab.gitModLines removeAllObjects];
    if (!tab || !tab.path) return;
    NSString *rel = [tab.path hasPrefix:self.workspaceDir] ? [tab.path substringFromIndex:self.workspaceDir.length + 1] : tab.path;
    NSString *out = runShell([NSString stringWithFormat:@"git diff -U0 -- \"%@\" 2>/dev/null", rel], self.workspaceDir);
    for (NSString *line in [out componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
        if (![line hasPrefix:@"@@"]) continue;
        NSRange plus = [line rangeOfString:@"+"];
        if (plus.location == NSNotFound) continue;
        NSString *rest = [line substringFromIndex:plus.location + 1];
        NSRange sp = [rest rangeOfString:@" "];
        if (sp.location != NSNotFound) rest = [rest substringToIndex:sp.location];
        NSArray<NSString *> *parts = [rest componentsSeparatedByString:@","];
        NSInteger start = parts[0].integerValue;
        NSInteger count = parts.count > 1 ? parts[1].integerValue : 1;
        BOOL isMod = [line containsString:@"-"] && ![line containsString:@",0 +"];
        for (NSInteger i = 0; i < count; i++) {
            NSNumber *ln = @(start + i - 1);
            if (isMod) [tab.gitModLines addObject:ln];
            else [tab.gitAddedLines addObject:ln];
        }
    }
}

- (void)addNextMultiCursor {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t pos = dit_f12(tab.buf);
    int32_t len = dit_f14(tab.buf);
    if (len == 0) return;
    int32_t s = pos, e = pos;
    while (s > 0 && isalnum(dit_f19(tab.buf, s - 1))) s--;
    while (e < len && isalnum(dit_f19(tab.buf, e))) e++;
    if (e <= s) return;
    NSString *all = [self bufferText:tab.buf];
    NSString *word = [all substringWithRange:NSMakeRange(s, e - s)];
    NSInteger searchFrom = e;
    if (self.extraCursors.count > 0) searchFrom = self.extraCursors.lastObject.integerValue + 1;
    if (searchFrom >= (NSInteger)all.length) return;
    NSRange found = [all rangeOfString:word options:0 range:NSMakeRange(searchFrom, all.length - searchFrom)];
    if (found.location != NSNotFound) {
        [self.extraCursors addObject:@(found.location + word.length)];
        self.terminalOutput = [NSString stringWithFormat:@"Multi-cursor: %lu active cursors for '%@'\n", (unsigned long)(self.extraCursors.count + 1), word];
        [self setNeedsDisplay:YES];
    }
}

- (void)createScratchTabWithTitle:(NSString *)title text:(NSString *)text {
    DitTab *tab = [DitTab new];
    NSData *utf8 = [text dataUsingEncoding:NSUTF8StringEncoding];
    int32_t needed = (int32_t)MAX((NSUInteger)16384, utf8.length + 8192);
    if (needed > 131072) needed = 131072;
    tab.buf = dit_f10(needed);
    tab.hist = dit_f40(256);
    tab.sel = dit_f30();
    tab.vp = dit_f37(30, 100);
    tab.ed = dit_f80(tab.buf, tab.hist, tab.sel, tab.vp);
    tab.fold = dit_f190(2048);
    tab.gitAddedLines = [NSMutableSet set];
    tab.gitModLines = [NSMutableSet set];
    tab.title = title;
    tab.path = nil;
    const uint8_t *bytes = utf8.bytes;
    for (NSUInteger i = 0; i < utf8.length && i < (NSUInteger)(needed - 16); i++) dit_f15(tab.buf, (int32_t)bytes[i]);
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
    [self activeTab].path = path;
    [self refreshGitDiffForTab:[self activeTab]];
    [self updateWindowTitle];
}

- (void)openFolderDialog {
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.canChooseFiles = NO;
    panel.canChooseDirectories = YES;
    if ([panel runModal] == NSModalResponseOK && panel.URL.path) {
        self.workspaceDir = panel.URL.path;
        [self scanWorkspaceFiles];
        [self loadSettings];
        [self scanPlugins];
        [self refreshGitStatus];
        [self setNeedsDisplay:YES];
    }
}

- (void)createNewFilePrompt {
    NSAlert *a = [NSAlert new];
    a.messageText = @"New File";
    a.informativeText = @"Relative path inside workspace (e.g. src/hello.dt):";
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 260, 24)];
    tf.stringValue = @"src/new_file.dt";
    a.accessoryView = tf;
    [a addButtonWithTitle:@"Create"];
    [a addButtonWithTitle:@"Cancel"];
    if ([a runModal] == NSAlertFirstButtonReturn && tf.stringValue.length > 0) {
        NSString *full = [self.workspaceDir stringByAppendingPathComponent:tf.stringValue];
        [[NSFileManager defaultManager] createDirectoryAtPath:[full stringByDeletingLastPathComponent] withIntermediateDirectories:YES attributes:nil error:nil];
        [@";; Created by DitEditor\n" writeToFile:full atomically:YES encoding:NSUTF8StringEncoding error:nil];
        [self scanWorkspaceFiles];
        [self loadSettings];
        [self scanPlugins];
        [self refreshGitStatus];
        [self openFilePath:full];
    }
}

- (void)renameActiveFilePrompt {
    DitTab *tab = [self activeTab];
    if (!tab || !tab.path) return;
    NSAlert *a = [NSAlert new];
    a.messageText = @"Rename File";
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 260, 24)];
    tf.stringValue = tab.title;
    a.accessoryView = tf;
    [a addButtonWithTitle:@"Rename"];
    [a addButtonWithTitle:@"Cancel"];
    if ([a runModal] == NSAlertFirstButtonReturn && tf.stringValue.length > 0) {
        NSString *newPath = [[tab.path stringByDeletingLastPathComponent] stringByAppendingPathComponent:tf.stringValue];
        if ([[NSFileManager defaultManager] moveItemAtPath:tab.path toPath:newPath error:nil]) {
            tab.path = newPath;
            tab.title = tf.stringValue;
            [self scanWorkspaceFiles];
            [self refreshGitStatus];
            [self updateWindowTitle];
            [self setNeedsDisplay:YES];
        }
    }
}

- (void)deleteActiveFilePrompt {
    DitTab *tab = [self activeTab];
    if (!tab || !tab.path) return;
    NSAlert *a = [NSAlert new];
    a.messageText = [NSString stringWithFormat:@"Delete %@?", tab.title];
    a.informativeText = @"This will remove the file from disk.";
    [a addButtonWithTitle:@"Delete"];
    [a addButtonWithTitle:@"Cancel"];
    if ([a runModal] == NSAlertFirstButtonReturn) {
        [[NSFileManager defaultManager] removeItemAtPath:tab.path error:nil];
        [self scanWorkspaceFiles];
        [self loadSettings];
        [self scanPlugins];
        [self refreshGitStatus];
        [self closeActiveTab];
    }
}

- (void)saveLocalHistorySnapshot:(DitTab *)tab content:(NSString *)text {
    if (!tab || !tab.title) return;
    NSString *hdir = [self.workspaceDir stringByAppendingPathComponent:@".diteditor-history"];
    [[NSFileManager defaultManager] createDirectoryAtPath:hdir withIntermediateDirectories:YES attributes:nil error:nil];
    NSDateFormatter *df = [NSDateFormatter new];
    df.dateFormat = @"HHmmss";
    NSString *snapName = [NSString stringWithFormat:@"%@_%@.bak", tab.title, [df stringFromDate:[NSDate date]]];
    NSString *snapPath = [hdir stringByAppendingPathComponent:snapName];
    [text writeToFile:snapPath atomically:YES encoding:NSUTF8StringEncoding error:nil];
    [self.historyEntries insertObject:snapName atIndex:0];
    if (self.historyEntries.count > 12) [self.historyEntries removeLastObject];
}

- (void)runDitTests {
    self.panelOpen = YES;
    self.panelTab = 2;
    NSString *ditBin = @"/Users/akivaron/.gemini/antigravity-cli/brain/009b5024-7a21-4ca1-b586-7f5468c2a2b3/scratch/Dit/dit";
    NSString *cmd = [NSString stringWithFormat:@"if command -v dit >/dev/null 2>&1; then dit run tests/core_test.dt; elif [ -x ../Dit/dit ]; then ../Dit/dit run tests/core_test.dt; else \"%@\" run tests/core_test.dt; fi", ditBin];
    NSString *out = runShell(cmd, self.workspaceDir);
    self.lastTestStatus = [out containsString:@"ok: 114/114"] ? @"PASS 114/114" : ([out containsString:@"FAIL"] ? @"FAIL" : @"DONE");
    self.terminalOutput = [NSString stringWithFormat:@"$ dit run tests/core_test.dt\n%@", out];
    [self setNeedsDisplay:YES];
}

- (BOOL)tryExpandSnippet:(DitTab *)tab {
    int32_t pos = dit_f12(tab.buf);
    int32_t s = pos;
    while (s > 0 && isalpha(dit_f19(tab.buf, s - 1))) s--;
    if (s == pos) return NO;
    NSString *all = [self bufferText:tab.buf];
    if (pos > (int32_t)all.length) return NO;
    NSString *tok = [all substringWithRange:NSMakeRange(s, pos - s)];
    NSDictionary<NSString *, NSString *> *snips = @{
        @"fn": @"f10 i>i + 0 #1",
        @"wh": @"S L0 #0 S W < 0 #10 L0 + 0 #1",
        @"if": @"~ = 0 #0 #1 #0",
        @"main": @"f0 >v@i P\"Hello, Dit!\\n\""
    };
    NSString *exp = snips[tok];
    if (!exp) {
        // Fallback: Emmet abbreviation expansion (src/emmet.dt: f150..f154)
        int32_t es = pos;
        while (es > 0 && dit_f150(dit_f19(tab.buf, es - 1))) es--;
        if (es >= pos) return NO;
        NSString *abbr = [all substringWithRange:NSMakeRange(es, pos - es)];
        if ([abbr rangeOfCharacterFromSet:[NSCharacterSet characterSetWithCharactersInString:@".#*"]].location == NSNotFound) return NO;
        NSString *tag = @"div", *cls = nil, *eid = nil;
        int32_t rep = 1;
        NSRange starR = [abbr rangeOfString:@"*"];
        NSString *base = abbr;
        if (starR.location != NSNotFound) {
            base = [abbr substringToIndex:starR.location];
            rep = dit_f154([[abbr substringFromIndex:starR.location + 1] intValue]);
        }
        NSRange hashR = [base rangeOfString:@"#"];
        if (hashR.location != NSNotFound) {
            eid = [base substringFromIndex:hashR.location + 1];
            base = [base substringToIndex:hashR.location];
        }
        NSRange dotR = [base rangeOfString:@"."];
        if (dotR.location != NSNotFound) {
            cls = [base substringFromIndex:dotR.location + 1];
            base = [base substringToIndex:dotR.location];
        }
        if (base.length > 0) tag = base;
        NSMutableString *attrs = [NSMutableString string];
        if (eid.length > 0) [attrs appendFormat:@" id=\"%@\"", eid];
        if (cls.length > 0) [attrs appendFormat:@" class=\"%@\"", cls];
        NSMutableString *out = [NSMutableString string];
        for (int32_t r = 0; r < rep; r++) {
            if (r > 0) [out appendString:@"\n"];
            [out appendFormat:@"<%@%@></%@>", tag, attrs, tag];
        }
        tok = abbr;
        exp = out;
    }
    for (int32_t i = 0; i < (int32_t)tok.length; i++) dit_f87(tab.ed, 2, 0);
    NSData *utf8 = [exp dataUsingEncoding:NSUTF8StringEncoding];
    const uint8_t *bytes = utf8.bytes;
    for (NSUInteger i = 0; i < utf8.length; i++) dit_f87(tab.ed, 1, (int32_t)bytes[i]);
    self.terminalOutput = [NSString stringWithFormat:@"Expanded '%@'!\n", tok];
    return YES;
}

- (NSArray<NSDictionary *> *)extractOutlineForTab:(DitTab *)tab {
    NSMutableArray<NSDictionary *> *items = [NSMutableArray array];
    if (!tab) return items;
    int32_t total = dit_f20(tab.buf);
    for (int32_t li = 0; li < total && items.count < 14; li++) {
        int32_t ls = dit_f21(tab.buf, li), le = dit_f22(tab.buf, li);
        if (le > ls && dit_f19(tab.buf, ls) == 'f' && isdigit(dit_f19(tab.buf, ls + 1))) {
            NSMutableString *sig = [NSMutableString string];
            for (int32_t p = ls; p < le && sig.length < 18 && dit_f19(tab.buf, p) != ' '; p++) {
                [sig appendFormat:@"%c", (char)dit_f19(tab.buf, p)];
            }
            [items addObject:@{@"name": sig, @"line": @(li + 1)}];
        }
    }
    return items;
}

- (void)pushNavHistory {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    [self.navHistory addObject:@{@"path": tab.path ?: @"", @"line": @(dit_f24(tab.buf) + 1)}];
    if (self.navHistory.count > 30) [self.navHistory removeObjectAtIndex:0];
}

- (void)goBackNavHistory {
    if (self.navHistory.count == 0) return;
    NSDictionary *entry = self.navHistory.lastObject;
    [self.navHistory removeLastObject];
    NSString *p = entry[@"path"];
    if (p.length > 0) [self openFilePath:p];
    [self jumpToLine:[entry[@"line"] integerValue]];
}

- (NSString *)wordAtPos:(int32_t)pos inTab:(DitTab *)tab startOut:(int32_t *)sOut endOut:(int32_t *)eOut {
    int32_t len = dit_f14(tab.buf);
    int32_t s = MAX(0, MIN(pos, len)), e = s;
    while (s > 0 && (isalnum(dit_f19(tab.buf, s - 1)) || dit_f19(tab.buf, s - 1) == '_' || dit_f19(tab.buf, s - 1) == '@')) s--;
    while (e < len && (isalnum(dit_f19(tab.buf, e)) || dit_f19(tab.buf, e) == '_' || dit_f19(tab.buf, e) == '@')) e++;
    if (sOut) *sOut = s;
    if (eOut) *eOut = e;
    if (e <= s) return @"";
    NSMutableString *out = [NSMutableString string];
    for (int32_t i = s; i < e; i++) [out appendFormat:@"%c", (char)dit_f19(tab.buf, i)];
    return out;
}

- (NSString *)hoverDocForToken:(NSString *)tok inTab:(DitTab *)tab {
    if (tok.length == 0 || !tab) return nil;
    NSDictionary<NSString *, NSString *> *docs = @{
        @"S": @"Seq: S <e1> <e2>  — evaluates e1 then e2",
        @"L": @"Let: L <slot> <val> — assigns local slot 0..7",
        @"W": @"While: W <cond> <body> — loop while cond != 0",
        @"H": @"Heap: H <count> — allocate <count> i32 arena slots",
        @"P": @"Print: P\"str\" — print string literal (@i)",
        @"p": @"Println: p <expr> — print signed i32 + newline (@i)",
        @"q": @"Read byte: q — read 1 byte from stdin (-1 on EOF) (@i)",
        @"w": @"Write byte: w <expr> — write 1 byte to stdout (@i)",
        @"u": @"Import: u <path.dt> — recursive deduplicated import",
        @"@i": @"Effect @i — stdio / stdin / stdout",
        @"@f": @"Effect @f — filesystem read/write",
        @"@t": @"Effect @t — system clock",
        @"@n": @"Effect @n — TCP / HTTP networking"
    };
    if (docs[tok]) return docs[tok];
    if ([tok hasPrefix:@"c"] && tok.length > 1) {
        NSString *fn = [@"f" stringByAppendingString:[tok substringFromIndex:1]];
        NSString *all = [self bufferText:tab.buf];
        for (NSString *ln in [all componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
            if ([ln hasPrefix:[fn stringByAppendingString:@" "]]) {
                return [NSString stringWithFormat:@"%@\n(F12: Go to Definition | Opt+F12: Peek | Shift+F12: Refs)", ln.length > 72 ? [ln substringToIndex:72] : ln];
            }
        }
    }
    return nil;
}

- (void)triggerAutocomplete {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t s = 0, e = 0;
    NSString *prefix = [self wordAtPos:dit_f12(tab.buf) inTab:tab startOut:&s endOut:&e];
    [self.acPrefix setString:prefix];
    [self.acItems removeAllObjects];
    self.acSel = 0;

    NSArray<NSDictionary *> *builtins = @[
        @{@"label": @"fn", @"insert": @"f10 i>i + 0 #1", @"detail": @"snippet: pure function"},
        @{@"label": @"main", @"insert": @"f0 >v@i P\"Hello, Dit!\\n\"", @"detail": @"snippet: entrypoint"},
        @{@"label": @"wh", @"insert": @"S L0 #0 S W < 0 #10 L0 + 0 #1", @"detail": @"snippet: while loop"},
        @{@"label": @"if", @"insert": @"~ = 0 #0 #1 #0", @"detail": @"snippet: conditional"},
        @{@"label": @"S", @"insert": @"S ", @"detail": @"opcode: sequence"},
        @{@"label": @"L", @"insert": @"L0 ", @"detail": @"opcode: let local slot"},
        @{@"label": @"W", @"insert": @"W < 0 #10 ", @"detail": @"opcode: while loop"},
        @{@"label": @"H", @"insert": @"H#16", @"detail": @"opcode: heap alloc"}
    ];
    for (NSDictionary *b in builtins) {
        if (prefix.length == 0 || [[b[@"label"] lowercaseString] hasPrefix:[prefix lowercaseString]]) {
            [self.acItems addObject:b];
        }
    }
    for (NSDictionary *sym in [self extractOutlineForTab:tab]) {
        NSString *callName = [@"c" stringByAppendingString:[sym[@"name"] substringFromIndex:1]];
        if (prefix.length == 0 || [callName hasPrefix:prefix]) {
            [self.acItems addObject:@{@"label": callName, @"insert": [callName stringByAppendingString:@" "], @"detail": [NSString stringWithFormat:@"fn line %@", sym[@"line"]]}];
        }
    }
    self.acVisible = self.acItems.count > 0;
    [self setNeedsDisplay:YES];
}

- (void)acceptAutocomplete {
    DitTab *tab = [self activeTab];
    if (!tab || !self.acVisible || self.acSel >= (NSInteger)self.acItems.count) return;
    NSDictionary *item = self.acItems[self.acSel];
    for (NSUInteger i = 0; i < self.acPrefix.length; i++) dit_f87(tab.ed, 2, 0);
    NSData *utf8 = [item[@"insert"] dataUsingEncoding:NSUTF8StringEncoding];
    const uint8_t *bytes = utf8.bytes;
    for (NSUInteger i = 0; i < utf8.length; i++) dit_f87(tab.ed, 1, (int32_t)bytes[i]);
    self.acVisible = NO;
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender {
    return NSDragOperationCopy;
}

- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender {
    NSPasteboard *pb = [sender draggingPasteboard];
    NSArray<NSURL *> *urls = [pb readObjectsForClasses:@[[NSURL class]] options:@{NSPasteboardURLReadingFileURLsOnlyKey: @YES}];
    for (NSURL *u in urls) {
        if (u.path) [self openFilePath:u.path];
    }
    return urls.count > 0;
}

- (void)submitTerminalInput:(NSTextField *)sender {
    NSString *cmd = [sender.stringValue stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if (cmd.length == 0) return;
    sender.stringValue = @"";
    [[self window] makeFirstResponder:self];
    if (!self.workspaceTrusted) {
        self.terminalOutput = @"Blocked: Workspace is in Restricted Mode. Click 'Restricted' in status bar to trust.\n";
        [self setNeedsDisplay:YES]; return;
    }
    self.terminalOutput = [NSString stringWithFormat:@"$ %@\n%@", cmd, runShell(cmd, self.workspaceDir)];
    [self refreshGitStatus];
    [self setNeedsDisplay:YES];
}

- (void)goToDefinitionUnderCursor {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSString *tok = [self wordAtPos:dit_f12(tab.buf) inTab:tab startOut:nil endOut:nil];
    if (tok.length == 0) return;
    NSString *needle = ([tok hasPrefix:@"c"] && tok.length > 1) ? [@"f" stringByAppendingString:[tok substringFromIndex:1]] : tok;
    NSString *all = [self bufferText:tab.buf];
    NSArray<NSString *> *lines = [all componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]];
    for (NSUInteger i = 0; i < lines.count; i++) {
        if ([lines[i] hasPrefix:[needle stringByAppendingString:@" "]]) {
            [self pushNavHistory];
            [self jumpToLine:(NSInteger)(i + 1)];
            return;
        }
    }
    // Cross-file workspace search for definition
    for (NSString *rel in self.explorerFiles) {
        NSString *full = [self.workspaceDir stringByAppendingPathComponent:rel];
        NSString *content = [NSString stringWithContentsOfFile:full encoding:NSUTF8StringEncoding error:nil];
        if (!content) continue;
        NSArray<NSString *> *flines = [content componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]];
        for (NSUInteger i = 0; i < flines.count; i++) {
            if ([flines[i] hasPrefix:[needle stringByAppendingString:@" "]]) {
                [self pushNavHistory];
                [self openFilePath:full];
                [self jumpToLine:(NSInteger)(i + 1)];
                return;
            }
        }
    }
}

- (void)findAllReferencesUnderCursor {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSString *tok = [self wordAtPos:dit_f12(tab.buf) inTab:tab startOut:nil endOut:nil];
    if (tok.length == 0) return;
    self.sidebarMode = 1;
    [self.wsQuery setString:tok];
    [self recomputeWorkspaceSearch];
    if (!dit_f83(tab.ed)) dit_f87(tab.ed, 9, 0);
    [self setNeedsDisplay:YES];
}

- (void)toggleLineComment {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSString *prefix = ([tab.title hasSuffix:@".m"] || [tab.title hasSuffix:@".c"]) ? @"// " : ([tab.title hasSuffix:@".dt"] ? @";; " : @"# ");
    int32_t cl = dit_f24(tab.buf);
    int32_t ls = dit_f21(tab.buf, cl), le = dit_f22(tab.buf, cl);
    NSMutableString *lineStr = [NSMutableString string];
    for (int32_t i = ls; i < le; i++) [lineStr appendFormat:@"%c", (char)dit_f19(tab.buf, i)];
    NSString *all = [self bufferText:tab.buf];
    NSString *newLine = [lineStr hasPrefix:prefix] ? [lineStr substringFromIndex:prefix.length] : [prefix stringByAppendingString:lineStr];
    if (ls >= 0 && le <= (int32_t)all.length) {
        NSString *updated = [all stringByReplacingCharactersInRange:NSMakeRange(ls, le - ls) withString:newLine];
        [self replaceBufferText:tab withText:updated];
        dit_f26(tab.buf, dit_f21(tab.buf, cl));
        [self updateWindowTitle];
        [self setNeedsDisplay:YES];
    }
}

- (void)moveCurrentLine:(int)delta {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSString *all = [self bufferText:tab.buf];
    NSMutableArray<NSString *> *lines = [[all componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]] mutableCopy];
    NSInteger cl = dit_f24(tab.buf);
    NSInteger target = cl + delta;
    if (target < 0 || target >= (NSInteger)lines.count) return;
    [lines exchangeObjectAtIndex:(NSUInteger)cl withObjectAtIndex:(NSUInteger)target];
    [self replaceBufferText:tab withText:[lines componentsJoinedByString:@"\n"]];
    [self jumpToLine:target + 1];
    [self updateWindowTitle];
}

- (void)duplicateCurrentLine {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSString *all = [self bufferText:tab.buf];
    NSMutableArray<NSString *> *lines = [[all componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]] mutableCopy];
    NSInteger cl = dit_f24(tab.buf);
    if (cl < 0 || cl >= (NSInteger)lines.count) return;
    [lines insertObject:lines[(NSUInteger)cl] atIndex:(NSUInteger)(cl + 1)];
    [self replaceBufferText:tab withText:[lines componentsJoinedByString:@"\n"]];
    [self jumpToLine:cl + 2];
    [self updateWindowTitle];
}

- (void)adjustZoom:(CGFloat)delta reset:(BOOL)reset {
    self.editorFontSize = reset ? 13.0 : MAX(9.0, MIN(24.0, self.editorFontSize + delta));
    [self setNeedsDisplay:YES];
}

- (void)showCallHierarchyUnderCursor {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSString *tok = [self wordAtPos:dit_f12(tab.buf) inTab:tab startOut:nil endOut:nil];
    if (tok.length == 0) return;
    NSString *fn = ([tok hasPrefix:@"c"] && tok.length > 1) ? [@"f" stringByAppendingString:[tok substringFromIndex:1]] : tok;
    NSString *callTok = ([fn hasPrefix:@"f"] && fn.length > 1) ? [@"c" stringByAppendingString:[fn substringFromIndex:1]] : tok;
    NSString *all = [self bufferText:tab.buf];
    NSMutableArray<NSString *> *outgoing = [NSMutableArray array];
    for (NSString *ln in [all componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
        if ([ln hasPrefix:[fn stringByAppendingString:@" "]]) {
            NSRegularExpression *rx = [NSRegularExpression regularExpressionWithPattern:@"\\bc[0-9]+\\b" options:0 error:nil];
            for (NSTextCheckingResult *m in [rx matchesInString:ln options:0 range:NSMakeRange(0, ln.length)]) {
                NSString *c = [ln substringWithRange:m.range];
                if (![outgoing containsObject:c]) [outgoing addObject:c];
            }
            break;
        }
    }
    NSMutableArray<NSString *> *incoming = [NSMutableArray array];
    for (NSString *rel in self.explorerFiles) {
        NSString *content = [NSString stringWithContentsOfFile:[self.workspaceDir stringByAppendingPathComponent:rel] encoding:NSUTF8StringEncoding error:nil];
        if (!content) continue;
        NSArray<NSString *> *lines = [content componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]];
        for (NSUInteger i = 0; i < lines.count; i++) {
            if ([lines[i] containsString:[callTok stringByAppendingString:@" "]]) {
                [incoming addObject:[NSString stringWithFormat:@"  ← %@:%lu", rel, (unsigned long)(i + 1)]];
                if (incoming.count >= 12) break;
            }
        }
    }
    self.panelOpen = YES; self.panelTab = 2; self.diffColoredMode = NO;
    self.terminalOutput = [NSString stringWithFormat:@"Call Hierarchy for %@:\n  Outgoing calls: %@\n  Incoming callers (%lu):\n%@\n",
                           fn,
                           outgoing.count > 0 ? [outgoing componentsJoinedByString:@", "] : @"(none)",
                           (unsigned long)incoming.count,
                           incoming.count > 0 ? [incoming componentsJoinedByString:@"\n"] : @"  (none)"];
    [self setNeedsDisplay:YES];
}

- (void)closeOtherTabs {
    DitTab *active = [self activeTab];
    if (!active) return;
    for (NSInteger i = (NSInteger)self.tabs.count - 1; i >= 0; i--) {
        DitTab *t = self.tabs[(NSUInteger)i];
        if (t != active && !t.pinned) {
            [self.tabs removeObjectAtIndex:(NSUInteger)i];
            dit_f108(self.tabMgr, (int32_t)i);
        }
    }
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (void)rightMouseDown:(NSEvent *)event {
    [[self window] makeFirstResponder:self];
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSMenu *m = [[NSMenu alloc] initWithTitle:@"Context"];
    if (p.y < kTabH) {
        [m addItemWithTitle:(tab.pinned ? @"Unpin Tab (Opt+P)" : @"Pin Tab (Opt+P)") action:@selector(ctxAction:) keyEquivalent:@""].tag = 10;
        [m addItemWithTitle:@"Close Tab (Cmd+W)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 11;
        [m addItemWithTitle:@"Close Other Tabs" action:@selector(ctxAction:) keyEquivalent:@""].tag = 12;
    } else {
        [m addItemWithTitle:@"Go to Definition (F12)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 1;
        [m addItemWithTitle:@"Peek Definition (Opt+F12)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 2;
        [m addItemWithTitle:@"Find All References (Shift+F12)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 3;
        [m addItemWithTitle:@"Call Hierarchy (Shift+Opt+H)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 4;
        [m addItem:[NSMenuItem separatorItem]];
        [m addItemWithTitle:@"Rename Symbol (F2)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 5;
        [m addItemWithTitle:@"Toggle Line Comment (Cmd+/)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 6;
        [m addItemWithTitle:@"Format Document (Shift+Opt+F)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 7;
        [m addItem:[NSMenuItem separatorItem]];
        [m addItemWithTitle:@"Select All (Cmd+A)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 8;
        [m addItemWithTitle:@"Git Diff (Opt+D)" action:@selector(ctxAction:) keyEquivalent:@""].tag = 9;
    }
    for (NSMenuItem *it in m.itemArray) if (it.action) it.target = self;
    [NSMenu popUpContextMenu:m withEvent:event forView:self];
}

- (void)ctxAction:(NSMenuItem *)sender {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    switch (sender.tag) {
        case 1: [self goToDefinitionUnderCursor]; break;
        case 2: [self peekDefinitionUnderCursor]; break;
        case 3: [self findAllReferencesUnderCursor]; break;
        case 4: [self showCallHierarchyUnderCursor]; break;
        case 5: [self renameSymbolUnderCursor]; break;
        case 6: [self toggleLineComment]; break;
        case 7: [self formatActiveDocument]; break;
        case 8: dit_f31(tab.sel, 0, dit_f14(tab.buf)); [self setNeedsDisplay:YES]; break;
        case 9: [self openColoredDiffForActiveFile]; break;
        case 10: tab.pinned = !tab.pinned; [self setNeedsDisplay:YES]; break;
        case 11: [self closeActiveTab]; break;
        case 12: [self closeOtherTabs]; break;
        default: break;
    }
}

- (void)runDitTask:(NSString *)subcmd label:(NSString *)label {
    if (!self.workspaceTrusted) {
        self.panelOpen = YES; self.panelTab = 2;
        self.terminalOutput = @"Blocked: Workspace is in Restricted Mode. Click 'Restricted' in status bar to trust.\n";
        [self setNeedsDisplay:YES]; return;
    }
    self.panelOpen = YES; self.panelTab = 2; self.diffColoredMode = NO;
    NSString *ditBin = @"/Users/akivaron/.gemini/antigravity-cli/brain/009b5024-7a21-4ca1-b586-7f5468c2a2b3/scratch/Dit/dit";
    NSString *cmd = [NSString stringWithFormat:@"DIT=\"%@\" ./diteditor %@ 2>&1", ditBin, subcmd];
    self.terminalOutput = [NSString stringWithFormat:@"$ %@\n%@", label, runShell(cmd, self.workspaceDir)];
    [self setNeedsDisplay:YES];
}

- (void)formatActiveDocument {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    NSString *text = [self bufferText:tab.buf];
    NSMutableArray<NSString *> *out = [NSMutableArray array];
    for (NSString *line in [text componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
        NSString *trimmed = [line stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        NSRange lead = [line rangeOfCharacterFromSet:[[NSCharacterSet whitespaceCharacterSet] invertedSet]];
        NSString *prefix = (lead.location == NSNotFound) ? @"" : [line substringToIndex:lead.location];
        prefix = [prefix stringByReplacingOccurrencesOfString:@"\t" withString:[@"  " substringToIndex:MIN((NSUInteger)2, (NSUInteger)self.tabSize)]];
        [out addObject:trimmed.length > 0 ? [prefix stringByAppendingString:trimmed] : @""];
    }
    NSString *formatted = [[out componentsJoinedByString:@"\n"] stringByAppendingString:@"\n"];
    [self replaceBufferText:tab withText:formatted];
    self.panelOpen = YES; self.panelTab = 2; self.diffColoredMode = NO;
    self.terminalOutput = [NSString stringWithFormat:@"Formatted %@ (%lu lines).\n", tab.title, (unsigned long)out.count];
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (void)renameSymbolUnderCursor {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t pos = dit_f12(tab.buf), len = dit_f14(tab.buf);
    int32_t s = pos, e = pos;
    while (s > 0 && (isalnum(dit_f19(tab.buf, s - 1)) || dit_f19(tab.buf, s - 1) == '_')) s--;
    while (e < len && (isalnum(dit_f19(tab.buf, e)) || dit_f19(tab.buf, e) == '_')) e++;
    if (e <= s) return;
    NSString *all = [self bufferText:tab.buf];
    if (e > (int32_t)all.length) return;
    NSString *sym = [all substringWithRange:NSMakeRange(s, e - s)];
    NSAlert *a = [NSAlert new];
    a.messageText = [NSString stringWithFormat:@"Rename Symbol '%@'", sym];
    a.informativeText = @"Uses exact word-boundary matching (\\b) so similar names like f10 stay untouched.";
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 260, 24)];
    tf.stringValue = sym;
    a.accessoryView = tf;
    [a addButtonWithTitle:@"Rename"];
    [a addButtonWithTitle:@"Cancel"];
    if ([a runModal] == NSAlertFirstButtonReturn && tf.stringValue.length > 0 && ![tf.stringValue isEqualToString:sym]) {
        NSString *pat = [NSString stringWithFormat:@"\\b%@\\b", [NSRegularExpression escapedPatternForString:sym]];
        NSRegularExpression *rx = [NSRegularExpression regularExpressionWithPattern:pat options:0 error:nil];
        NSUInteger count = [rx numberOfMatchesInString:all options:0 range:NSMakeRange(0, all.length)];
        NSString *updated = [rx stringByReplacingMatchesInString:all options:0 range:NSMakeRange(0, all.length) withTemplate:tf.stringValue];
        [self replaceBufferText:tab withText:updated];
        self.panelOpen = YES; self.panelTab = 2; self.diffColoredMode = NO;
        self.terminalOutput = [NSString stringWithFormat:@"Renamed %lu exact occurrence(s) of '%@' -> '%@' in %@.\n", (unsigned long)count, sym, tf.stringValue, tab.title];
        [self updateWindowTitle];
        [self setNeedsDisplay:YES];
    }
}

- (void)peekDefinitionUnderCursor {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t pos = dit_f12(tab.buf), len = dit_f14(tab.buf);
    int32_t s = pos, e = pos;
    while (s > 0 && isalnum(dit_f19(tab.buf, s - 1))) s--;
    while (e < len && isalnum(dit_f19(tab.buf, e))) e++;
    if (e <= s) return;
    NSString *all = [self bufferText:tab.buf];
    if (e > (int32_t)all.length) return;
    NSString *tok = [all substringWithRange:NSMakeRange(s, e - s)];
    NSString *needle = ([tok hasPrefix:@"c"] && tok.length > 1) ? [@"f" stringByAppendingString:[tok substringFromIndex:1]] : tok;
    NSArray<NSString *> *lines = [all componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]];
    for (NSUInteger i = 0; i < lines.count; i++) {
        NSString *ln = lines[i];
        if ([ln hasPrefix:[needle stringByAppendingString:@" "]]) {
            NSUInteger end = MIN(lines.count, i + 4);
            self.peekVisible = YES;
            self.peekTitle = [NSString stringWithFormat:@"Peek Definition: %@ (%@:%lu)", needle, tab.title, (unsigned long)(i + 1)];
            self.peekBody = [[lines subarrayWithRange:NSMakeRange(i, end - i)] componentsJoinedByString:@"\n"];
            [self setNeedsDisplay:YES];
            return;
        }
    }
    self.peekVisible = YES;
    self.peekTitle = [NSString stringWithFormat:@"Peek Definition: %@", needle];
    self.peekBody = @"(No local definition found in active tab)";
    [self setNeedsDisplay:YES];
}

- (void)openColorPickerForLine:(int32_t)li range:(NSRange)r prefix:(NSString *)prefix currentColor:(NSColor *)c {
    self.colorEditLine = li;
    self.colorEditRange = r;
    self.colorEditPrefix = prefix;
    NSColorPanel *cp = [NSColorPanel sharedColorPanel];
    cp.color = c;
    [cp setTarget:self];
    [cp setAction:@selector(colorPanelChanged:)];
    [cp makeKeyAndOrderFront:nil];
}

- (void)colorPanelChanged:(NSColorPanel *)sender {
    DitTab *tab = [self activeTab];
    if (!tab || self.colorEditLine < 0) return;
    NSColor *rgb = [sender.color colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
    if (!rgb) return;
    int r = (int)round(rgb.redComponent * 255.0);
    int g = (int)round(rgb.greenComponent * 255.0);
    int b = (int)round(rgb.blueComponent * 255.0);
    NSString *hex = [NSString stringWithFormat:@"%@%02X%02X%02X", self.colorEditPrefix ?: @"0x", r, g, b];
    int32_t ls = dit_f21(tab.buf, (int32_t)self.colorEditLine);
    int32_t start = ls + (int32_t)self.colorEditRange.location;
    int32_t len = (int32_t)self.colorEditRange.length;
    NSString *all = [self bufferText:tab.buf];
    if (start >= 0 && start + len <= (int32_t)all.length) {
        NSString *updated = [all stringByReplacingCharactersInRange:NSMakeRange(start, len) withString:hex];
        [self replaceBufferText:tab withText:updated];
        self.colorEditRange = NSMakeRange(self.colorEditRange.location, hex.length);
        [self updateWindowTitle];
        [self setNeedsDisplay:YES];
    }
}

- (void)openColoredDiffForActiveFile {
    DitTab *tab = [self activeTab];
    if (!tab || !tab.path) return;
    NSString *rel = [tab.path hasPrefix:self.workspaceDir] ? [tab.path substringFromIndex:self.workspaceDir.length + 1] : tab.path;
    NSString *out = runShell([NSString stringWithFormat:@"git diff -- \"%@\"", rel], self.workspaceDir);
    self.panelOpen = YES; self.panelTab = 2; self.diffColoredMode = YES;
    self.terminalOutput = out.length > 0 ? out : [NSString stringWithFormat:@"No uncommitted changes in %@.\n", rel];
    [self setNeedsDisplay:YES];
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
        } else return;
    }
    NSString *text = [self bufferText:tab.buf];
    if ([text writeToFile:tab.path atomically:YES encoding:NSUTF8StringEncoding error:nil]) {
        dit_f87(tab.ed, 7, 0);
        [self saveLocalHistorySnapshot:tab content:text];
        self.terminalOutput = [NSString stringWithFormat:@"Saved: %@ (%d bytes) + Local History snapshot\n", tab.title, dit_f14(tab.buf)];
        [self loadSettings];
        [self refreshGitStatus];
        [self refreshGitDiffForTab:tab];
        [self updateWindowTitle];
        [self setNeedsDisplay:YES];
    }
}

- (void)closeTabAtIndex:(NSInteger)idx {
    if (self.tabs.count <= 1 || idx < 0 || idx >= (NSInteger)self.tabs.count) return;
    if (self.tabs[(NSUInteger)idx].pinned) {
        self.panelOpen = YES; self.panelTab = 0;
        self.terminalOutput = @"Tab is pinned (Opt+P to unpin before closing).\n";
        [self setNeedsDisplay:YES]; return;
    }
    [self.tabs removeObjectAtIndex:(NSUInteger)idx];
    dit_f108(self.tabMgr, (int32_t)idx);
    self.scrollLine = 0;
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (void)closeActiveTab { [self closeTabAtIndex:dit_f102(self.tabMgr)]; }

- (void)recomputeQuickOpen {
    [self.quickOpenItems removeAllObjects];
    self.quickOpenSel = 0;
    NSString *q = [self.quickOpenQuery lowercaseString];
    for (NSString *rel in self.explorerFiles) {
        if (q.length == 0 || [[rel lowercaseString] containsString:q]) {
            [self.quickOpenItems addObject:rel];
        }
    }
}

- (void)recomputeFindMatches {
    [self.findMatches removeAllObjects];
    self.findCurrent = 0;
    self.findRegexInvalid = NO;
    DitTab *tab = [self activeTab];
    if (!tab || self.findQuery.length == 0) return;
    NSString *text = [self bufferText:tab.buf];
    if (self.findRegex) {
        NSError *err = nil;
        NSRegularExpression *rx = [NSRegularExpression regularExpressionWithPattern:self.findQuery options:NSRegularExpressionCaseInsensitive error:&err];
        if (err || !rx) { self.findRegexInvalid = YES; return; }
        NSArray<NSTextCheckingResult *> *ms = [rx matchesInString:text options:0 range:NSMakeRange(0, text.length)];
        for (NSTextCheckingResult *m in ms) [self.findMatches addObject:@(m.range.location)];
        return;
    }
    NSRange r = NSMakeRange(0, text.length);
    while (r.location < text.length) {
        NSRange f = [text rangeOfString:self.findQuery options:NSCaseInsensitiveSearch range:r];
        if (f.location == NSNotFound) break;
        [self.findMatches addObject:@(f.location)];
        r.location = f.location + 1;
        r.length = text.length - r.location;
    }
}

- (void)replaceAllMatches {
    DitTab *tab = [self activeTab];
    if (!tab || self.findQuery.length == 0) return;
    NSString *text = [self bufferText:tab.buf];
    NSString *updated;
    if (self.findRegex) {
        NSError *err = nil;
        NSRegularExpression *rx = [NSRegularExpression regularExpressionWithPattern:self.findQuery options:NSRegularExpressionCaseInsensitive error:&err];
        if (err || !rx) { self.findRegexInvalid = YES; [self setNeedsDisplay:YES]; return; }
        updated = [rx stringByReplacingMatchesInString:text options:0 range:NSMakeRange(0, text.length) withTemplate:self.replaceQuery];
    } else {
        updated = [text stringByReplacingOccurrencesOfString:self.findQuery
                                                 withString:self.replaceQuery
                                                    options:NSCaseInsensitiveSearch
                                                      range:NSMakeRange(0, text.length)];
    }
    [self replaceBufferText:tab withText:updated];
    [self recomputeFindMatches];
    self.terminalOutput = [NSString stringWithFormat:@"Replaced occurrences of '%@' with '%@'\n", self.findQuery, self.replaceQuery];
    [self updateWindowTitle];
    [self setNeedsDisplay:YES];
}

- (void)recomputeWorkspaceSearch {
    [self.wsResults removeAllObjects];
    if (self.wsQuery.length < 2) return;
    NSString *q = [self.wsQuery lowercaseString];
    for (NSString *rel in self.explorerFiles) {
        NSString *full = [self.workspaceDir stringByAppendingPathComponent:rel];
        NSString *content = [NSString stringWithContentsOfFile:full encoding:NSUTF8StringEncoding error:nil];
        if (!content) continue;
        NSArray<NSString *> *lines = [content componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]];
        for (NSUInteger i = 0; i < lines.count; i++) {
            if ([[lines[i] lowercaseString] containsString:q]) {
                [self.wsResults addObject:@{@"file": rel, @"line": @(i), @"text": [lines[i] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]]}];
                if (self.wsResults.count >= 40) return;
            }
        }
    }
}

- (void)jumpToLine:(NSInteger)line1based {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    int32_t maxLine = MAX(0, dit_f20(tab.buf) - 1);
    int32_t target = MAX(0, MIN(maxLine, (int32_t)(line1based - 1)));
    dit_f26(tab.buf, dit_f21(tab.buf, target));
    self.scrollLine = MAX(0, target - 3);
    [self setNeedsDisplay:YES];
}

- (void)runDitCheck {
    self.panelOpen = YES;
    self.panelTab = 2;
    DitTab *tab = [self activeTab];
    NSString *ditBin = @"/Users/akivaron/.gemini/antigravity-cli/brain/009b5024-7a21-4ca1-b586-7f5468c2a2b3/scratch/Dit/dit";
    NSString *rel = (tab && tab.path && [tab.path hasPrefix:self.workspaceDir]) ? [tab.path substringFromIndex:self.workspaceDir.length + 1] : @"src/engine.dt";
    NSString *cmd = [NSString stringWithFormat:@"if command -v dit >/dev/null 2>&1; then dit check \"%@\"; elif [ -x ../Dit/dit ]; then ../Dit/dit check \"%@\"; else \"%@\" check \"%@\"; fi", rel, rel, ditBin, rel];
    NSString *out = runShell(cmd, self.workspaceDir);
    self.terminalOutput = [NSString stringWithFormat:@"$ dit check %@\n%@", rel, out];
    [self setNeedsDisplay:YES];
}

- (void)runTerminalCommandPrompt {
    if (!self.workspaceTrusted) {
        self.panelOpen = YES; self.panelTab = 2;
        self.terminalOutput = @"Blocked: Workspace is in Restricted Mode. Click 'Restricted' in status bar to trust.\n";
        [self setNeedsDisplay:YES]; return;
    }
    NSAlert *a = [NSAlert new];
    a.messageText = @"Run Terminal Command";
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 320, 24)];
    tf.stringValue = @"git status --short";
    a.accessoryView = tf;
    [a addButtonWithTitle:@"Run"];
    [a addButtonWithTitle:@"Cancel"];
    if ([a runModal] == NSAlertFirstButtonReturn && tf.stringValue.length > 0) {
        self.panelOpen = YES;
        self.panelTab = 0;
        self.terminalOutput = [NSString stringWithFormat:@"$ %@\n%@", tf.stringValue, runShell(tf.stringValue, self.workspaceDir)];
        [self refreshGitStatus];
        [self setNeedsDisplay:YES];
    }
}

- (void)gitCommitPrompt {
    if (!self.workspaceTrusted) {
        self.panelOpen = YES; self.panelTab = 2;
        self.terminalOutput = @"Blocked: Workspace is in Restricted Mode. Click 'Restricted' in status bar to trust.\n";
        [self setNeedsDisplay:YES]; return;
    }
    NSAlert *a = [NSAlert new];
    a.messageText = @"Git Commit";
    NSTextField *tf = [[NSTextField alloc] initWithFrame:NSMakeRect(0, 0, 300, 24)];
    tf.stringValue = @"update: edits from DitEditor";
    a.accessoryView = tf;
    [a addButtonWithTitle:@"Commit"];
    [a addButtonWithTitle:@"Cancel"];
    if ([a runModal] == NSAlertFirstButtonReturn && tf.stringValue.length > 0) {
        NSString *safeMsg = [[tf.stringValue stringByReplacingOccurrencesOfString:@"\\" withString:@"\\\\"] stringByReplacingOccurrencesOfString:@"\"" withString:@"\\\""];
        NSString *out = runShell([NSString stringWithFormat:@"git add -A && git commit -m \"%@\"", safeMsg], self.workspaceDir);
        self.panelOpen = YES;
        self.panelTab = 0;
        self.terminalOutput = out;
        [self refreshGitStatus];
        [self setNeedsDisplay:YES];
    }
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
    int32_t maxLine = dit_f20(tab.buf) - 1;
    int32_t target  = MAX(0, MIN(maxLine, dit_f24(tab.buf) + delta));
    int32_t ls = dit_f21(tab.buf, target);
    int32_t le = dit_f22(tab.buf, target);
    dit_f26(tab.buf, MIN(le, ls + dit_f25(tab.buf)));
    dit_f32(tab.sel);
    [self ensureCursorVisible];
}

- (void)insertAutoIndentNewline:(DitTab *)tab {
    int32_t cl = dit_f24(tab.buf);
    int32_t ls = dit_f21(tab.buf, cl);
    int32_t le = dit_f22(tab.buf, cl);
    int32_t indent = 0;
    for (int32_t p = ls; p < le && dit_f19(tab.buf, p) == ' '; p++) indent++;
    dit_f87(tab.ed, 1, 10);
    for (int32_t i = 0; i < indent && i < 16; i++) dit_f87(tab.ed, 1, 32);
}

- (void)keyDown:(NSEvent *)event {
    DitTab *tab = [self activeTab];
    if (!tab) return;
    self.cursorVisible = YES;
    NSEventModifierFlags mods = event.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask;
    NSString *chars = [event.charactersIgnoringModifiers lowercaseString];
    unsigned short keyCode = event.keyCode;

    // 1. Autocomplete popup (Ctrl+Space)
    if (self.acVisible) {
        if (keyCode == 53) { self.acVisible = NO; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 125 && self.acItems.count > 0) { self.acSel = (self.acSel + 1) % (NSInteger)self.acItems.count; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 126 && self.acItems.count > 0) { self.acSel = (self.acSel - 1 + (NSInteger)self.acItems.count) % (NSInteger)self.acItems.count; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 36 || keyCode == 48) { [self acceptAutocomplete]; return; }
        self.acVisible = NO;
    }

    // 1b. Command Palette modal (pure-Dit dit_f140..f147)
    if (dit_f141(self.palette)) {
        if (keyCode == 53) { dit_f142(self.palette); [self setNeedsDisplay:YES]; return; }
        if (keyCode == 125) { dit_f144(self.palette); [self setNeedsDisplay:YES]; return; }
        if (keyCode == 126) { dit_f145(self.palette); [self setNeedsDisplay:YES]; return; }
        if (keyCode == 36) { dit_f147(self.palette, tab.ed); [self updateWindowTitle]; [self ensureCursorVisible]; [self setNeedsDisplay:YES]; return; }
        return;
    }

    // 2. Quick Open modal (Cmd+P)
    if (self.quickOpenVisible) {
        if (keyCode == 53) { self.quickOpenVisible = NO; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 125 && self.quickOpenItems.count > 0) { self.quickOpenSel = (self.quickOpenSel + 1) % (NSInteger)self.quickOpenItems.count; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 126 && self.quickOpenItems.count > 0) { self.quickOpenSel = (self.quickOpenSel - 1 + (NSInteger)self.quickOpenItems.count) % (NSInteger)self.quickOpenItems.count; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 36) {
            if (self.quickOpenSel < (NSInteger)self.quickOpenItems.count) {
                [self openFilePath:[self.workspaceDir stringByAppendingPathComponent:self.quickOpenItems[self.quickOpenSel]]];
            }
            self.quickOpenVisible = NO; [self setNeedsDisplay:YES]; return;
        }
        if (keyCode == 51 && self.quickOpenQuery.length > 0) {
            [self.quickOpenQuery deleteCharactersInRange:NSMakeRange(self.quickOpenQuery.length - 1, 1)];
            [self recomputeQuickOpen]; [self setNeedsDisplay:YES]; return;
        }
        if (event.characters.length > 0) {
            unichar uc = [event.characters characterAtIndex:0];
            if (uc >= 32 && uc <= 126) { [self.quickOpenQuery appendFormat:@"%c", (char)uc]; [self recomputeQuickOpen]; [self setNeedsDisplay:YES]; }
        }
        return;
    }

    // 3. Go to Line modal (Ctrl+G)
    if (self.gotoLineVisible) {
        if (keyCode == 53) { self.gotoLineVisible = NO; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 36) { self.gotoLineVisible = NO; [self jumpToLine:self.gotoLineQuery.integerValue]; return; }
        if (keyCode == 51 && self.gotoLineQuery.length > 0) { [self.gotoLineQuery deleteCharactersInRange:NSMakeRange(self.gotoLineQuery.length - 1, 1)]; [self setNeedsDisplay:YES]; return; }
        if (event.characters.length > 0) {
            unichar uc = [event.characters characterAtIndex:0];
            if (uc >= '0' && uc <= '9') { [self.gotoLineQuery appendFormat:@"%c", (char)uc]; [self setNeedsDisplay:YES]; }
        }
        return;
    }

    // 4. Find & Replace input
    if (self.findOpen && !(mods & NSEventModifierFlagCommand)) {
        if (keyCode == 53) { self.findOpen = NO; dit_f32(tab.sel); [self setNeedsDisplay:YES]; return; }
        if (keyCode == 48) { self.replaceFocus = !self.replaceFocus; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 36) {
            if (self.findMatches.count > 0) {
                NSInteger pos = self.findMatches[self.findCurrent % self.findMatches.count].integerValue;
                dit_f26(tab.buf, (int32_t)pos);
                dit_f31(tab.sel, (int32_t)pos, (int32_t)(pos + self.findQuery.length));
                self.findCurrent = (self.findCurrent + 1) % (NSInteger)self.findMatches.count;
                [self ensureCursorVisible];
                [self setNeedsDisplay:YES];
            }
            return;
        }
        NSMutableString *target = self.replaceFocus ? self.replaceQuery : self.findQuery;
        if (keyCode == 51 && target.length > 0) {
            [target deleteCharactersInRange:NSMakeRange(target.length - 1, 1)];
            if (!self.replaceFocus) [self recomputeFindMatches];
            [self setNeedsDisplay:YES]; return;
        }
        if (event.characters.length > 0) {
            unichar uc = [event.characters characterAtIndex:0];
            if (uc >= 32 && uc <= 126) {
                [target appendFormat:@"%c", (char)uc];
                if (!self.replaceFocus) [self recomputeFindMatches];
                [self setNeedsDisplay:YES]; return;
            }
        }
    }

    // 5. Workspace search input in sidebar
    if (self.sidebarMode == 1 && self.wsSearchFocused && !(mods & NSEventModifierFlagCommand)) {
        if (keyCode == 53) { self.wsSearchFocused = NO; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 51 && self.wsQuery.length > 0) {
            [self.wsQuery deleteCharactersInRange:NSMakeRange(self.wsQuery.length - 1, 1)];
            [self recomputeWorkspaceSearch]; [self setNeedsDisplay:YES]; return;
        }
        if (event.characters.length > 0) {
            unichar uc = [event.characters characterAtIndex:0];
            if (uc >= 32 && uc <= 126) {
                [self.wsQuery appendFormat:@"%c", (char)uc];
                [self recomputeWorkspaceSearch]; [self setNeedsDisplay:YES]; return;
            }
        }
    }

    // Screencast Mode keystroke capture
    if (self.screencastMode) {
        NSMutableString *ks = [NSMutableString string];
        if (mods & NSEventModifierFlagCommand) [ks appendString:@"Cmd+"];
        if (mods & NSEventModifierFlagOption) [ks appendString:@"Opt+"];
        if (mods & NSEventModifierFlagControl) [ks appendString:@"Ctrl+"];
        if (mods & NSEventModifierFlagShift) [ks appendString:@"Shift+"];
        NSString *kn = keyCode == 36 ? @"Enter" : keyCode == 53 ? @"Esc" : keyCode == 51 ? @"Backspace" : keyCode == 48 ? @"Tab" : (chars.length > 0 ? [chars uppercaseString] : @"");
        [ks appendString:kn];
        self.lastKeyText = ks;
        self.lastKeyTime = CFAbsoluteTimeGetCurrent();
    }

    // 6. Global Ctrl, Function & Option shortcuts
    if ((mods & NSEventModifierFlagControl) && keyCode == 49) { [self triggerAutocomplete]; return; } // Ctrl+Space
    if ((mods & NSEventModifierFlagControl) && [chars isEqualToString:@"-"]) { [self goBackNavHistory]; return; } // Ctrl+- Back
    if (keyCode == 111 && !(mods & NSEventModifierFlagOption)) {
        if (mods & NSEventModifierFlagShift) [self findAllReferencesUnderCursor];
        else [self goToDefinitionUnderCursor];
        return;
    }
    if ((mods & NSEventModifierFlagControl) && keyCode == 48) {
        int32_t nextIdx = dit_f107(self.tabMgr);
        [self switchToTabIndex:nextIdx];
        return;
    }
    if ((mods & NSEventModifierFlagControl) && [chars isEqualToString:@"g"]) {
        self.gotoLineVisible = YES; [self.gotoLineQuery setString:@""]; [self setNeedsDisplay:YES]; return;
    }
    if (mods & NSEventModifierFlagOption) {
        if ([chars isEqualToString:@"z"]) { self.wordWrap = !self.wordWrap; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"w"]) { self.renderWhitespace = !self.renderWhitespace; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"d"]) { [self openColoredDiffForActiveFile]; return; }
        if ([chars isEqualToString:@"s"]) { self.screencastMode = !self.screencastMode; self.lastKeyText = self.screencastMode ? @"Screencast ON" : @""; self.lastKeyTime = CFAbsoluteTimeGetCurrent(); [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"p"]) { tab.pinned = !tab.pinned; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"c"]) { self.centeredLayout = !self.centeredLayout; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"r"]) { self.findRegex = !self.findRegex; [self recomputeFindMatches]; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"f"] && (mods & NSEventModifierFlagShift)) { [self formatActiveDocument]; return; }
        if ([chars isEqualToString:@"h"] && (mods & NSEventModifierFlagShift)) { [self showCallHierarchyUnderCursor]; return; }
        if (keyCode == 126) { (mods & NSEventModifierFlagShift) ? [self duplicateCurrentLine] : [self moveCurrentLine:-1]; return; }
        if (keyCode == 125) { (mods & NSEventModifierFlagShift) ? [self duplicateCurrentLine] : [self moveCurrentLine:1]; return; }
        if (keyCode == 111) { [self peekDefinitionUnderCursor]; return; }
    }
    if (keyCode == 120) { [self renameSymbolUnderCursor]; return; } // F2 Rename Symbol

    // 7. Global Cmd shortcuts
    if (mods & NSEventModifierFlagCommand) {
        if ([chars isEqualToString:@"p"] && (mods & NSEventModifierFlagShift)) { dit_f142(self.palette); [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"v"] && (mods & NSEventModifierFlagShift)) { self.mdPreviewOpen = !self.mdPreviewOpen; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"p"]) { self.quickOpenVisible = YES; [self.quickOpenQuery setString:@""]; [self recomputeQuickOpen]; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"\r"] && (mods & NSEventModifierFlagShift)) { self.zenMode = !self.zenMode; [self setNeedsDisplay:YES]; return; }
        if (keyCode == 36 && (mods & NSEventModifierFlagShift)) { self.zenMode = !self.zenMode; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@","]) { [self openFilePath:[self.workspaceDir stringByAppendingPathComponent:@".diteditor.json"]]; return; }
        if ([chars isEqualToString:@"d"]) { [self addNextMultiCursor]; return; }
        if ([chars isEqualToString:@"f"] && (mods & NSEventModifierFlagShift)) { self.sidebarMode = 1; self.wsSearchFocused = YES; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"o"] && (mods & NSEventModifierFlagShift)) { [self openFolderDialog]; return; }
        if ([chars isEqualToString:@"f"]) { self.findOpen = YES; self.replaceFocus = NO; [self recomputeFindMatches]; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"h"]) { self.findOpen = YES; self.replaceFocus = YES; [self recomputeFindMatches]; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"\r"] || keyCode == 36) { if (self.findOpen) [self replaceAllMatches]; return; }
        if ([chars isEqualToString:@"\\"]) {
            self.splitEnabled = !self.splitEnabled;
            dit_f111(self.layoutGeo, self.splitEnabled ? 1 : 0);
            [self setNeedsDisplay:YES]; return;
        }
        if ([chars isEqualToString:@"/"]) { [self toggleLineComment]; return; }
        if ([chars isEqualToString:@"="] || [chars isEqualToString:@"+"]) { [self adjustZoom:1.5 reset:NO]; return; }
        if ([chars isEqualToString:@"-"]) { [self adjustZoom:-1.5 reset:NO]; return; }
        if ([chars isEqualToString:@"0"]) { [self adjustZoom:0 reset:YES]; return; }
        if ([chars isEqualToString:@"s"]) { [self saveActiveFile]; return; }
        if ([chars isEqualToString:@"o"]) {
            NSOpenPanel *panel = [NSOpenPanel openPanel];
            if ([panel runModal] == NSModalResponseOK && panel.URL.path) [self openFilePath:panel.URL.path];
            return;
        }
        if ([chars isEqualToString:@"n"]) { [self newScratchTab]; return; }
        if ([chars isEqualToString:@"w"]) { [self closeActiveTab]; return; }
        if ([chars isEqualToString:@"z"]) { dit_f87(tab.ed, (mods & NSEventModifierFlagShift) ? 6 : 5, 0); [self ensureCursorVisible]; [self updateWindowTitle]; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"b"]) { dit_f87(tab.ed, 9, 0); [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"t"]) { dit_f87(tab.ed, 8, 0); [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"j"]) { self.panelOpen = !self.panelOpen; [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"r"]) { [self runDitCheck]; return; }
        if ([chars isEqualToString:@"a"]) { dit_f31(tab.sel, 0, dit_f14(tab.buf)); [self setNeedsDisplay:YES]; return; }
        if ([chars isEqualToString:@"x"] && dit_f33(tab.sel)) {
            int32_t s = dit_f34(tab.sel), e = dit_f35(tab.sel);
            NSString *all = [self bufferText:tab.buf];
            if (s >= 0 && e <= (int32_t)all.length && e > s) {
                [[NSPasteboard generalPasteboard] clearContents];
                [[NSPasteboard generalPasteboard] setString:[all substringWithRange:NSMakeRange(s, e - s)] forType:NSPasteboardTypeString];
                [self deleteSelectionInTab:tab];
                [self ensureCursorVisible]; [self updateWindowTitle]; [self setNeedsDisplay:YES];
            }
            return;
        }
        if ([chars isEqualToString:@"c"] && dit_f33(tab.sel)) {
            int32_t s = dit_f34(tab.sel), e = dit_f35(tab.sel);
            NSString *all = [self bufferText:tab.buf];
            if (s >= 0 && e <= (int32_t)all.length && e > s) {
                [[NSPasteboard generalPasteboard] clearContents];
                [[NSPasteboard generalPasteboard] setString:[all substringWithRange:NSMakeRange(s, e - s)] forType:NSPasteboardTypeString];
            }
            return;
        }
        if ([chars isEqualToString:@"v"]) {
            NSString *str = [[NSPasteboard generalPasteboard] stringForType:NSPasteboardTypeString];
            if (str) {
                NSData *utf8 = [str dataUsingEncoding:NSUTF8StringEncoding];
                const uint8_t *bytes = utf8.bytes;
                for (NSUInteger i = 0; i < utf8.length; i++) dit_f87(tab.ed, 1, (int32_t)bytes[i]);
                dit_f32(tab.sel); [self ensureCursorVisible]; [self updateWindowTitle]; [self setNeedsDisplay:YES];
            }
            return;
        }
        return;
    }

    // 8. Normal editing with auto-indent & auto-closing brackets/quotes
    switch (keyCode) {
        case 53:  self.peekVisible = NO; self.diffColoredMode = NO; [self.extraCursors removeAllObjects]; dit_f32(tab.sel); break;
        case 123: dit_f87(tab.ed, 3, 0); dit_f32(tab.sel); [self ensureCursorVisible]; break;
        case 124: dit_f87(tab.ed, 4, 0); dit_f32(tab.sel); [self ensureCursorVisible]; break;
        case 125: [self moveCursorVertical:1]; break;
        case 126: [self moveCursorVertical:-1]; break;
        case 51:
            if ([self deleteSelectionInTab:tab]) { [self ensureCursorVisible]; break; }
            if (self.extraCursors.count > 0) {
                int32_t orig = dit_f12(tab.buf);
                NSArray<NSNumber *> *sorted = [self.extraCursors sortedArrayUsingDescriptors:@[[NSSortDescriptor sortDescriptorWithKey:@"self" ascending:NO]]];
                for (NSNumber *cn in sorted) { dit_f26(tab.buf, cn.intValue); dit_f87(tab.ed, 2, 0); }
                dit_f26(tab.buf, orig);
                [self.extraCursors removeAllObjects];
            }
            dit_f87(tab.ed, 2, 0); dit_f32(tab.sel); [self ensureCursorVisible]; break;
        case 36:
            if (self.autoIndent) [self insertAutoIndentNewline:tab];
            else dit_f87(tab.ed, 1, 10);
            dit_f32(tab.sel); [self ensureCursorVisible]; break;
        case 48:
            if (![self tryExpandSnippet:tab]) {
                for (NSInteger i = 0; i < self.tabSize; i++) dit_f87(tab.ed, 1, 32);
            }
            dit_f32(tab.sel); break;
        case 115: dit_f87(tab.ed, 10, 0); dit_f32(tab.sel); break;
        case 119: dit_f87(tab.ed, 11, 0); dit_f32(tab.sel); break;
        default: {
            if (event.characters.length > 0) {
                unichar uc = [event.characters characterAtIndex:0];
                if (uc >= 32 && uc <= 126) {
                    if (self.extraCursors.count > 0) {
                        int32_t orig = dit_f12(tab.buf);
                        NSArray<NSNumber *> *sorted = [self.extraCursors sortedArrayUsingDescriptors:@[[NSSortDescriptor sortDescriptorWithKey:@"self" ascending:NO]]];
                        NSMutableArray<NSNumber *> *next = [NSMutableArray array];
                        for (NSNumber *cn in sorted) { dit_f26(tab.buf, cn.intValue); dit_f87(tab.ed, 1, (int32_t)uc); [next addObject:@(cn.intValue + 1)]; }
                        dit_f26(tab.buf, orig);
                        self.extraCursors = next;
                    }
                    dit_f87(tab.ed, 1, (int32_t)uc);
                    if (self.autoPair) {
                        int32_t pair = (uc=='(')?')' : (uc=='[')?']' : (uc=='{')?'}' : (uc=='"')?'"' : (uc=='\'')?'\'' : 0;
                        if (pair) { dit_f87(tab.ed, 1, pair); dit_f87(tab.ed, 3, 0); }
                    }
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
    clickedLine = MAX(0, MIN(dit_f20(tab.buf) - 1, clickedLine));
    NSInteger col = MAX(0, (NSInteger)round((p.x - (edX + kGutterW + 10)) / MAX(1.0, [self charWidth])));
    int32_t ls = dit_f21(tab.buf, (int32_t)clickedLine);
    int32_t le = dit_f22(tab.buf, (int32_t)clickedLine);
    return MIN(le, ls + (int32_t)col);
}

- (void)mouseDown:(NSEvent *)event {
    [[self window] makeFirstResponder:self];
    self.wsSearchFocused = NO;
    NSPoint p = [self convertPoint:event.locationInWindow fromView:nil];
    DitTab *tab = [self activeTab];
    if (!tab) return;

    CGFloat W = self.bounds.size.width;
    CGFloat H = self.bounds.size.height;
    int32_t sidebarOpen = dit_f83(tab.ed);
    CGFloat edX = kActivityW + (sidebarOpen ? kSidebarW : 0);
    CGFloat bottomH = kStatusH + (self.panelOpen ? kPanelH : 0);

    // Activity bar
    if (p.x < kActivityW) {
        if (p.y >= 12 && p.y <= 52) { self.sidebarMode = 0; if (!sidebarOpen) dit_f87(tab.ed, 9, 0); }
        else if (p.y >= 60 && p.y <= 98) { self.sidebarMode = 1; self.wsSearchFocused = YES; if (!sidebarOpen) dit_f87(tab.ed, 9, 0); }
        else if (p.y >= 106 && p.y <= 144) { self.sidebarMode = 2; [self refreshGitStatus]; if (!sidebarOpen) dit_f87(tab.ed, 9, 0); }
        else if (p.y >= 152 && p.y <= 190) { self.sidebarMode = 3; [self scanPlugins]; if (!sidebarOpen) dit_f87(tab.ed, 9, 0); }
        else if (p.y >= 198 && p.y <= 236) { self.quickOpenVisible = YES; [self.quickOpenQuery setString:@""]; [self recomputeQuickOpen]; }
        else if (p.y >= 244 && p.y <= 282) { dit_f142(self.palette); }
        else if (p.y >= 290 && p.y <= 328) { dit_f87(tab.ed, 8, 0); }
        else if (p.y >= 336 && p.y <= 374) { [self runDitCheck]; return; }
        [self setNeedsDisplay:YES]; return;
    }

    // Sidebar interactions
    if (sidebarOpen && p.x < edX && p.y < H - kStatusH) {
        if (self.sidebarMode == 0) {
            if (p.y < 34) {
                if (p.x >= kActivityW + 122 && p.x < kActivityW + 148) [self createNewFilePrompt];
                else if (p.x >= kActivityW + 148 && p.x < kActivityW + 174) [self renameActiveFilePrompt];
                else if (p.x >= kActivityW + 174 && p.x < kActivityW + 200) [self deleteActiveFilePrompt];
                else if (p.x >= kActivityW + 200) [self openFolderDialog];
                return;
            }
            CGFloat fileListMaxY = MAX(180, (H - kStatusH) * 0.54);
            if (p.y < fileListMaxY) {
                NSInteger idx = (NSInteger)((p.y - 36) / 23.0);
                if (idx >= 0 && idx < (NSInteger)self.explorerFiles.count) {
                    [self openFilePath:[self.workspaceDir stringByAppendingPathComponent:self.explorerFiles[idx]]];
                }
            } else {
                CGFloat timelineTop = H - kStatusH - 76;
                if (p.y >= timelineTop + 18 && tab.path) {
                    NSInteger hi = (NSInteger)((p.y - (timelineTop + 18)) / 16.0);
                    if (hi >= 0 && hi < (NSInteger)self.historyEntries.count) {
                        NSString *snap = [[self.workspaceDir stringByAppendingPathComponent:@".diteditor-history"] stringByAppendingPathComponent:self.historyEntries[hi]];
                        self.panelOpen = YES; self.panelTab = 2; self.diffColoredMode = YES;
                        self.terminalOutput = runShell([NSString stringWithFormat:@"diff -u \"%@\" \"%@\" || true", snap, tab.path], self.workspaceDir);
                        [self setNeedsDisplay:YES];
                        return;
                    }
                }
                CGFloat oy = fileListMaxY + 24;
                NSInteger sidx = (NSInteger)((p.y - oy) / 17.0);
                NSArray<NSDictionary *> *syms = [self extractOutlineForTab:tab];
                if (sidx >= 0 && sidx < (NSInteger)syms.count) {
                    [self jumpToLine:[syms[sidx][@"line"] integerValue]];
                }
            }
        } else if (self.sidebarMode == 1) {
            if (p.y < 62) { self.wsSearchFocused = YES; [self setNeedsDisplay:YES]; return; }
            NSInteger idx = (NSInteger)((p.y - 66) / 34.0);
            if (idx >= 0 && idx < (NSInteger)self.wsResults.count) {
                NSDictionary *res = self.wsResults[idx];
                [self openFilePath:[self.workspaceDir stringByAppendingPathComponent:res[@"file"]]];
                [self jumpToLine:[res[@"line"] integerValue] + 1];
            }
        } else if (self.sidebarMode == 2) {
            if (p.y < 58 && p.y >= 30) { [self gitCommitPrompt]; return; }
            NSInteger idx = (NSInteger)((p.y - 64) / 22.0);
            if (idx >= 0 && idx < (NSInteger)self.gitChanges.count) {
                NSString *entry = self.gitChanges[idx];
                NSString *file = [[entry substringFromIndex:MIN((NSUInteger)3, entry.length)] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
                self.panelOpen = YES; self.panelTab = 2;
                self.terminalOutput = [NSString stringWithFormat:@"$ git diff %@\n%@", file, runShell([NSString stringWithFormat:@"git diff \"%@\"", file], self.workspaceDir)];
                [self setNeedsDisplay:YES];
            }
        } else if (self.sidebarMode == 3) {
            if (p.y >= 30 && p.y < 56) { [self openFilePath:[self.workspaceDir stringByAppendingPathComponent:@".diteditor.json"]]; return; }
            NSInteger idx = (NSInteger)((p.y - 66) / 26.0);
            if (idx >= 0 && idx < (NSInteger)self.plugins.count) {
                [self runPluginNamed:self.plugins[idx]];
            }
        }
        return;
    }

    // Clickable Find bar controls (.* Regex pill & Replace All button)
    if (self.findOpen && !self.zenMode) {
        CGFloat mmW = self.showMinimap ? kMinimapW : 0;
        CGFloat fw = 320, fh = 60;
        NSRect fr = NSMakeRect(W - mmW - fw - 12, kTabH + kCrumbH + 6, fw, fh);
        if (NSPointInRect(p, fr)) {
            if (p.y < fr.origin.y + 28) {
                self.replaceFocus = NO;
                if (p.x >= fr.origin.x + fw - 76 && p.x <= fr.origin.x + fw - 48) {
                    self.findRegex = !self.findRegex;
                    [self recomputeFindMatches];
                }
            } else {
                self.replaceFocus = YES;
                if (p.x >= fr.origin.x + fw - 78) {
                    [self replaceAllMatches];
                    return;
                }
            }
            [self setNeedsDisplay:YES];
            return;
        }
    }

    // Command Center pill click in breadcrumb bar -> opens Quick Open
    if (!self.zenMode && p.y >= kTabH && p.y < kTabH + kCrumbH && p.x > W / 2 - 140 && p.x < W / 2 + 140) {
        self.quickOpenVisible = YES; [self.quickOpenQuery setString:@""]; [self recomputeQuickOpen];
        [self setNeedsDisplay:YES]; return;
    }

    // Tab bar clicks (+ new tab button after last tab)
    if (p.x >= edX && p.y < kTabH) {
        CGFloat plusX = edX + self.tabs.count * kTabW;
        if (p.x >= plusX && p.x <= plusX + 32) {
            [self newScratchTab];
            return;
        }
        NSInteger tidx = (NSInteger)((p.x - edX) / kTabW);
        CGFloat lx = (p.x - edX) - tidx * kTabW;
        if (tidx >= 0 && tidx < (NSInteger)self.tabs.count) {
            if (lx > kTabW - 24 && self.tabs.count > 1) [self closeTabAtIndex:tidx];
            else { [self switchToTabIndex:tidx]; }
        }
        return;
    }

    // Status bar click: Remote Mode badge, Problems badge (⊗), Workspace Trust badge, or Ln/Col -> Go to Line
    if (!self.zenMode && p.y >= H - kStatusH) {
        if (p.x >= 0 && p.x < 68) {
            self.remoteMode = (self.remoteMode + 1) % 4;
            dit_f184(self.remoteState, (int32_t)self.remoteMode, 1);
            NSArray<NSString *> *rmNames = @[@"Local", @"SSH", @"DevContainer", @"Tunnel"];
            self.terminalOutput = [NSString stringWithFormat:@"Remote mode switched to %@ (pure-Dit src/remote.dt, exec=%d).\n", rmNames[self.remoteMode], dit_f186(self.remoteState)];
            [self setNeedsDisplay:YES]; return;
        }
        if (p.x >= 115 && p.x <= 185) {
            self.panelOpen = YES; self.panelTab = 1;
            [self setNeedsDisplay:YES]; return;
        }
        if (p.x >= 285 && p.x <= 460) {
            self.workspaceTrusted = !self.workspaceTrusted;
            dit_f185(self.remoteState, self.workspaceTrusted ? 1 : 0);
            self.terminalOutput = self.workspaceTrusted ? @"Workspace marked TRUSTED (plugins & tasks enabled).\n" : @"Workspace in RESTRICTED MODE (plugins blocked).\n";
            [self setNeedsDisplay:YES]; return;
        }
        if (p.x >= W - 360 && p.x <= W - 210) {
            self.gotoLineVisible = YES; [self.gotoLineQuery setString:@""];
            [self setNeedsDisplay:YES]; return;
        }
    }

    // Sticky Scroll header click -> jump back to function/section
    if (!self.zenMode && self.scrollLine > 0 && self.stickyScrollTargetLine >= 0 && p.x >= edX && p.x < W - kMinimapW && p.y >= kTabH + kCrumbH && p.y <= kTabH + kCrumbH + 22) {
        [self jumpToLine:self.stickyScrollTargetLine + 1];
        return;
    }

    // Bottom panel tab clicks (0=TERMINAL, 1=PROBLEMS, 2=OUTPUT, 3=DEBUG, 4=TASKS/KANBAN, 5=MERGE, 6=AI)
    if (self.panelOpen && p.x >= edX && p.y >= H - bottomH && p.y < H - bottomH + 28) {
        CGFloat lx = p.x - edX;
        if (lx < 82) self.panelTab = 0;
        else if (lx < 164) self.panelTab = 1;
        else if (lx < 236) self.panelTab = 2;
        else if (lx < 298) self.panelTab = 3;
        else if (lx < 362) self.panelTab = 4;
        else if (lx < 428) self.panelTab = 5;
        else if (lx < 476) self.panelTab = 6;
        else if (lx > W - edX - 265 && lx < W - edX - 185) [self runDitTests];
        else if (lx >= W - edX - 185 && lx < W - edX - 95) [self runTerminalCommandPrompt];
        else if (lx >= W - edX - 95) [self runDitCheck];
        [self setNeedsDisplay:YES]; return;
    }

    // Bottom panel body clicks (Debug controls, Kanban card cycling, Merge resolve, AI controls)
    if (self.panelOpen && !self.zenMode && p.x >= edX && p.y >= H - bottomH + 28 && p.y < H - kStatusH) {
        CGFloat py = H - bottomH;
        CGFloat lx = p.x - edX;
        CGFloat ly = p.y - py;
        if (self.panelTab == 3 && ly >= 34 && ly <= 58) {
            int32_t curLine = dit_f24(tab.buf) + 1;
            if (lx >= 14 && lx <= 86) {
                int32_t idx = dit_f158(self.dbgState, curLine, 0, 1);
                if (idx >= 0) [self.debugBreakpoints addObject:@{@"line": @(curLine), @"kind": @"BP", @"file": tab.title ?: @"buffer"}];
            } else if (lx >= 94 && lx <= 162) {
                dit_f162(self.dbgState, curLine);
            } else if (lx >= 170 && lx <= 254) {
                dit_f157(self.dbgState, 1);
            } else if (lx >= 262 && lx <= 324) {
                dit_f157(self.dbgState, 0);
            }
            [self setNeedsDisplay:YES]; return;
        } else if (self.panelTab == 4) {
            if (ly >= 32 && ly <= 54 && lx >= W - edX - 96 && lx <= W - edX - 14) {
                [self promptAddKanbanCard];
                [self setNeedsDisplay:YES]; return;
            }
            for (NSDictionary *hb in self.kanbanHitBoxes) {
                NSRect r = [hb[@"rect"] rectValue];
                if (NSPointInRect(p, r)) {
                    NSInteger idx = [hb[@"idx"] integerValue];
                    if (idx >= 0 && idx < (NSInteger)self.kanbanCards.count) {
                        if (event.modifierFlags & NSEventModifierFlagOption) {
                            [self promptEditKanbanCard:idx];
                        } else {
                            int32_t cid = [self.kanbanCards[idx][@"id"] intValue];
                            int32_t ncol = dit_f189(self.kanbanState, cid);
                            if (ncol >= 0) {
                                self.kanbanCards[idx][@"col"] = @(ncol);
                                [self saveKanban];
                            }
                        }
                    }
                    [self setNeedsDisplay:YES]; return;
                }
            }
        } else if (self.panelTab == 5 && ly >= 34 && ly <= 58) {
            NSString *txt = [self bufferText:tab.buf];
            NSRange s = [txt rangeOfString:@"<<<<<<<"];
            NSRange m = [txt rangeOfString:@"======="];
            NSRange e = [txt rangeOfString:@">>>>>>>"];
            if (s.location != NSNotFound && m.location != NSNotFound && e.location != NSNotFound && s.location < m.location && m.location < e.location) {
                NSInteger choice = -1;
                if (lx >= 14 && lx <= 130) choice = 0;
                else if (lx >= 138 && lx <= 262) choice = 1;
                else if (lx >= 270 && lx <= 368) choice = 2;
                if (choice >= 0) {
                    NSRange sEnd = [txt rangeOfString:@"\n" options:0 range:NSMakeRange(s.location, txt.length - s.location)];
                    NSRange eEnd = [txt rangeOfString:@"\n" options:0 range:NSMakeRange(e.location, txt.length - e.location)];
                    NSUInteger curStart = (sEnd.location != NSNotFound) ? sEnd.location + 1 : s.location;
                    NSUInteger endPos = (eEnd.location != NSNotFound) ? eEnd.location + 1 : txt.length;
                    NSString *curBlock = [txt substringWithRange:NSMakeRange(curStart, m.location - curStart)];
                    NSRange mEnd = [txt rangeOfString:@"\n" options:0 range:NSMakeRange(m.location, txt.length - m.location)];
                    NSUInteger incStart = (mEnd.location != NSNotFound) ? mEnd.location + 1 : m.location;
                    NSString *incBlock = [txt substringWithRange:NSMakeRange(incStart, e.location - incStart)];
                    NSMutableString *rep = [NSMutableString string];
                    if (dit_f170((int32_t)choice)) [rep appendString:curBlock];
                    if (dit_f171((int32_t)choice)) [rep appendString:incBlock];
                    NSString *updated = [txt stringByReplacingCharactersInRange:NSMakeRange(s.location, endPos - s.location) withString:rep];
                    [self replaceBufferText:tab withText:updated];
                    self.mergeResolved += 1;
                }
            }
            [self setNeedsDisplay:YES]; return;
        } else if (self.panelTab == 6 && ly >= 34 && ly <= 58) {
            if (lx >= 14 && lx <= 66) self.aiMode = 0;
            else if (lx >= 74 && lx <= 126) self.aiMode = 1;
            else if (lx >= 134 && lx <= 198) self.aiMode = 2;
            else if (lx >= 218 && lx <= 296) {
                self.aiGhostText = @"// TODO: handle edge case cleanly";
                self.aiGhostActive = (dit_f179(self.aiState, dit_f12(tab.buf), (int32_t)self.aiGhostText.length) == 1);
                self.aiTurns = dit_f182(self.aiState, (int32_t)self.aiMode);
                self.aiLog = [NSString stringWithFormat:@"Turn #%ld (%@): inline ghost text suggested (%lu chars).", (long)self.aiTurns, self.aiMode == 0 ? @"Ask" : (self.aiMode == 1 ? @"Edit" : @"Agent"), (unsigned long)self.aiGhostText.length];
            } else if (lx >= 304 && lx <= 376) {
                int32_t alen = dit_f180(self.aiState);
                if (alen > 0 && self.aiGhostText.length > 0) {
                    NSString *cur = [self bufferText:tab.buf];
                    [self replaceBufferText:tab withText:[cur stringByAppendingFormat:@"\n%@", self.aiGhostText]];
                    self.aiLog = [NSString stringWithFormat:@"Accepted ghost text (%d chars).", alen];
                }
                self.aiGhostActive = NO;
            } else if (lx >= 384 && lx <= 456) {
                dit_f181(self.aiState);
                self.aiGhostActive = NO;
                self.aiLog = @"Dismissed inline ghost text.";
            }
            [self setNeedsDisplay:YES]; return;
        }
    }

    // Minimap click
    if (p.x >= W - kMinimapW && p.y >= kTabH + kCrumbH && p.y < H - bottomH) {
        int32_t total = MAX(1, dit_f20(tab.buf));
        CGFloat ratio = (p.y - (kTabH + kCrumbH)) / MAX(1.0, H - bottomH - kTabH - kCrumbH);
        self.scrollLine = MAX(0, MIN(total - 1, (NSInteger)(ratio * total)));
        [self setNeedsDisplay:YES]; return;
    }

    // Fold gutter click (pure-Dit dit_f192 fold_toggle)
    if (p.x >= edX && p.x < edX + kGutterW && p.y >= kTabH + kCrumbH && p.y < H - bottomH) {
        NSInteger lineIdx = self.scrollLine + (NSInteger)((p.y - kTabH - kCrumbH - 6) / kLineH);
        if (lineIdx >= 0 && lineIdx < dit_f20(tab.buf)) {
            dit_f192(tab.fold, (int32_t)lineIdx);
            [self setNeedsDisplay:YES];
            return;
        }
    }

    // Double-click selects word under cursor
    if (event.clickCount == 2 && p.x >= edX + kGutterW && p.x < W - kMinimapW && p.y >= kTabH + kCrumbH && p.y < H - bottomH) {
        int32_t pos = [self bufferPosFromPoint:p edX:edX];
        int32_t len = dit_f14(tab.buf);
        int32_t s = pos, e = pos;
        while (s > 0 && (isalnum(dit_f19(tab.buf, s - 1)) || dit_f19(tab.buf, s - 1) == '_')) s--;
        while (e < len && (isalnum(dit_f19(tab.buf, e)) || dit_f19(tab.buf, e) == '_')) e++;
        dit_f26(tab.buf, e);
        dit_f31(tab.sel, s, e);
        [self setNeedsDisplay:YES];
        return;
    }

    // Editor click (check color swatch click first)
    if (p.x >= edX + kGutterW && p.x < W - kMinimapW && p.y >= kTabH + kCrumbH && p.y < H - bottomH) {
        NSInteger clickedLine = MAX(0, MIN(dit_f20(tab.buf) - 1, self.scrollLine + (NSInteger)((p.y - kTabH - kCrumbH - 6) / kLineH)));
        int32_t ls = dit_f21(tab.buf, (int32_t)clickedLine), le = dit_f22(tab.buf, (int32_t)clickedLine);
        NSMutableString *lineStr = [NSMutableString string];
        for (int32_t i = ls; i < le; i++) [lineStr appendFormat:@"%c", (char)dit_f19(tab.buf, i)];
        NSRegularExpression *rx = [NSRegularExpression regularExpressionWithPattern:@"(0x|#)([0-9A-Fa-f]{6})\\b" options:0 error:nil];
        NSTextCheckingResult *m = [rx firstMatchInString:lineStr options:0 range:NSMakeRange(0, lineStr.length)];
        if (m) {
            CGFloat sx = edX + kGutterW + 8 + (m.range.location * [self charWidth]) - 11;
            if (p.x >= sx - 2 && p.x <= sx + 12) {
                unsigned int val = 0;
                [[NSScanner scannerWithString:[lineStr substringWithRange:[m rangeAtIndex:2]]] scanHexInt:&val];
                [self openColorPickerForLine:(int32_t)clickedLine range:m.range prefix:[lineStr substringWithRange:[m rangeAtIndex:1]] currentColor:colorFromRGB((int32_t)val)];
                return;
            }
        }
        int32_t pos = [self bufferPosFromPoint:p edX:edX];
        dit_f26(tab.buf, pos); dit_f32(tab.sel);
        self.draggingSelection = YES; self.dragAnchor = pos; self.cursorVisible = YES;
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

- (void)mouseUp:(NSEvent *)event { self.draggingSelection = NO; }

- (void)drawEditorPane:(DitTab *)tab x:(CGFloat)px y:(CGFloat)py w:(CGFloat)pw h:(CGFloat)ph isPrimary:(BOOL)isPrimary mode:(int32_t)mode {
    NSColor *fgColor      = colorFromRGB(dit_f71(mode));
    NSColor *activeLineBg = colorFromRGB(dit_f74(mode));
    NSColor *accentColor  = colorFromRGB(dit_f75(mode));
    NSColor *gutterFg     = colorFromRGB(dit_f76(mode));
    NSColor *selBg        = mode == 0 ? colorFromRGB(0x264F78) : colorFromRGB(0xADD6FF);
    NSColor *findBg       = colorFromRGB(0x515C6A);
    NSFont *codeFont      = [self codeFont];
    CGFloat charW         = [self charWidth];

    int32_t totalLines = dit_f20(tab.buf);
    int32_t curLine    = dit_f24(tab.buf);
    int32_t curCol     = dit_f25(tab.buf);
    BOOL hasSel        = isPrimary && (dit_f33(tab.sel) != 0);
    int32_t selStart   = hasSel ? dit_f34(tab.sel) : -1;
    int32_t selEnd     = hasSel ? dit_f35(tab.sel) : -1;
    NSInteger startL   = isPrimary ? self.scrollLine : 0;
    NSInteger visLines = MAX(1, (NSInteger)(ph / kLineH));
    NSInteger row = 0;
    NSInteger maxCols = MAX(20, (NSInteger)((pw - kGutterW - 18) / MAX(1.0, charW)));

    for (int32_t li = (int32_t)startL; li < totalLines && row < visLines; li++) {
        CGFloat y = py + row * kLineH;
        if (isPrimary && li == curLine) {
            [activeLineBg setFill];
            NSRectFill(NSMakeRect(px, y, pw, kLineH));
        }
        NSString *ln = [NSString stringWithFormat:@"%3d", li + 1];
        [ln drawAtPoint:NSMakePoint(px + 8, y + 2)
         withAttributes:@{NSFontAttributeName: codeFont, NSForegroundColorAttributeName: (isPrimary && li == curLine) ? fgColor : gutterFg}];

        // Inline Git Diff Gutter bar (added=green, modified=blue)
        if ([tab.gitAddedLines containsObject:@(li)]) {
            [colorFromRGB(0x587C0C) setFill];
            NSRectFill(NSMakeRect(px + 2, y + 1, 3.0, kLineH - 2));
        } else if ([tab.gitModLines containsObject:@(li)]) {
            [colorFromRGB(0x0C7D9D) setFill];
            NSRectFill(NSMakeRect(px + 2, y + 1, 3.0, kLineH - 2));
        }

        // Pure-Dit code folding chevron (dit_f191 / dit_f193)
        int32_t lstart = dit_f21(tab.buf, li), lend = dit_f22(tab.buf, li);
        // Subtle vertical indent guides (every tabSize columns)
        if (lstart < lend) {
            int32_t lead = 0;
            while (lstart + lead < lend && dit_f19(tab.buf, lstart + lead) == ' ') lead++;
            [colorFromRGB(mode == 0 ? 0x2F2F33 : 0xE0E0E0) setFill];
            for (int32_t gi = (int32_t)self.tabSize; gi < lead; gi += (int32_t)self.tabSize) {
                NSRectFill(NSMakeRect(px + kGutterW + 8 + gi * charW, y, 1.0, kLineH));
            }
        }
        int32_t ch0 = (lstart < lend) ? dit_f19(tab.buf, lstart) : 0;
        int32_t ch1 = (lstart + 1 < lend) ? dit_f19(tab.buf, lstart + 1) : 0;
        if (dit_f193(ch0, ch1)) {
            NSString *chev = dit_f191(tab.fold, li) ? @"▸" : @"▾";
            [chev drawAtPoint:NSMakePoint(px + 38, y + 2) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:10.5], NSForegroundColorAttributeName: gutterFg}];
        }

        int32_t ls = dit_f21(tab.buf, li), le = dit_f22(tab.buf, li);
        BOOL inComment = NO, inString = NO;
        int32_t brDepth = 0;
        CGFloat cx = px + kGutterW + 8;
        NSInteger colOnRow = 0;
        for (int32_t p = ls; p < le; p++) {
            if (self.wordWrap && colOnRow >= maxCols) {
                row++;
                if (row >= visLines) break;
                y = py + row * kLineH;
                cx = px + kGutterW + 8;
                colOnRow = 0;
            } else if (!self.wordWrap && cx > px + pw - 8) {
                break;
            }
            if (hasSel && p >= selStart && p < selEnd) {
                [selBg setFill]; NSRectFill(NSMakeRect(cx, y, charW + 0.5, kLineH));
            } else if (isPrimary && self.findOpen && self.findQuery.length > 0) {
                for (NSNumber *mn in self.findMatches) {
                    int32_t mp = mn.intValue;
                    if (p >= mp && p < mp + (int32_t)self.findQuery.length) {
                        [findBg setFill]; NSRectFill(NSMakeRect(cx, y, charW + 0.5, kLineH)); break;
                    }
                }
            }
            int32_t ch = dit_f19(tab.buf, p);
            if (ch < 0) break;
            if (!inString && (ch == ';' || ch == '#')) inComment = YES;
            NSColor *cc;
            if (inComment) {
                cc = colorFromRGB(dit_f59(4));
            } else if (inString) {
                cc = colorFromRGB(dit_f59(3));
            } else if (dit_f194(ch)) {
                cc = colorFromRGB(dit_f196(brDepth++));
            } else if (dit_f195(ch)) {
                if (brDepth > 0) brDepth--;
                cc = colorFromRGB(dit_f196(brDepth));
            } else {
                cc = (mode == 0) ? colorFromRGB(dit_f59(dit_f58(ch))) : fgColor;
            }
            if (inString && ch == '"') inString = NO;
            else if (!inComment && ch == '"') inString = YES;
            NSString *disp = (self.renderWhitespace && ch == ' ') ? @"·" : [NSString stringWithFormat:@"%c", (char)ch];
            NSColor *dc = (self.renderWhitespace && ch == ' ') ? [gutterFg colorWithAlphaComponent:0.55] : cc;
            [disp drawAtPoint:NSMakePoint(cx, y + 2) withAttributes:@{NSFontAttributeName: codeFont, NSForegroundColorAttributeName: dc}];
            cx += charW;
            colOnRow++;
        }
        // Subtle Inlay Hint for Dit function effect badges
        if (ch0 == 'f' && isdigit(ch1) && cx < px + pw - 64) {
            NSMutableString *sig = [NSMutableString string];
            for (int32_t sp = ls; sp < le && sig.length < 28; sp++) [sig appendFormat:@"%c", (char)dit_f19(tab.buf, sp)];
            NSString *hint = [sig containsString:@"@i"] ? @"stdio" : ([sig containsString:@"@f"] ? @"fs" : ([sig containsString:@"@n"] ? @"net" : ([sig containsString:@"@t"] ? @"clock" : @"pure")));
            CGFloat hx = cx + 10;
            drawRoundedBox(NSMakeRect(hx, y + 3, 38, 15), 4, colorFromRGB(0x2B2B30), nil);
            [hint drawAtPoint:NSMakePoint(hx + 6, y + 4) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:9.5], NSForegroundColorAttributeName: gutterFg}];
        }
        // Inline Color Picker Swatch for #RRGGBB or 0xRRGGBB literals
        NSMutableString *lineStr = [NSMutableString string];
        for (int32_t p = ls; p < le; p++) [lineStr appendFormat:@"%c", (char)dit_f19(tab.buf, p)];
        NSRegularExpression *rx = [NSRegularExpression regularExpressionWithPattern:@"(?:0x|#)([0-9A-Fa-f]{6})\\b" options:0 error:nil];
        NSTextCheckingResult *m = [rx firstMatchInString:lineStr options:0 range:NSMakeRange(0, lineStr.length)];
        if (m) {
            unsigned int val = 0;
            [[NSScanner scannerWithString:[lineStr substringWithRange:[m rangeAtIndex:1]]] scanHexInt:&val];
            CGFloat sx = px + kGutterW + 8 + (m.range.location * charW) - 11;
            drawRoundedBox(NSMakeRect(MAX(px + kGutterW + 1, sx), y + 5, 9, 9), 2, colorFromRGB((int32_t)val), [NSColor colorWithWhite:1 alpha:0.35]);
        }
        if (isPrimary && self.cursorVisible && li == curLine) {
            [accentColor setFill];
            NSRectFill(NSMakeRect(px + kGutterW + 8 + curCol * charW, y + 1, 2.0, kLineH - 2));
        }
        if (isPrimary && self.cursorVisible && self.extraCursors.count > 0) {
            for (NSNumber *cn in self.extraCursors) {
                int32_t cp = cn.intValue;
                if (cp >= ls && cp <= le) {
                    [accentColor setFill];
                    NSRectFill(NSMakeRect(px + kGutterW + 8 + (cp - ls) * charW, y + 1, 2.0, kLineH - 2));
                }
            }
        }
        row++;
        // Pure-Dit Code Folding: skip child lines while this header is folded
        if (dit_f193(ch0, ch1) && dit_f191(tab.fold, li)) {
            int32_t nxt = li + 1;
            while (nxt < totalLines) {
                int32_t ns = dit_f21(tab.buf, nxt), ne = dit_f22(tab.buf, nxt);
                int32_t nc0 = (ns < ne) ? dit_f19(tab.buf, ns) : 0;
                int32_t nc1 = (ns + 1 < ne) ? dit_f19(tab.buf, ns + 1) : 0;
                if (dit_f193(nc0, nc1)) break;
                nxt++;
            }
            li = nxt - 1;
        }
    }
}

- (void)drawRect:(NSRect)dirtyRect {
    DitTab *tab = [self activeTab];
    if (!tab) return;

    CGFloat W = self.bounds.size.width;
    CGFloat H = self.bounds.size.height;
    int32_t mode = dit_f82(tab.ed);
    int32_t sidebarOpen = self.zenMode ? 0 : dit_f83(tab.ed);
    CGFloat actW = self.zenMode ? 0 : kActivityW;
    CGFloat edX = actW + (sidebarOpen ? kSidebarW : 0);
    CGFloat bottomH = self.zenMode ? 0 : (kStatusH + (self.panelOpen ? kPanelH : 0));
    CGFloat topChromeH = self.zenMode ? 12 : (kTabH + kCrumbH);
    CGFloat mmW = (self.zenMode || !self.showMinimap) ? 0 : kMinimapW;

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
    NSFont *monoSm   = [NSFont fontWithName:@"Menlo" size:11.5] ?: uiFont;

    [bgColor setFill]; NSRectFill(self.bounds);

    // Activity Bar (crisp vector icons + hover & active pill)
    if (!self.zenMode) {
        [activityBg setFill];
        NSRectFill(NSMakeRect(0, 0, kActivityW, H - kStatusH));
        [borderColor setFill];
        NSRectFill(NSMakeRect(kActivityW - 1, 0, 1, H - kStatusH));

        NSColor *icDim = [NSColor colorWithWhite:0.62 alpha:1.0];
        NSColor *icBright = [NSColor colorWithWhite:0.96 alpha:1.0];
        CGFloat ys[8] = {14, 60, 106, 152, 198, 244, 290, 336};
        for (int i = 0; i < 8; i++) {
            NSRect box = NSMakeRect(6, ys[i], kActivityW - 12, 38);
            BOOL hovered = NSPointInRect(self.hoverPoint, box);
            BOOL active = (sidebarOpen && i < 4 && self.sidebarMode == i);
            if (active || hovered) {
                NSColor *bg = active ? colorFromRGB(0x37373D) : colorFromRGB(0x323234);
                drawRoundedBox(box, 8, bg, nil);
            }
            if (active) {
                [accentColor setFill];
                drawRoundedBox(NSMakeRect(0, ys[i] + 7, 3, 24), 1.5, accentColor, nil);
            }
        }
        drawIconFiles(NSMakePoint(17, 24), (sidebarOpen && self.sidebarMode == 0) ? icBright : icDim);
        drawIconSearch(NSMakePoint(17, 70), (sidebarOpen && self.sidebarMode == 1) ? icBright : icDim);
        drawIconGit(NSMakePoint(17, 116), (sidebarOpen && self.sidebarMode == 2) ? icBright : icDim);
        drawIconExtensions(NSMakePoint(17, 162), (sidebarOpen && self.sidebarMode == 3) ? icBright : icDim);
        drawIconBolt(NSMakePoint(17, 208), icDim);
        drawIconPalette(NSMakePoint(17, 254), icDim);
        drawIconTheme(NSMakePoint(17, 300), icDim);
        drawIconPlay(NSMakePoint(17, 346), colorFromRGB(0x4EC9B0));
    }

    // Sidebar
    if (sidebarOpen) {
        [sidebarColor setFill]; NSRectFill(NSMakeRect(kActivityW, 0, kSidebarW, H - kStatusH));
        [borderColor setFill]; NSRectFill(NSMakeRect(kActivityW + kSidebarW - 1, 0, 1, H - kStatusH));

        if (self.sidebarMode == 0) {
            [@"EXPLORER" drawAtPoint:NSMakePoint(kActivityW + 14, 11) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: gutterFg}];
            NSColor *actIc = colorFromRGB(0xCCCCCC);
            drawIconPlus(NSMakePoint(kActivityW + 128, 12), actIc);
            drawIconPencil(NSMakePoint(kActivityW + 154, 12), actIc);
            drawIconTrash(NSMakePoint(kActivityW + 180, 12), actIc);
            drawIconFolder(NSMakePoint(kActivityW + 206, 12), actIc);
            CGFloat fy = 36;
            CGFloat fileListMaxY = MAX(180, (H - kStatusH) * 0.54);
            for (NSString *rel in self.explorerFiles) {
                if (fy > fileListMaxY - 22) break;
                NSString *fullPath = [self.workspaceDir stringByAppendingPathComponent:rel];
                BOOL act = tab.path && [tab.path isEqualToString:fullPath];
                NSRect rowR = NSMakeRect(kActivityW + 6, fy, kSidebarW - 13, 22);
                BOOL hov = NSPointInRect(self.hoverPoint, rowR);
                if (act) drawRoundedBox(rowR, 5, activeLineBg, nil);
                else if (hov) drawRoundedBox(rowR, 5, colorFromRGB(0x2E2E30), nil);
                [fileBadgeColor(rel) setFill];
                [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(kActivityW + 14, fy + 8, 6, 6)] fill];
                [rel drawAtPoint:NSMakePoint(kActivityW + 26, fy + 3) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: act ? fgColor : gutterFg}];
                fy += 23;
            }
            // Outline View (symbols f<id>)
            CGFloat oy = fileListMaxY + 6;
            [borderColor setFill]; NSRectFill(NSMakeRect(kActivityW, oy - 4, kSidebarW - 1, 1));
            [@"OUTLINE" drawAtPoint:NSMakePoint(kActivityW + 12, oy) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: gutterFg}];
            oy += 18;
            NSArray<NSDictionary *> *syms = [self extractOutlineForTab:tab];
            for (NSDictionary *sym in syms) {
                if (oy > H - kStatusH - 86) break;
                [[NSString stringWithFormat:@"ƒ %@ :%@", sym[@"name"], sym[@"line"]] drawAtPoint:NSMakePoint(kActivityW + 12, oy) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: colorFromRGB(0xDCDCAA)}];
                oy += 17;
            }
            // Local History / Timeline
            CGFloat hy = MAX(oy + 8, H - kStatusH - 76);
            [borderColor setFill]; NSRectFill(NSMakeRect(kActivityW, hy - 4, kSidebarW - 1, 1));
            [[NSString stringWithFormat:@"TIMELINE (%lu)", (unsigned long)self.historyEntries.count] drawAtPoint:NSMakePoint(kActivityW + 12, hy) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: gutterFg}];
            hy += 18;
            for (NSInteger hi = 0; hi < MIN(3, (NSInteger)self.historyEntries.count); hi++) {
                [self.historyEntries[hi] drawAtPoint:NSMakePoint(kActivityW + 12, hy) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: gutterFg}];
                hy += 16;
            }
        } else if (self.sidebarMode == 1) {
            [@"SEARCH" drawAtPoint:NSMakePoint(kActivityW + 12, 10) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: gutterFg}];
            [bgColor setFill]; NSRectFill(NSMakeRect(kActivityW + 10, 32, kSidebarW - 20, 26));
            if (self.wsSearchFocused) { [accentColor setFill]; NSRectFill(NSMakeRect(kActivityW + 10, 57, kSidebarW - 20, 1.5)); }
            NSString *qt = self.wsQuery.length > 0 ? self.wsQuery : @"Click & type to search...";
            [qt drawAtPoint:NSMakePoint(kActivityW + 16, 37) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: self.wsQuery.length > 0 ? fgColor : gutterFg}];
            CGFloat ry = 66;
            for (NSDictionary *r in self.wsResults) {
                if (ry > H - kStatusH - 34) break;
                [[NSString stringWithFormat:@"%@:%ld", r[@"file"], (long)[r[@"line"] integerValue] + 1] drawAtPoint:NSMakePoint(kActivityW + 12, ry) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x4EC9B0)}];
                [r[@"text"] drawInRect:NSMakeRect(kActivityW + 12, ry + 14, kSidebarW - 24, 16) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: gutterFg}];
                ry += 34;
            }
        } else if (self.sidebarMode == 2) {
            [@"SOURCE CONTROL" drawAtPoint:NSMakePoint(kActivityW + 12, 10) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: gutterFg}];
            drawRoundedBox(NSMakeRect(kActivityW + 12, 30, kSidebarW - 24, 26), 6, statusColor, nil);
            [@"Commit All Changes" drawAtPoint:NSMakePoint(kActivityW + 56, 36) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: [NSColor whiteColor]}];
            CGFloat gy = 64;
            if (self.gitChanges.count == 0) {
                [@"Working tree clean." drawAtPoint:NSMakePoint(kActivityW + 12, gy) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: gutterFg}];
            } else {
                for (NSString *ch in self.gitChanges) {
                    if (gy > H - kStatusH - 22) break;
                    [ch drawAtPoint:NSMakePoint(kActivityW + 12, gy + 3) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: colorFromRGB(0xDCDCAA)}];
                    gy += 22;
                }
            }
        } else {
            [@"PLUGINS & MCP" drawAtPoint:NSMakePoint(kActivityW + 12, 10) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: gutterFg}];
            drawRoundedBox(NSMakeRect(kActivityW + 12, 30, kSidebarW - 24, 26), 6, statusColor, nil);
            [@"Open .diteditor.json" drawAtPoint:NSMakePoint(kActivityW + 52, 36) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: [NSColor whiteColor]}];
            CGFloat py = 66;
            for (NSString *pl in self.plugins) {
                [[NSString stringWithFormat:@"▶ %@", pl] drawAtPoint:NSMakePoint(kActivityW + 12, py + 2) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: colorFromRGB(0x4EC9B0)}];
                py += 26;
            }
            if (self.plugins.count == 0) {
                [@"No .dylib plugins found." drawAtPoint:NSMakePoint(kActivityW + 12, py) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: gutterFg}];
            }
            [[NSString stringWithFormat:@"Profile: %@\nMCP: dit-mcp ready", self.profileName] drawInRect:NSMakeRect(kActivityW + 12, py + 20, kSidebarW - 24, 42) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: gutterFg}];
        }
    }

    // Tab bar (clean file dots, active top accent, crisp close x)
    if (!self.zenMode) {
        [sidebarColor setFill]; NSRectFill(NSMakeRect(edX, 0, W - edX, kTabH));
        int32_t activeIdx = dit_f102(self.tabMgr);
        CGFloat tx = edX;
        for (NSUInteger i = 0; i < self.tabs.count; i++) {
            DitTab *t = self.tabs[i];
            BOOL act = ((int32_t)i == activeIdx);
            NSRect tr = NSMakeRect(tx, 0, kTabW, kTabH);
            BOOL hov = NSPointInRect(self.hoverPoint, tr);
            [(act ? bgColor : (hov ? colorFromRGB(0x2D2D30) : sidebarColor)) setFill];
            NSRectFill(tr);
            if (act) { [accentColor setFill]; NSRectFill(NSMakeRect(tx, 0, kTabW, 2.5)); }
            [borderColor setFill]; NSRectFill(NSMakeRect(tx + kTabW - 1, 0, 1, kTabH));
            [fileBadgeColor(t.title ?: @"") setFill];
            [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(tx + 12, 16, 6.5, 6.5)] fill];
            NSString *lbl = [NSString stringWithFormat:@"%@%@%@", t.pinned ? @"• " : @"", t.title ?: @"", dit_f81(t.ed) ? @"  ●" : @""];
            [lbl drawAtPoint:NSMakePoint(tx + 24, 11) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: act ? fgColor : gutterFg}];
            if (self.tabs.count > 1 && (act || hov)) {
                [@"×" drawAtPoint:NSMakePoint(tx + kTabW - 19, 10) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:14.0], NSForegroundColorAttributeName: gutterFg}];
            }
            tx += kTabW;
        }
        [borderColor setFill]; NSRectFill(NSMakeRect(edX, kTabH - 1, W - edX, 1));
        if (tx + 28 < W) {
            drawIconPlus(NSMakePoint(tx + 10, 13), gutterFg);
        }

    // Breadcrumb + Command Center pill
    NSString *crumb = [NSString stringWithFormat:@"DitEditor  ›  %@%@", tab.title, self.splitEnabled ? @"   [Split View — Cmd+\\]" : @""];
    [crumb drawAtPoint:NSMakePoint(edX + 14, kTabH + 6) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: gutterFg}];
    drawRoundedBox(NSMakeRect(W / 2 - 135, kTabH + 4, 270, 20), 6, sidebarColor, colorFromRGB(0x3F3F44));
    [@"Search files & commands...  Cmd+P" drawAtPoint:NSMakePoint(W / 2 - 102, kTabH + 7) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:11.0], NSForegroundColorAttributeName: gutterFg}];
    [borderColor setFill]; NSRectFill(NSMakeRect(edX, kTabH + kCrumbH - 1, W - edX, 1));
    }

    // Editor pane(s) driven by pure-Dit dit_f115 layout_pane_w (+ Centered Layout / Markdown Preview)
    CGFloat edTop = topChromeH + 6;
    CGFloat edH = H - edTop - bottomH;
    CGFloat edRight = W - mmW;
    CGFloat totalEdW = MAX(100, edRight - edX);
    if (self.mdPreviewOpen) {
        CGFloat paneW = totalEdW / 2.0;
        [self drawEditorPane:tab x:edX y:edTop w:paneW h:edH isPrimary:YES mode:mode];
        [borderColor setFill]; NSRectFill(NSMakeRect(edX + paneW, topChromeH, 1, edH + 6));
        CGFloat mx = edX + paneW + 18, my = edTop + 4;
        [@"MARKDOWN PREVIEW  (Cmd+Shift+V)" drawAtPoint:NSMakePoint(mx, my) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: accentColor}];
        my += 22;
        NSString *mdText = [self bufferText:tab.buf];
        BOOL inFence = NO;
        for (NSString *ml in [mdText componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
            if (my > H - bottomH - 18) break;
            if ([ml hasPrefix:@"```"]) {
                inFence = !inFence;
                my += 8;
                continue;
            }
            if (inFence) {
                drawRoundedBox(NSMakeRect(mx - 4, my - 1, paneW - 36, 17), 3, colorFromRGB(0x252526), nil);
                [ml drawAtPoint:NSMakePoint(mx + 4, my) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: colorFromRGB(0x9CDCFE)}];
                my += 17;
            } else if ([ml hasPrefix:@"---"]) {
                [borderColor setFill]; NSRectFill(NSMakeRect(mx, my + 8, paneW - 44, 1)); my += 16;
            } else if ([ml hasPrefix:@"> "]) {
                [accentColor setFill]; NSRectFill(NSMakeRect(mx, my + 1, 3, 15));
                [[ml substringFromIndex:2] drawAtPoint:NSMakePoint(mx + 10, my) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: gutterFg}]; my += 19;
            } else if ([ml hasPrefix:@"### "]) {
                [[ml substringFromIndex:4] drawAtPoint:NSMakePoint(mx, my) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:14 weight:NSFontWeightSemibold], NSForegroundColorAttributeName: colorFromRGB(0x4EC9B0)}]; my += 22;
            } else if ([ml hasPrefix:@"## "]) {
                [[ml substringFromIndex:3] drawAtPoint:NSMakePoint(mx, my) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:16 weight:NSFontWeightSemibold], NSForegroundColorAttributeName: fgColor}]; my += 24;
            } else if ([ml hasPrefix:@"# "]) {
                [[ml substringFromIndex:2] drawAtPoint:NSMakePoint(mx, my) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:20 weight:NSFontWeightBold], NSForegroundColorAttributeName: fgColor}]; my += 30;
            } else if ([ml hasPrefix:@"- "] || [ml hasPrefix:@"* "]) {
                [[@"• " stringByAppendingString:[ml substringFromIndex:2]] drawAtPoint:NSMakePoint(mx + 8, my) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: fgColor}]; my += 18;
            } else {
                [ml drawAtPoint:NSMakePoint(mx, my) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: gutterFg}]; my += 18;
            }
        }
    } else if (self.splitEnabled && self.tabs.count >= 2) {
        CGFloat paneW = totalEdW / 2.0;
        [self drawEditorPane:tab x:edX y:edTop w:paneW h:edH isPrimary:YES mode:mode];
        [borderColor setFill]; NSRectFill(NSMakeRect(edX + paneW, kTabH + kCrumbH, 1, edH + 6));
        [self drawEditorPane:[self secondaryTab] x:edX + paneW + 1 y:edTop w:paneW - 1 h:edH isPrimary:NO mode:mode];
    } else if (self.centeredLayout && totalEdW > 640) {
        CGFloat cw = MIN(760, totalEdW - 120);
        [self drawEditorPane:tab x:edX + (totalEdW - cw) / 2.0 y:edTop w:cw h:edH isPrimary:YES mode:mode];
    } else {
        [self drawEditorPane:tab x:edX y:edTop w:totalEdW h:edH isPrimary:YES mode:mode];
    }

    // Sticky Scroll header (when scrolled down)
    self.stickyScrollTargetLine = -1;
    if (!self.zenMode && self.scrollLine > 0) {
        for (int32_t li = (int32_t)self.scrollLine; li >= 0; li--) {
            int32_t ls = dit_f21(tab.buf, li), le = dit_f22(tab.buf, li);
            if (le > ls && dit_f19(tab.buf, ls) == 'f' && isdigit(dit_f19(tab.buf, ls + 1))) {
                self.stickyScrollTargetLine = li;
                NSMutableString *hdr = [NSMutableString string];
                for (int32_t p = ls; p < le && hdr.length < 72; p++) [hdr appendFormat:@"%c", (char)dit_f19(tab.buf, p)];
                [sidebarColor setFill]; NSRectFill(NSMakeRect(edX, kTabH + kCrumbH, totalEdW, 20));
                [borderColor setFill]; NSRectFill(NSMakeRect(edX, kTabH + kCrumbH + 19, totalEdW, 1));
                [hdr drawAtPoint:NSMakePoint(edX + kGutterW + 8, kTabH + kCrumbH + 2) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
                break;
            }
        }
    }

    // Sticky Scroll header (when scrolled down)
    self.stickyScrollTargetLine = -1;
    if (!self.zenMode && self.scrollLine > 0) {
        for (int32_t li = (int32_t)self.scrollLine; li >= 0; li--) {
            int32_t ls = dit_f21(tab.buf, li), le = dit_f22(tab.buf, li);
            if (le > ls && dit_f19(tab.buf, ls) == 'f' && isdigit(dit_f19(tab.buf, ls + 1))) {
                self.stickyScrollTargetLine = li;
                NSMutableString *hdr = [NSMutableString string];
                for (int32_t p = ls; p < le && hdr.length < 72; p++) [hdr appendFormat:@"%c", (char)dit_f19(tab.buf, p)];
                [sidebarColor setFill]; NSRectFill(NSMakeRect(edX, kTabH + kCrumbH, totalEdW, 20));
                [borderColor setFill]; NSRectFill(NSMakeRect(edX, kTabH + kCrumbH + 19, totalEdW, 1));
                [hdr drawAtPoint:NSMakePoint(edX + kGutterW + 8, kTabH + kCrumbH + 2) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
                break;
            }
        }
    }

    // Minimap
    if (!self.zenMode && self.showMinimap) {
    [bgColor setFill]; NSRectFill(NSMakeRect(edRight, kTabH + kCrumbH, kMinimapW, H - bottomH - kTabH - kCrumbH));
    [borderColor setFill]; NSRectFill(NSMakeRect(edRight, kTabH + kCrumbH, 1, H - bottomH - kTabH - kCrumbH));
    CGFloat mmY = edTop;
    int32_t totalLines = dit_f20(tab.buf);
    for (int32_t li = 0; li < totalLines && mmY < H - bottomH - 4; li++) {
        int32_t ls = dit_f21(tab.buf, li), le = dit_f22(tab.buf, li);
        CGFloat bw = MIN(kMinimapW - 14, (le - ls) * 1.15);
        if (bw > 2) {
            int32_t fc = dit_f19(tab.buf, ls);
            NSColor *mc = (fc == ';' || fc == '#') ? colorFromRGB(dit_f59(4)) : colorFromRGB(dit_f59(1));
            [[mc colorWithAlphaComponent:0.55] setFill];
            NSRectFill(NSMakeRect(edRight + 7, mmY, bw, 2.2));
        }
        mmY += 4.0;
    }
    }

    // Find & Replace Bar (Cmd+F / Cmd+H)
    if (self.findOpen) {
        CGFloat fw = 320, fh = 60;
        NSRect fr = NSMakeRect(edRight - fw - 12, kTabH + kCrumbH + 6, fw, fh);
        [sidebarColor setFill]; NSRectFill(fr);
        [accentColor setFill]; NSRectFill(NSMakeRect(fr.origin.x, fr.origin.y, fw, 1.5));
        NSString *mInfo = self.findRegexInvalid ? @"ERR" : (self.findMatches.count > 0 ? [NSString stringWithFormat:@"%ld/%lu", (long)(self.findCurrent % (NSInteger)self.findMatches.count) + 1, (unsigned long)self.findMatches.count] : @"0/0");
        [[NSString stringWithFormat:@"Find: %@%@", self.findQuery, !self.replaceFocus ? @"_" : @""] drawAtPoint:NSMakePoint(fr.origin.x + 10, fr.origin.y + 8) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
        drawRoundedBox(NSMakeRect(fr.origin.x + fw - 74, fr.origin.y + 6, 24, 18), 4, self.findRegex ? statusColor : bgColor, borderColor);
        [@".*" drawAtPoint:NSMakePoint(fr.origin.x + fw - 68, fr.origin.y + 7) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: self.findRegex ? [NSColor whiteColor] : gutterFg}];
        [mInfo drawAtPoint:NSMakePoint(fr.origin.x + fw - 44, fr.origin.y + 8) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: self.findRegexInvalid ? colorFromRGB(0xF48771) : gutterFg}];
        [[NSString stringWithFormat:@"Repl: %@%@", self.replaceQuery, self.replaceFocus ? @"_" : @""] drawAtPoint:NSMakePoint(fr.origin.x + 10, fr.origin.y + 34) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
        drawRoundedBox(NSMakeRect(fr.origin.x + fw - 76, fr.origin.y + 31, 68, 20), 4, statusColor, nil);
        [@"Replace All" drawAtPoint:NSMakePoint(fr.origin.x + fw - 70, fr.origin.y + 34) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:10.0 weight:NSFontWeightSemibold], NSForegroundColorAttributeName: [NSColor whiteColor]}];
    }

    // Bottom panel (TERMINAL, PROBLEMS, OUTPUT, DEBUG, TASKS/KANBAN, MERGE, AI)
    if (self.panelOpen && !self.zenMode) {
        CGFloat py = H - bottomH;
        if (self.panelTab == 0) {
            self.termInput.hidden = NO;
            self.termInput.frame = NSMakeRect(edX + 12, py + kPanelH - 28, W - edX - 24, 22);
        } else {
            self.termInput.hidden = YES;
        }
        [bgColor setFill]; NSRectFill(NSMakeRect(edX, py, W - edX, kPanelH));
        [borderColor setFill]; NSRectFill(NSMakeRect(edX, py, W - edX, 1));
        NSArray<NSString *> *ptabs = @[@"TERMINAL", @"PROBLEMS", @"OUTPUT", @"DEBUG", @"TASKS", @"MERGE", @"AI"];
        NSArray<NSNumber *> *pwidths = @[@82, @82, @72, @62, @64, @66, @48];
        CGFloat ptx = edX + 14;
        for (NSInteger i = 0; i < (NSInteger)ptabs.count; i++) {
            BOOL act = (self.panelTab == i);
            CGFloat tw = [pwidths[i] doubleValue];
            [ptabs[i] drawAtPoint:NSMakePoint(ptx, py + 7) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: act ? fgColor : gutterFg}];
            if (act) { [accentColor setFill]; NSRectFill(NSMakeRect(ptx, py + 24, MAX(22, tw - 20), 1.5)); }
            ptx += tw;
        }
        // Clean pill buttons in panel header
        drawRoundedBox(NSMakeRect(W - 262, py + 4, 72, 20), 5, colorFromRGB(0x2D3A2F), colorFromRGB(0x4E6E52));
        [@"Tests" drawAtPoint:NSMakePoint(W - 242, py + 7) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0xB5CEA8)}];
        drawRoundedBox(NSMakeRect(W - 182, py + 4, 82, 20), 5, colorFromRGB(0x333336), colorFromRGB(0x4A4A4F));
        [@"Run Cmd" drawAtPoint:NSMakePoint(W - 166, py + 7) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0xDCDCAA)}];
        drawRoundedBox(NSMakeRect(W - 94, py + 4, 84, 20), 5, colorFromRGB(0x1E3D3A), colorFromRGB(0x4EC9B0));
        [@"Run Check" drawAtPoint:NSMakePoint(W - 81, py + 7) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x4EC9B0)}];

        if (self.panelTab == 3) {
            // DEBUG panel (src/debug.dt: f155..f162)
            drawRoundedBox(NSMakeRect(edX + 14, py + 34, 72, 22), 5, colorFromRGB(0x3C2324), colorFromRGB(0xF48771));
            [@"+ BP" drawAtPoint:NSMakePoint(edX + 34, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0xF48771)}];
            drawRoundedBox(NSMakeRect(edX + 94, py + 34, 68, 22), 5, colorFromRGB(0x2A3544), colorFromRGB(0x4FC1FF));
            [@"Step" drawAtPoint:NSMakePoint(edX + 114, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x4FC1FF)}];
            drawRoundedBox(NSMakeRect(edX + 170, py + 34, 84, 22), 5, colorFromRGB(0x243B2B), colorFromRGB(0x89D185));
            [@"Continue" drawAtPoint:NSMakePoint(edX + 184, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x89D185)}];
            drawRoundedBox(NSMakeRect(edX + 262, py + 34, 62, 22), 5, colorFromRGB(0x333336), colorFromRGB(0x6E6E73));
            [@"Stop" drawAtPoint:NSMakePoint(edX + 279, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: fgColor}];

            int32_t dst = dit_f156(self.dbgState);
            NSString *stLabel = (dst == 1) ? @"RUNNING" : (dst == 2 ? @"PAUSED" : (dst == 3 ? @"STEPPING" : @"STOPPED"));
            int32_t bpCount = dit_f161(self.dbgState);
            NSMutableString *dbgText = [NSMutableString stringWithFormat:@"State: %@   |   Breakpoints: %d   |   Pure-Dit engine: src/debug.dt\n", stLabel, bpCount];
            if (self.debugBreakpoints.count == 0) {
                [dbgText appendString:@"  No breakpoints yet. Click '+ BP' to toggle a breakpoint at the current cursor line."];
            } else {
                for (NSDictionary *bp in self.debugBreakpoints) {
                    [dbgText appendFormat:@"  ● %@:%@ (%@)\n", bp[@"file"], bp[@"line"], bp[@"kind"]];
                }
            }
            [dbgText drawInRect:NSMakeRect(edX + 14, py + 64, W - edX - 28, kPanelH - 72) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
        } else if (self.panelTab == 4) {
            // TASKS + Interactive 3-Column Kanban Board (src/tasks.dt + src/kanban.dt)
            int32_t terr = dit_f166(self.tasksState), twarn = dit_f167(self.tasksState);
            NSString *hdr = [NSString stringWithFormat:@"Kanban Board (click any card to move: TODO → IN PROGRESS → DONE)   |   Errors: %d  Warnings: %d", terr, twarn];
            [hdr drawAtPoint:NSMakePoint(edX + 14, py + 36) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: gutterFg}];
            drawRoundedBox(NSMakeRect(W - 96, py + 32, 82, 20), 5, colorFromRGB(0x1E354A), colorFromRGB(0x4FC1FF));
            [@"+ Card" drawAtPoint:NSMakePoint(W - 76, py + 35) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x4FC1FF)}];

            [self.kanbanHitBoxes removeAllObjects];
            NSArray<NSString *> *colNames = @[@"TODO", @"IN PROGRESS", @"DONE"];
            NSArray<NSColor *> *colColors = @[colorFromRGB(0x4FC1FF), colorFromRGB(0xDCDCAA), colorFromRGB(0x89D185)];
            CGFloat availW = MAX(240, W - edX - 28);
            CGFloat gap = 10.0;
            CGFloat colW = (availW - gap * 2.0) / 3.0;
            CGFloat colY = py + 58;
            CGFloat colH = kPanelH - 66;
            for (NSInteger c = 0; c < 3; c++) {
                CGFloat cx = edX + 14 + c * (colW + gap);
                drawRoundedBox(NSMakeRect(cx, colY, colW, colH), 6, colorFromRGB(0x232326), borderColor);
                NSRect barR = NSMakeRect(cx, colY, colW, 2);
                [colColors[c] setFill]; NSRectFill(barR);
                NSInteger cCount = 0;
                for (NSDictionary *cd in self.kanbanCards) {
                    if ([cd[@"col"] integerValue] == c) cCount++;
                }
                NSString *ctitle = [NSString stringWithFormat:@"%@ (%ld)", colNames[c], (long)cCount];
                [ctitle drawAtPoint:NSMakePoint(cx + 8, colY + 6) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colColors[c]}];
                CGFloat cardY = colY + 24;
                for (NSInteger idx = 0; idx < (NSInteger)self.kanbanCards.count; idx++) {
                    NSDictionary *cd = self.kanbanCards[idx];
                    if ([cd[@"col"] integerValue] != c) continue;
                    if (cardY + 20 > colY + colH - 4) break;
                    NSRect cardRect = NSMakeRect(cx + 6, cardY, colW - 12, 20);
                    drawRoundedBox(cardRect, 4, colorFromRGB(0x2E2E32), colColors[c]);
                    [cd[@"title"] drawInRect:NSMakeRect(cx + 12, cardY + 3, colW - 24, 15) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
                    [self.kanbanHitBoxes addObject:@{@"rect": [NSValue valueWithRect:cardRect], @"idx": @(idx)}];
                    cardY += 24;
                }
            }
        } else if (self.panelTab == 5) {
            // 3-Way MERGE panel (src/merge.dt: f168..f172)
            drawRoundedBox(NSMakeRect(edX + 14, py + 34, 116, 22), 5, colorFromRGB(0x1E3A24), colorFromRGB(0x89D185));
            [@"Accept Current" drawAtPoint:NSMakePoint(edX + 24, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x89D185)}];
            drawRoundedBox(NSMakeRect(edX + 138, py + 34, 124, 22), 5, colorFromRGB(0x1E354A), colorFromRGB(0x4FC1FF));
            [@"Accept Incoming" drawAtPoint:NSMakePoint(edX + 148, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x4FC1FF)}];
            drawRoundedBox(NSMakeRect(edX + 270, py + 34, 98, 22), 5, colorFromRGB(0x3A3420), colorFromRGB(0xDCDCAA));
            [@"Accept Both" drawAtPoint:NSMakePoint(edX + 281, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0xDCDCAA)}];

            NSString *txt = [self bufferText:tab.buf];
            NSInteger found = 0;
            for (NSString *ln in [txt componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]]) {
                if (ln.length >= 4) {
                    int32_t k = dit_f168([ln characterAtIndex:0], [ln characterAtIndex:1], [ln characterAtIndex:2], [ln characterAtIndex:3]);
                    if (k == 1) found++;
                }
            }
            int32_t total = (int32_t)(found + self.mergeResolved);
            int32_t rem = dit_f169(total, (int32_t)self.mergeResolved);
            NSString *mstatus = dit_f172(total, (int32_t)self.mergeResolved)
                ? [NSString stringWithFormat:@"Merge status: CLEAN (no active <<<<<<< markers in %@)   |   Resolved this session: %ld", tab.title, (long)self.mergeResolved]
                : [NSString stringWithFormat:@"Merge status: %d conflict(s) remaining in %@   |   Resolved: %ld\nUse Accept Current / Accept Incoming / Accept Both above to resolve the first hunk.", rem, tab.title, (long)self.mergeResolved];
            [mstatus drawInRect:NSMakeRect(edX + 14, py + 66, W - edX - 28, kPanelH - 74) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
        } else if (self.panelTab == 6) {
            // AI panel (src/ai.dt: f178..f182)
            NSArray<NSString *> *modes = @[@"Ask", @"Edit", @"Agent"];
            CGFloat mx = edX + 14;
            for (NSInteger m = 0; m < 3; m++) {
                CGFloat mw = (m == 2) ? 64 : 52;
                BOOL act = (self.aiMode == m);
                drawRoundedBox(NSMakeRect(mx, py + 34, mw, 22), 5, act ? colorFromRGB(0x1E354A) : colorFromRGB(0x2B2B2F), act ? colorFromRGB(0x4FC1FF) : borderColor);
                [modes[m] drawAtPoint:NSMakePoint(mx + 14, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: act ? colorFromRGB(0x4FC1FF) : fgColor}];
                mx += mw + 8;
            }
            drawRoundedBox(NSMakeRect(edX + 218, py + 34, 78, 22), 5, colorFromRGB(0x332B44), colorFromRGB(0xC586C0));
            [@"Suggest" drawAtPoint:NSMakePoint(edX + 232, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0xC586C0)}];
            drawRoundedBox(NSMakeRect(edX + 304, py + 34, 72, 22), 5, colorFromRGB(0x1E3A24), colorFromRGB(0x89D185));
            [@"Accept" drawAtPoint:NSMakePoint(edX + 318, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0x89D185)}];
            drawRoundedBox(NSMakeRect(edX + 384, py + 34, 72, 22), 5, colorFromRGB(0x3C2324), colorFromRGB(0xF48771));
            [@"Dismiss" drawAtPoint:NSMakePoint(edX + 396, py + 38) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: colorFromRGB(0xF48771)}];

            NSString *ghostLine = self.aiGhostActive
                ? [NSString stringWithFormat:@"Ghost preview: %@", self.aiGhostText]
                : @"Ghost preview: (inactive)";
            NSString *aiBody = [NSString stringWithFormat:@"Mode: %@   |   Turns: %ld   |   Pure-Dit engine: src/ai.dt\n%@\n%@",
                                modes[self.aiMode], (long)self.aiTurns, ghostLine, self.aiLog];
            [aiBody drawInRect:NSMakeRect(edX + 14, py + 66, W - edX - 28, kPanelH - 74) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
        } else {
            NSString *bodyText = self.terminalOutput;
            if (self.panelTab == 1) {
                int32_t pe = dit_f121(tab.buf), be = dit_f122(tab.buf), ce = dit_f123(tab.buf), te = dit_f124(tab.buf);
                bodyText = (te == 0)
                    ? [NSString stringWithFormat:@"No problems detected in %@.\nAll brackets (), [], {} are balanced.", tab.title]
                    : [NSString stringWithFormat:@"%d problem(s) in %@:\n  • Unbalanced () : %d\n  • Unbalanced [] : %d\n  • Unbalanced {} : %d", te, tab.title, pe, be, ce];
            }
            if (self.panelTab == 2 && self.diffColoredMode) {
                NSArray<NSString *> *dlines = [bodyText componentsSeparatedByCharactersInSet:[NSCharacterSet newlineCharacterSet]];
                CGFloat dy = py + 34;
                for (NSString *dl in dlines) {
                    if (dy > py + kPanelH - 16) break;
                    NSColor *dc = fgColor;
                    if ([dl hasPrefix:@"+"] && ![dl hasPrefix:@"+++"]) {
                        [colorFromRGB(0x1E3A24) setFill]; NSRectFill(NSMakeRect(edX + 10, dy, W - edX - 24, 15));
                        dc = colorFromRGB(0x89D185);
                    } else if ([dl hasPrefix:@"-"] && ![dl hasPrefix:@"---"]) {
                        [colorFromRGB(0x422022) setFill]; NSRectFill(NSMakeRect(edX + 10, dy, W - edX - 24, 15));
                        dc = colorFromRGB(0xF48771);
                    } else if ([dl hasPrefix:@"@@"]) {
                        dc = colorFromRGB(0x4FC1FF);
                    }
                    [dl drawAtPoint:NSMakePoint(edX + 14, dy) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: dc}];
                    dy += 15;
                }
            } else {
                CGFloat textH = (self.panelTab == 0) ? (kPanelH - 68) : (kPanelH - 42);
                [bodyText drawInRect:NSMakeRect(edX + 14, py + 34, W - edX - 28, textH) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
            }
        }
    } else {
        self.termInput.hidden = YES;
    }

    // Autocomplete popup (Ctrl+Space)
    if (self.acVisible && self.acItems.count > 0) {
        CGFloat cw = [self charWidth];
        CGFloat ax = MIN(W - 320, edX + kGutterW + 8 + dit_f25(tab.buf) * cw);
        CGFloat ay = MIN(H - bottomH - 180, edTop + (dit_f24(tab.buf) - self.scrollLine + 1) * kLineH);
        CGFloat aw = 300, ah = MIN(8, (NSInteger)self.acItems.count) * 24 + 8;
        [NSGraphicsContext saveGraphicsState];
        NSShadow *sh = [NSShadow new]; sh.shadowBlurRadius = 12; sh.shadowOffset = NSMakeSize(0, -4); sh.shadowColor = [NSColor colorWithWhite:0 alpha:0.5]; [sh set];
        drawRoundedBox(NSMakeRect(ax, ay, aw, ah), 6, sidebarColor, colorFromRGB(0x3F3F44));
        [NSGraphicsContext restoreGraphicsState];
        for (NSInteger i = 0; i < MIN(8, (NSInteger)self.acItems.count); i++) {
            NSDictionary *it = self.acItems[i];
            CGFloat iy = ay + 4 + i * 24;
            if (i == self.acSel) drawRoundedBox(NSMakeRect(ax + 4, iy, aw - 8, 22), 4, statusColor, nil);
            [it[@"label"] drawAtPoint:NSMakePoint(ax + 12, iy + 3) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: (i == self.acSel) ? [NSColor whiteColor] : colorFromRGB(0x4FC1FF)}];
            [it[@"detail"] drawAtPoint:NSMakePoint(ax + 110, iy + 4) withAttributes:@{NSFontAttributeName: [NSFont systemFontOfSize:10.5], NSForegroundColorAttributeName: (i == self.acSel) ? [NSColor whiteColor] : gutterFg}];
        }
    }

    // Hover documentation tooltip
    if (self.hoverDocText.length > 0 && !self.acVisible && !self.peekVisible && !dit_f141(self.palette)) {
        CGFloat tw = 380, th = [self.hoverDocText containsString:@"\n"] ? 44 : 28;
        CGFloat tx = MIN(W - tw - 12, MAX(edX + 8, self.hoverDocPos.x + 12));
        CGFloat ty = MAX(topChromeH + 4, self.hoverDocPos.y - th - 10);
        drawRoundedBox(NSMakeRect(tx, ty, tw, th), 6, sidebarColor, colorFromRGB(0x3F3F44));
        [self.hoverDocText drawInRect:NSMakeRect(tx + 10, ty + 6, tw - 20, th - 10) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
    }

    // Peek Definition floating card (Opt+F12)
    if (self.peekVisible) {
        CGFloat pw = 520, ph = 112;
        NSRect pr = NSMakeRect(edX + 36, kTabH + kCrumbH + 54, MIN(pw, totalEdW - 48), ph);
        [NSGraphicsContext saveGraphicsState];
        NSShadow *sh = [NSShadow new]; sh.shadowBlurRadius = 16; sh.shadowOffset = NSMakeSize(0, -5); sh.shadowColor = [NSColor colorWithWhite:0 alpha:0.5]; [sh set];
        drawRoundedBox(pr, 8, sidebarColor, accentColor);
        [NSGraphicsContext restoreGraphicsState];
        [self.peekTitle drawAtPoint:NSMakePoint(pr.origin.x + 14, pr.origin.y + 8) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: accentColor}];
        [self.peekBody drawInRect:NSMakeRect(pr.origin.x + 14, pr.origin.y + 30, pr.size.width - 28, ph - 38) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: fgColor}];
    }

    // Quick Open modal (Cmd+P) with rounded frame & shadow
    if (self.quickOpenVisible) {
        CGFloat pw = 450, ph = 256;
        NSRect pr = NSMakeRect((W - pw) / 2, kTabH + 16, pw, ph);
        [NSGraphicsContext saveGraphicsState];
        NSShadow *sh = [NSShadow new]; sh.shadowBlurRadius = 18; sh.shadowOffset = NSMakeSize(0, -6); sh.shadowColor = [NSColor colorWithWhite:0 alpha:0.55]; [sh set];
        drawRoundedBox(pr, 10, sidebarColor, colorFromRGB(0x3F3F44));
        [NSGraphicsContext restoreGraphicsState];
        drawRoundedBox(NSMakeRect(pr.origin.x + 12, pr.origin.y + 10, pw - 24, 28), 6, bgColor, accentColor);
        [[NSString stringWithFormat:@"Quick Open  %@_", self.quickOpenQuery] drawAtPoint:NSMakePoint(pr.origin.x + 22, pr.origin.y + 16) withAttributes:@{NSFontAttributeName: uiFont, NSForegroundColorAttributeName: fgColor}];
        CGFloat iy = pr.origin.y + 46;
        for (NSInteger i = 0; i < MIN(8, (NSInteger)self.quickOpenItems.count); i++) {
            if (i == self.quickOpenSel) drawRoundedBox(NSMakeRect(pr.origin.x + 8, iy - 2, pw - 16, 24), 6, statusColor, nil);
            [fileBadgeColor(self.quickOpenItems[i]) setFill];
            [[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(pr.origin.x + 18, iy + 7, 6, 6)] fill];
            [self.quickOpenItems[i] drawAtPoint:NSMakePoint(pr.origin.x + 30, iy + 2) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: (i == self.quickOpenSel) ? [NSColor whiteColor] : fgColor}];
            iy += 25;
        }
    }

    // Go to Line modal (Ctrl+G)
    if (self.gotoLineVisible) {
        CGFloat pw = 280, ph = 42;
        NSRect pr = NSMakeRect((W - pw) / 2, kTabH + 18, pw, ph);
        [sidebarColor setFill]; NSRectFill(pr);
        [accentColor setFill]; NSRectFill(NSMakeRect(pr.origin.x, pr.origin.y, pw, 2));
        [[NSString stringWithFormat:@"Go to Line: %@_  (Enter)", self.gotoLineQuery] drawAtPoint:NSMakePoint(pr.origin.x + 14, pr.origin.y + 12) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: fgColor}];
    }

    // Command Palette modal (Cmd+Shift+P, pure-Dit dit_f140..f147)
    if (dit_f141(self.palette)) {
        CGFloat pw = 450, ph = 206;
        NSRect pr = NSMakeRect((W - pw) / 2, kTabH + 16, pw, ph);
        [NSGraphicsContext saveGraphicsState];
        NSShadow *sh = [NSShadow new]; sh.shadowBlurRadius = 18; sh.shadowOffset = NSMakeSize(0, -6); sh.shadowColor = [NSColor colorWithWhite:0 alpha:0.55]; [sh set];
        drawRoundedBox(pr, 10, sidebarColor, colorFromRGB(0x3F3F44));
        [NSGraphicsContext restoreGraphicsState];
        [@"Command Palette  (Up/Down, Enter, Esc)" drawAtPoint:NSMakePoint(pr.origin.x + 16, pr.origin.y + 12) withAttributes:@{NSFontAttributeName: uiBold, NSForegroundColorAttributeName: gutterFg}];
        NSArray<NSString *> *cmds = @[
            @"File: Save Active File                 Cmd+S",
            @"Edit: Undo                             Cmd+Z",
            @"Edit: Redo                       Cmd+Shift+Z",
            @"View: Toggle Dark+ / Light+ Theme      Cmd+T",
            @"View: Toggle Explorer Sidebar          Cmd+B",
            @"Navigate: Go to Line Start              Home"
        ];
        int32_t selIdx = dit_f143(self.palette);
        CGFloat iy = pr.origin.y + 40;
        for (NSInteger i = 0; i < (NSInteger)cmds.count; i++) {
            if ((int32_t)i == selIdx) drawRoundedBox(NSMakeRect(pr.origin.x + 8, iy - 2, pw - 16, 24), 6, statusColor, nil);
            [cmds[i] drawAtPoint:NSMakePoint(pr.origin.x + 16, iy + 2) withAttributes:@{NSFontAttributeName: monoSm, NSForegroundColorAttributeName: ((int32_t)i == selIdx) ? [NSColor whiteColor] : fgColor}];
            iy += 26;
        }
    }

    // Screencast Mode floating keystroke pill (Opt+S)
    if (self.screencastMode && self.lastKeyText.length > 0 && (CFAbsoluteTimeGetCurrent() - self.lastKeyTime) < 1.8) {
        NSDictionary *ka = @{NSFontAttributeName: [NSFont systemFontOfSize:18 weight:NSFontWeightBold], NSForegroundColorAttributeName: [NSColor whiteColor]};
        NSSize ks = [self.lastKeyText sizeWithAttributes:ka];
        CGFloat kw = ks.width + 32, kh = 38;
        NSRect kr = NSMakeRect((W - kw) / 2, H - bottomH - 58, kw, kh);
        drawRoundedBox(kr, 10, [NSColor colorWithWhite:0.08 alpha:0.86], accentColor);
        [self.lastKeyText drawAtPoint:NSMakePoint(kr.origin.x + 16, kr.origin.y + 8) withAttributes:ka];
    }

    // Status Bar
    if (!self.zenMode) {
    [statusColor setFill]; NSRectFill(NSMakeRect(0, H - kStatusH, W, kStatusH));
    int32_t errs = dit_f124(tab.buf);
    int32_t bytes = dit_f14(tab.buf);
    NSDictionary *stAttrs = @{NSFontAttributeName: [NSFont systemFontOfSize:11.5 weight:NSFontWeightMedium], NSForegroundColorAttributeName: [NSColor whiteColor]};
    NSString *rmLabel = self.remoteMode == 1 ? @"⇄ SSH" : (self.remoteMode == 2 ? @"⇄ Container" : (self.remoteMode == 3 ? @"⇄ Tunnel" : @"Local"));
    NSString *leftStatus = [NSString stringWithFormat:@"  %@  |  ⎇ %@    ⊗ %d  |  Tabs %d/%d  |  %@%@", rmLabel, self.gitBranch, errs, dit_f102(self.tabMgr) + 1, dit_f101(self.tabMgr), self.workspaceTrusted ? @"🛡 Trusted" : @"⚠ Restricted", self.splitEnabled ? @"  |  Split" : @""];
    [leftStatus drawAtPoint:NSMakePoint(8, H - kStatusH + 4) withAttributes:stAttrs];
    NSString *rightStatus = [NSString stringWithFormat:@"Ln %d, Col %d   %d B   UTF-8   LF   %@%@%@   Pure Dit  ", dit_f24(tab.buf) + 1, dit_f25(tab.buf) + 1, bytes, self.wordWrap ? @"Wrap  " : @"", self.renderWhitespace ? @"WS  " : @"", mode == 0 ? @"Dark+" : @"Light+"];
    NSSize rs = [rightStatus sizeWithAttributes:stAttrs];
    [rightStatus drawAtPoint:NSMakePoint(W - rs.width - 10, H - kStatusH + 4) withAttributes:stAttrs];
    }
}

@end

@interface DitAppDelegate : NSObject <NSApplicationDelegate>
@property (nonatomic, strong) NSWindow *window;
@property (nonatomic, strong) DitEditorView *editorView;
@end

@implementation DitAppDelegate
- (void)menuAction:(NSMenuItem *)sender {
    DitEditorView *v = self.editorView;
    DitTab *tab = [v activeTab];
    if (!v || !tab) return;
    switch (sender.tag) {
        case 1: [v newScratchTab]; break;
        case 2: [v openFolderDialog]; break;
        case 3: [v saveActiveFile]; break;
        case 4: [v closeActiveTab]; break;
        case 5: dit_f87(tab.ed, 5, 0); [v updateWindowTitle]; break;
        case 6: dit_f87(tab.ed, 6, 0); [v updateWindowTitle]; break;
        case 7: dit_f31(tab.sel, 0, dit_f14(tab.buf)); break;
        case 8: v.findOpen = YES; v.replaceFocus = NO; [v recomputeFindMatches]; break;
        case 9: dit_f87(tab.ed, 9, 0); break;
        case 10: dit_f87(tab.ed, 8, 0); break;
        case 11: v.zenMode = !v.zenMode; break;
        case 12: v.splitEnabled = !v.splitEnabled; dit_f111(v.layoutGeo, v.splitEnabled ? 1 : 0); break;
        case 13: v.mdPreviewOpen = !v.mdPreviewOpen; break;
        case 14: dit_f142(v.palette); break;
        case 15: [v runDitCheck]; return;
        case 16: [v runDitTests]; return;
        case 17: [v runDitTask:@"check" label:@"./diteditor check"]; return;
        case 18: [v runDitTask:@"run" label:@"./diteditor run"]; return;
        case 19: [v runDitTask:@"bench" label:@"./diteditor bench"]; return;
        case 20: [v openColoredDiffForActiveFile]; return;
        default: break;
    }
    [v setNeedsDisplay:YES];
}

- (void)setupMainMenu {
    NSMenu *bar = [NSMenu new];

    NSMenuItem *appItem = [NSMenuItem new]; [bar addItem:appItem];
    NSMenu *appMenu = [[NSMenu alloc] initWithTitle:@"DitEditor"];
    [appMenu addItemWithTitle:@"About DitEditor" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [appMenu addItem:[NSMenuItem separatorItem]];
    [appMenu addItemWithTitle:@"Quit DitEditor" action:@selector(terminate:) keyEquivalent:@"q"];
    appItem.submenu = appMenu;

    NSMenuItem *fileItem = [NSMenuItem new]; [bar addItem:fileItem];
    NSMenu *fileMenu = [[NSMenu alloc] initWithTitle:@"File"];
    NSMenuItem *mi;
    mi = [fileMenu addItemWithTitle:@"New Tab" action:@selector(menuAction:) keyEquivalent:@"n"]; mi.target = self; mi.tag = 1;
    mi = [fileMenu addItemWithTitle:@"Open Folder..." action:@selector(menuAction:) keyEquivalent:@"O"]; mi.target = self; mi.tag = 2;
    mi = [fileMenu addItemWithTitle:@"Save" action:@selector(menuAction:) keyEquivalent:@"s"]; mi.target = self; mi.tag = 3;
    mi = [fileMenu addItemWithTitle:@"Close Tab" action:@selector(menuAction:) keyEquivalent:@"w"]; mi.target = self; mi.tag = 4;
    fileItem.submenu = fileMenu;

    NSMenuItem *editItem = [NSMenuItem new]; [bar addItem:editItem];
    NSMenu *editMenu = [[NSMenu alloc] initWithTitle:@"Edit"];
    mi = [editMenu addItemWithTitle:@"Undo" action:@selector(menuAction:) keyEquivalent:@"z"]; mi.target = self; mi.tag = 5;
    mi = [editMenu addItemWithTitle:@"Redo" action:@selector(menuAction:) keyEquivalent:@"Z"]; mi.target = self; mi.tag = 6;
    [editMenu addItem:[NSMenuItem separatorItem]];
    mi = [editMenu addItemWithTitle:@"Select All" action:@selector(menuAction:) keyEquivalent:@"a"]; mi.target = self; mi.tag = 7;
    mi = [editMenu addItemWithTitle:@"Find" action:@selector(menuAction:) keyEquivalent:@"f"]; mi.target = self; mi.tag = 8;
    editItem.submenu = editMenu;

    NSMenuItem *viewItem = [NSMenuItem new]; [bar addItem:viewItem];
    NSMenu *viewMenu = [[NSMenu alloc] initWithTitle:@"View"];
    mi = [viewMenu addItemWithTitle:@"Toggle Sidebar" action:@selector(menuAction:) keyEquivalent:@"b"]; mi.target = self; mi.tag = 9;
    mi = [viewMenu addItemWithTitle:@"Toggle Theme" action:@selector(menuAction:) keyEquivalent:@"t"]; mi.target = self; mi.tag = 10;
    mi = [viewMenu addItemWithTitle:@"Toggle Zen Mode" action:@selector(menuAction:) keyEquivalent:@""]; mi.target = self; mi.tag = 11;
    mi = [viewMenu addItemWithTitle:@"Toggle Split Editor" action:@selector(menuAction:) keyEquivalent:@"\\"]; mi.target = self; mi.tag = 12;
    mi = [viewMenu addItemWithTitle:@"Markdown Preview" action:@selector(menuAction:) keyEquivalent:@"V"]; mi.target = self; mi.tag = 13;
    mi = [viewMenu addItemWithTitle:@"Command Palette" action:@selector(menuAction:) keyEquivalent:@"P"]; mi.target = self; mi.tag = 14;
    viewItem.submenu = viewMenu;

    NSMenuItem *runItem = [NSMenuItem new]; [bar addItem:runItem];
    NSMenu *runMenu = [[NSMenu alloc] initWithTitle:@"Run"];
    mi = [runMenu addItemWithTitle:@"Run Check (Active File)" action:@selector(menuAction:) keyEquivalent:@"r"]; mi.target = self; mi.tag = 15;
    mi = [runMenu addItemWithTitle:@"Run Check All (Workspace)" action:@selector(menuAction:) keyEquivalent:@""]; mi.target = self; mi.tag = 17;
    mi = [runMenu addItemWithTitle:@"Run Test Suite (114 assertions)" action:@selector(menuAction:) keyEquivalent:@""]; mi.target = self; mi.tag = 16;
    [runMenu addItem:[NSMenuItem separatorItem]];
    mi = [runMenu addItemWithTitle:@"Run Demo (ANSI)" action:@selector(menuAction:) keyEquivalent:@""]; mi.target = self; mi.tag = 18;
    mi = [runMenu addItemWithTitle:@"Run Benchmark" action:@selector(menuAction:) keyEquivalent:@""]; mi.target = self; mi.tag = 19;
    mi = [runMenu addItemWithTitle:@"Show Git Diff" action:@selector(menuAction:) keyEquivalent:@""]; mi.target = self; mi.tag = 20;
    runItem.submenu = runMenu;

    [NSApp setMainMenu:bar];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    [self setupMainMenu];
    NSRect frame = NSMakeRect(0, 0, 1200, 750);
    NSWindowStyleMask style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                              NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable;
    self.window = [[NSWindow alloc] initWithContentRect:frame styleMask:style backing:NSBackingStoreBuffered defer:NO];
    self.window.title = @"DitEditor — Pure Dit Code Editor";
    self.window.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    [self.window center];
    self.editorView = [[DitEditorView alloc] initWithFrame:frame];
    self.window.contentView = self.editorView;
    [self.window makeKeyAndOrderFront:nil];
    [self.window makeFirstResponder:self.editorView];
    [NSApp activateIgnoringOtherApps:YES];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender { return YES; }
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
