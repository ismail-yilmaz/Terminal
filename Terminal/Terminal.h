#ifndef _Terminal_TerminalCtrl_h
#define _Terminal_TerminalCtrl_h

#include <CtrlLib/CtrlLib.h>
#include <plugin/jpg/jpg.h>

#include <AnsiParser/AnsiParser.h>

#include "Page.h"
#include "Sixel.h"

namespace Upp {

#ifndef TERMINALCTRL_KEYGROUPNAME
    #define TERMINALCTRL_KEYGROUPNAME "Terminal"
#endif

#define KEYGROUPNAME TERMINALCTRL_KEYGROUPNAME
#define KEYNAMESPACE TerminalCtrlKeys
#define KEYFILE <Terminal/Terminal.key>
#include <CtrlLib/key_header.h>

class TerminalCtrl : public Ctrl {
public:
    const int ANSI_COLOR_COUNT = 16;    // Actually, ANSI + aixterm colors.

    enum Colors
    {
        COLOR_BLACK = 0,
        COLOR_RED,
        COLOR_GREEN,
        COLOR_YELLOW,
        COLOR_BLUE,
        COLOR_MAGENTA,
        COLOR_CYAN,
        COLOR_WHITE,
        COLOR_LTBLACK,
        COLOR_LTRED,
        COLOR_LTGREEN,
        COLOR_LTYELLOW,
        COLOR_LTBLUE,
        COLOR_LTMAGENTA,
        COLOR_LTCYAN,
        COLOR_LTWHITE,
        COLOR_INK,
        COLOR_INK_SELECTED,
        COLOR_PAPER,
        COLOR_PAPER_SELECTED,
        COLOR_ANNOTATION_UNDERLINE,
        MAX_COLOR_COUNT
    };

    enum ConformanceLevels
    {
        LEVEL_0 = 0,
        LEVEL_1,
        LEVEL_2,
        LEVEL_3,
        LEVEL_4
    //  LEVEL_5
    };

    enum LEDs
    {
        LED_NUMLOCK  = 0,
        LED_CAPSLOCK,
        LED_SCRLOCK,
        LED_ALL
    };

    enum ProgressState
    {
        PROGRESS_OFF = 0,
        PROGRESS_NORMAL,
        PROGRESS_ERROR,
        PROGRESS_WARNING,
        PROGRESS_BUSY
    };

    enum TimerIds
    {
        TIMEID_REFRESH = Ctrl::TIMEID_COUNT,
        TIMEID_SYNCREFRESH,
        TIMEID_SIZEHINT,
        TIMEID_BLINK,
        TIMEID_FLASH,
        TIMEID_COUNT
    };

    // Inline image data structure.
    struct InlineImage : ValueType<InlineImage, 999, Moveable<InlineImage> > {
        Image       image;
        Size        cellsize;
        Size        fontsize;
        Rect        paintrect;
        operator    Value() const                               { return RichValue<TerminalCtrl::InlineImage>(*this); }
    };

    TerminalCtrl();
    virtual ~TerminalCtrl();

    Event<>              WhenBell;
    Event<>              WhenResize;
    Event<Size>          WhenSetSize;
    Event<Bar&>          WhenBar;
    Event<String>        WhenTitle;
    Event<String>        WhenOutput;
    Event<>              WhenRefresh;
    Event<>              WhenScroll;
    Event<int, bool>     WhenLED;
    Event<bool>          WhenReset;
    Event<int, int>      WhenProgress;
    Gate<PasteClip&>     WhenClip;
    Event<const String&> WhenLink;
    Event<const String&> WhenImage;
    Event<const String&> WhenMessage;
    Event<const String&> WhenDirectoryChange;
    Event<const String&> WhenBackgroundChange;
    Gate<Point, String&> WhenAnnotation;
    Gate<dword>          WhenSelectorScan;
    Event<const VectorMap<String, String>&> WhenProgramStatus;

    Event<VectorMap<int, VTLine>&> WhenHighlight;

    // Window Ops support.
    Event<bool>          WhenWindowMinimize;
    Event<bool>          WhenWindowMaximize;
    Event<int>           WhenWindowFullScreen;
    Event<Rect>          WhenWindowGeometryChange;

    // APC support.
    Event<const String&> WhenApplicationCommand;

    void            Write(const void *data, int size, bool utf8 = true);
    void            Write(const String& s, bool utf8 = true)        { Write(~s, s.GetLength(), utf8); }
    void            WriteUtf8(const String& s)                      { Write(s, true);         }

    TerminalCtrl&   Echo(const String& s);

    TerminalCtrl&   SetLevel(int level)                             { SetEmulation(level); return *this; }
    bool            IsLevel0() const                                { return !modes[DECANM]; }
    bool            IsLevel1() const                                { return modes[DECANM] && clevel >= LEVEL_1; }
    bool            IsLevel2() const                                { return modes[DECANM] && clevel >= LEVEL_2; }
    bool            IsLevel3() const                                { return modes[DECANM] && clevel >= LEVEL_3; }
    bool            IsLevel4() const                                { return modes[DECANM] && clevel >= LEVEL_4; }

    TerminalCtrl&   Set8BitMode(bool b = true);
    TerminalCtrl&   No8BitMode()                                    { return Set8BitMode(false); }
    bool            Is8BitMode() const                              { return IsLevel2() && eightbit; }
    bool            Is7BitMode() const                              { return !Is8BitMode(); }

    bool            IsUtf8Mode() const                              { return charset == CHARSET_UNICODE && !legacycharsets; }

    void            HardReset()                                     { Reset(true);  }
    void            SoftReset()                                     { Reset(false); }

    TerminalCtrl&   History(bool b = true)                          { dpage.History(b); return *this; }
    TerminalCtrl&   NoHistory()                                     { return History(false); }
    TerminalCtrl&   ClearHistory()                                  { dpage.EraseHistory(); return *this; }
    bool            HasHistory() const                              { return dpage.HasHistory(); }

    TerminalCtrl&   SetHistorySize(int sz)                          { dpage.SetHistorySize(sz); return *this; }
    int             GetHistorySize() const                          { return dpage.GetHistorySize(); }

    TerminalCtrl&   SetFont(Font f);
    Font            GetFont() const                                 { return font; }

    TerminalCtrl&   SetPadding(Size sz);
    Size            GetPadding() const                              { return padding; }

    void            SetCharset(byte cs)                             { charset = ResolveCharset(cs); }
    byte            GetCharset() const                              { return charset;    }

    TerminalCtrl&   Ink(Color c)                                    { SetRefreshColor(COLOR_INK, c); return *this; }
    TerminalCtrl&   Paper(Color c)                                  { SetRefreshColor(COLOR_PAPER, c); return *this; }
    TerminalCtrl&   SelectionInk(Color c)                           { SetRefreshColor(COLOR_INK_SELECTED, c); return *this; }
    TerminalCtrl&   SelectionPaper(Color c)                         { SetRefreshColor(COLOR_PAPER_SELECTED, c); return *this; }

    TerminalCtrl&   SetColor(int i, Color c)                        { colortable[i] = c; return *this; }
    void            SetRefreshColor(int i, Color c)                 { SetColor(i, c); Refresh(); }
    Color           GetColor(int i) const                           { return colortable[i]; }

    TerminalCtrl&   DynamicColors(bool b = true)                    { dynamiccolors = b; return *this; }
    TerminalCtrl&   NoDynamicColors()                               { return DynamicColors(false); }
    bool            HasDynamicColors() const                        { return dynamiccolors; }

    TerminalCtrl&   LightColors(bool b = true)                      { lightcolors = b; Refresh(); return *this; }
    TerminalCtrl&   NoLightColors()                                 { return LightColors(false); }
    bool            HasLightColors() const                          { return lightcolors; }

    TerminalCtrl&   AdjustColors(bool b = true)                     { adjustcolors = b; Refresh(); return *this; }
    TerminalCtrl&   NoAdjustColors()                                { return AdjustColors(false); }
    bool            HasAdjustedColors() const                       { return adjustcolors; }

    TerminalCtrl&   ResetColors();

    TerminalCtrl&   IntensifyBoldText(bool b = true)                { intensify = b; Refresh(); return *this; }
    TerminalCtrl&   NoIntensifyBoldText()                           { return IntensifyBoldText(false); }
    bool            HasIntensifiedBoldText() const                  { return intensify; }

    TerminalCtrl&   BlinkingText(bool b = true)                     { blinkingtext = b; RefreshDisplay(); return *this; }
    TerminalCtrl&   NoBlinkingText()                                { return BlinkingText(false); }
    bool            HasBlinkingText() const                         { return blinkingtext; }

    TerminalCtrl&   BlinkInterval(int ms)                           { blinkinterval = clamp(ms, 100, 60000); return *this; }

    TerminalCtrl&   SetCursorStyle(int style, bool blink = true)    { caret.Set(style, blink); return *this;}
    int             GetCursorStyle() const                          { return caret.GetStyle(); }
    TerminalCtrl&   BlockCursor(bool blink = true)                  { caret.Block(blink); return *this; }
    TerminalCtrl&   BeamCursor(bool blink = true)                   { caret.Beam(blink);  return *this; }
    TerminalCtrl&   UnderlineCursor(bool blink = true)              { caret.Underline(blink); return *this; }
    TerminalCtrl&   BlinkingCursor(bool b = true)                   { caret.Blink(b); return *this; }
    TerminalCtrl&   NoBlinkingCursor()                              { return BlinkingCursor(false); }
    bool            IsCursorBlinking() const                        { return caret.IsBlinking();    }
    TerminalCtrl&   LockCursor(bool b = true)                       { caret.Lock(b);  return *this; }
    TerminalCtrl&   UnlockCursor()                                  { caret.Unlock(); return *this; }
    bool            IsCursorLocked() const                          { return caret.IsLocked();      }
    Point           GetCursorPoint() const;

    TerminalCtrl&   NoBackground(bool b = true)                     { nobackground = b; Transparent(b); Refresh(); return *this; }
    bool            HasBackground() const                           { return !nobackground; }

    TerminalCtrl&   ShowSizeHint(bool b = true)                     { sizehint = b; return *this; }
    TerminalCtrl&   HideSizeHint()                                  { return ShowSizeHint(false); }
    bool            HasSizeHint() const                             { return sizehint; }

    TerminalCtrl&   ShowScrollBar(bool b = true);
    TerminalCtrl&   HideScrollBar()                                 { return ShowScrollBar(false);  }
    bool            HasScrollBar() const                            { return sb.IsChild();          }
    TerminalCtrl&   SetScrollBarStyle(const ScrollBar::Style& s)    { sb.SetStyle(s); return *this; }

    TerminalCtrl&   ScrollToEnd(bool b = true)                      { scrolltoend = b; return *this; }
    TerminalCtrl&   NoScrollToEnd()                                 { return ScrollToEnd(false); }
    bool            IsScrollingToEnd() const                        { return scrolltoend; }

    TerminalCtrl&   AlternateScroll(bool b = true)                  { alternatescroll = b; return *this; }
    TerminalCtrl&   NoAlternateScroll()                             { return AlternateScroll(false); }
    bool            HasAlternateScroll() const                      { return alternatescroll; }

    TerminalCtrl&   MouseWheelStep(int lines)                       { wheelstep = max(1, lines); return *this; }
    int             GetMouseWheelStep() const                       { return wheelstep; }

    TerminalCtrl&   AutoHideMouseCursor(bool b = true)              { hidemousecursor = b; return *this; }
    TerminalCtrl&   NoAutoHideMouseCurosr()                         { return AutoHideMouseCursor(false); }
    bool            IsMouseCursorAutoHidden() const                 { return hidemousecursor; }

    TerminalCtrl&   KeyNavigation(bool b = true)                    { keynavigation = b; return *this; }
    TerminalCtrl&   NoKeyNavigation()                               { return KeyNavigation(false); }
    bool            HasKeyNavigation() const                        { return keynavigation; }

    TerminalCtrl&   InlineImages(bool b = true)                     { sixelimages = jexerimages = iterm2images = kittyimages = b; return *this; }
    TerminalCtrl&   NoInlineImages()                                { return InlineImages(false);  }
    bool            HasInlineImages() const                         { return sixelimages || jexerimages || iterm2images || kittyimages; }

    TerminalCtrl&   SixelGraphics(bool b = true)                    { sixelimages = b; return *this; }
    TerminalCtrl&   NoSixelGraphics()                               { return SixelGraphics(false); }
    bool            HasSixelGraphics() const                        { return sixelimages; }

    TerminalCtrl&   JexerGraphics(bool b = true)                    { jexerimages = b; return *this; }
    TerminalCtrl&   NoJexerGraphics()                               { return JexerGraphics(false); }
    bool            HasJexerGraphics() const                        { return jexerimages; }

    TerminalCtrl&   iTerm2Graphics(bool b = true)                   { iterm2images = b; return *this; }
    TerminalCtrl&   NoiTerm2Graphics()                              { return iTerm2Graphics(false); }
    bool            HasiTerm2Graphics() const                       { return iterm2images; }

    TerminalCtrl&   KittyGraphics(bool b = true)                    { kittyimages = b; return *this; }
    TerminalCtrl&   NoKittyGraphics()                               { return KittyGraphics(false); }
    bool            HasKittyGraphics() const                        { return kittyimages; }

    TerminalCtrl&   Hyperlinks(bool b = true)                       { hyperlinks = b; return *this; }
    TerminalCtrl&   NoHyperlinks()                                  { return Hyperlinks(false);     }
    bool            HasHyperlinks() const                           { return hyperlinks; }

    TerminalCtrl&   Annotations(bool b = true)                      { annotations = b; return *this; }
    TerminalCtrl&   NoAnnotations()                                 { return Annotations(false);     }
    bool            HasAnnotations() const                          { return annotations; }

    TerminalCtrl&   SemanticInformation(bool b = true)              { semanticinformation = b; return *this; }
    TerminalCtrl&   NoSemanticInformation()                         { return SemanticInformation(false); }
    bool            HasSemanticInformation() const                  { return semanticinformation; }

    TerminalCtrl&   TextReflow(bool b = true)                       { dpage.TextFlow(b); return *this; }
    TerminalCtrl&   NoTextReflow()                                  { return TextReflow(false); }
    bool            IsTextReflowing() const                         { return dpage.IsTextFlowing(); }
    
    TerminalCtrl&   ReverseWrap(bool b = true)                      { XTrewrapm((reversewrap = b)); return *this; }
    TerminalCtrl&   NoReverseWrap()                                 { return ReverseWrap(false); }
    bool            HasReverseWrap() const                          { return reversewrap; }

    TerminalCtrl&   DelayedRefresh(bool b = true)                   { delayedrefresh = b; return *this; }
    TerminalCtrl&   NoDelayedRefresh()                              { return DelayedRefresh(false); }
    bool            IsDelayingRefresh() const                       { return delayedrefresh; }

    TerminalCtrl&   LazyResize(bool b = true)                       { lazyresize = b; return *this; }
    TerminalCtrl&   NoLazyResize()                                  { return LazyResize(false);     }
    bool            IsLazyResizing() const                          { return lazyresize; }

    TerminalCtrl&   WindowOps(bool b = true)                        { windowactions = windowreports = b; return *this; }
    TerminalCtrl&   NoWindowOps()                                   { return WindowOps(false);      }
    bool            HasWindowOps() const                            { return windowactions || windowreports; }

    TerminalCtrl&   WindowReports(bool b = true)                    { windowreports = b; return *this; }
    TerminalCtrl&   NoWindowReports()                               { return WindowReports(false);  }
    bool            HasWindowReports() const                        { return windowreports; }

    TerminalCtrl&   WindowActions(bool b = true)                    { windowactions = b; return *this; }
    TerminalCtrl&   NoWindowActions()                               { return WindowActions(false);  }
    bool            HasWindowActions() const                        { return windowactions; }

    TerminalCtrl&   PermitClipboardAccess(bool b = true)            { return PermitClipboardRead(b).PermitClipboardWrite(b); }
    TerminalCtrl&   ForbidClipboardAccess()                         { clipaccess = CLIP_NONE;  return *this; }
    bool            IsClipboardAccessPermitted() const              { return clipaccess != CLIP_NONE; }

    TerminalCtrl&   PermitClipboardRead(bool b = true)              { if(b) clipaccess |= CLIP_READ; else clipaccess &= ~CLIP_READ; return *this; }
    TerminalCtrl&   ForbidClipboardRead()                           { return PermitClipboardRead(false); }
    bool            IsClipboardReadPermitted() const                { return clipaccess & CLIP_READ; }

    TerminalCtrl&   PermitClipboardWrite(bool b = true)             { if(b) clipaccess |= CLIP_WRITE; else clipaccess &= ~CLIP_WRITE; return *this; }
    TerminalCtrl&   ForbidClipboardWrite()                          { return PermitClipboardWrite(false); }
    bool            IsClipboardWritePermitted() const               { return clipaccess & CLIP_WRITE; }
    
    TerminalCtrl&   PermitScreenChecksum(bool b = true)             { allowscreenchecksum = b; return *this; }
    TerminalCtrl&   ForbidScreenChecksum()                          { return PermitScreenChecksum(false); }
    bool            IsScreenChecksumPermitted() const               { return allowscreenchecksum; }

    TerminalCtrl&   NotifyProgress(bool b = true)                   { notifyprogress = b; return *this; }
    TerminalCtrl&   NoNotifyProgress()                              { return NotifyProgress(false); }
    bool            IsNotifyingProgress() const                     { return notifyprogress; }

    TerminalCtrl&   PCStyleFunctionKeys(bool b = true)              { pcstylefunctionkeys = b; return *this; }
    TerminalCtrl&   NoPCStyleFunctionKeys()                         { return PCStyleFunctionKeys(false); }
    bool            HasPCStyleFunctionKeys() const                  { return pcstylefunctionkeys; }

    TerminalCtrl&   EnableHighlight(bool b = true)                  { highlight = b; return *this; }
    TerminalCtrl&   DisableHighlight()                              { return EnableHighlight(false); }
    bool            IsHighlightEnabled() const                      { return highlight; }

    TerminalCtrl&   SetBrightness(int level)                        { if(level != brightness) { brightness = clamp(level, 0, 100); Refresh(); } return *this; }
    int             GetBrightness() const                           { return brightness; }

    TerminalCtrl&   SetImageDisplay(const Display& d)               { imgdisplay = &d; return *this; }
    const Display&  GetImageDisplay() const                         { return *imgdisplay; }

    TerminalCtrl&   TreatAmbiguousCharsAsWideChars(bool b = true)   { dpage.SetAmbiguousCellWidth(b ? 2 : 1); apage.SetAmbiguousCellWidth(b ? 2 : 1); return *this; }
    bool            IsAmbiguousCharsWide() const                    { return GetPage().GetAmbiguousCellWidth() == 2; }

    TerminalCtrl&   UDK(bool b = true)                              { userdefinedkeys = b; return *this;  }
    TerminalCtrl&   NoUDK()                                         { return UDK(false);     }
    bool            HasUDK() const                                  { return userdefinedkeys; }
    TerminalCtrl&   LockUDK(bool b = true)                          { userdefinedkeyslocked = b;  return *this; }
    TerminalCtrl&   UnlockUDK()                                     { return LockUDK(false); }
    bool            IsUDKLocked() const                             { return userdefinedkeyslocked; }

    Size            GetFontSize() const                             { return Size(max(font.GetWidth('M'), font.GetWidth('W')), font.GetCy()); }
    Size            GetCellSize() const                             { return GetFontSize() + padding * 2; }
    Size            GetPageSize() const                             { Size csz = GetCellSize(); return clamp(GetSize() / csz, Size(1, 1), GetScreenSize() / csz); }
    Tuple<int, int> GetPageRange() const                            { int pos = GetSbPos(); return MakeTuple<int, int>(pos, min(pos + GetPageSize().cy, page->GetLineCount())); }

    Size            PageSizeToClient(Size sz) const                 { return AddFrameSize(sz * GetCellSize()); }
    Size            PageSizeToClient(int col, int row) const        { return PageSizeToClient(Size(col, row)); }

    int             PagePosToIndex(Point pt) const                  { return pt.y * GetPageSize().cx + pt.x;  }
    int             PagePosToIndex(int col, int row) const          { return PagePosToIndex(Point(col, row)); }

    Size            GetMinSize() const override                     { return PageSizeToClient(Size(2, 2)); }
    Size            GetStdSize() const override                     { return PageSizeToClient(Size(80, 24)); }
    Size            GetMaxSize() const override                     { return PageSizeToClient(Size(132, 24)); }

    void            Copy()                                          { Copy(GetSelectedText()); }
    void            Copy(const WString& s);
    void            Paste()                                         { DragAndDrop(Null, Clipboard()); }
    void            Paste(const WString& s, bool filter = false);
    void            SelectAll(bool history = false);
    bool            IsSelection() const                             { return !IsNull(anchor) && anchor != selpos && seltype != SEL_NONE; }

    TerminalCtrl&   SetWordSelectionFilter(Gate<const VTCell&> filter);
    Gate<const VTCell&> GetWordSelectionFilter() const;

    String          GetSelectionData(const String& fmt) const override;

    void            StdBar(Bar& menu);
    void            EditBar(Bar& menu);
    void            LinksBar(Bar& menu);
    void            AnnotationsBar(Bar& menu);
    void            ImagesBar(Bar& menu);
    void            OptionsBar(Bar& menu);

    void            Goto(int pos)                                   { if(!IsAlternatePage()) sb.Set(clamp(pos, 0, page->GetLineCount() - 1)); }

    void            Find(const WString& s, bool visibleonly,
                                    Gate<const VectorMap<int, WString>&, const WString&> fn);
    void            Find(const WString& s, int begin, int end, bool visibleonly,
                                    Gate<const VectorMap<int, WString>&, const WString&> fn);

    void            CoFind(const WString& s, bool visibleonly,
                                    Gate<const VectorMap<int, WString>&, const WString&> fn);
    void            CoFind(const WString& s, int begin, int end, bool visibleonly,
                                    Gate<const VectorMap<int, WString>&, const WString&> fn);


    bool            IsSearching() const                             { return searching; }

    void            Layout() override                               { SyncSize(true); SyncSb(); }

    void            Paint(Draw& w)  override                        { Paint0(w); }
    void            PaintPage(Draw& w)                              { Paint0(w, true); }

    bool            Key(dword key, int count) override;
    virtual bool    VTKey(dword key, int count);
    virtual bool    UDKey(dword key, int count);
    virtual bool    NavKey(dword key, int count);

    TerminalCtrl&   MetaEscapesKeys(bool b = true)                  { if(b) metakeyflags |= MKEY_ESCAPE; else metakeyflags &= ~MKEY_ESCAPE; return *this; }
    TerminalCtrl&   MetaShiftsKeys(bool b = true)                   { if(b) metakeyflags |= MKEY_SHIFT;  else metakeyflags &= ~MKEY_SHIFT;  return *this; }
    TerminalCtrl&   MetaKeyDoesNothing()                            { modes.Set(XTALTESCM, false); metakeyflags = MKEY_NONE; return *this; }

    TerminalCtrl&   TreatOptionAsMeta(bool b = true)                { optionasmeta = b; return *this; }
    bool            IsOptionTreatedAsMeta() const                   { return optionasmeta && (metakeyflags != MKEY_NONE || modes[XTALTESCM]); }

    void            LeftDown(Point pt, dword keyflags) override;
    void            LeftUp(Point pt, dword keyflags) override;
    void            LeftDrag(Point pt, dword keyflags) override;
    void            LeftDouble(Point pt, dword keyflags) override;
    void            LeftTriple(Point pt, dword keyflags) override;
    void            MiddleDown(Point pt, dword keyflags) override;
    void            MiddleUp(Point pt, dword keyflags) override;
    void            RightDown(Point pt, dword keyflags) override;
    void            RightUp(Point pt, dword keyflags) override;
    void            MouseMove(Point pt, dword keyflags) override;
    void            MouseWheel(Point pt, int zdelta, dword keyflags) override;
    Image           MouseEvent(int event, Point pt, int zdelta, dword keyflags) override;
    void            VTMouseEvent(Point pt, dword event, dword keyflags, int zdelta = 0);

    bool            IsMouseOverImage() const                        { return IsMouseOverImage(GetMousePagePos()); }
    bool            IsMouseOverHyperlink() const                    { return IsMouseOverHyperlink(GetMousePagePos()); }
    bool            IsMouseOverAnnotation() const                   { return IsMouseOverAnnotation(GetMousePagePos()); }
    bool            IsMouseOverHypertext() const                    { return IsMouseOverHyperlink() || IsMouseOverAnnotation(); }

    bool            IsTracking() const                              { return IsMouseTracking(GetMouseFlags()); }
    TerminalCtrl&   OverrideTracking(dword modifiers)               { overridetracking = modifiers; return *this; }

    Point           GetMousePagePos() const                         { Point pt = GetMouseViewPos(); return ClientToPagePos(pt); }
    int             GetMousePagePosAsIndex() const                  { return PagePosToIndex(GetMousePagePos()); }

    const VTCell&   GetCellAtMousePos() const                       { return page->FetchCell(GetMousePagePos()); }
    const VTCell&   GetCellAtCursorPos() const                      { return page->GetCell(); };

    String          GetHyperlinkUri()                               { return GetHyperlinkURI(mousepos, true); }
    String          GetAnnotationText()                             { return GetAnnotation(mousepos, true);   }
    Image           GetInlineImage()                                { return GetInlineImage(mousepos, true);  }

    void            AddAnnotation(const String& s);
    void            AddAnnotation();
    void            EditAnnotation();
    void            DeleteAnnotation();

    void            DragAndDrop(Point pt, PasteClip& d) override;

    void            GotFocus() override                             { if(modes[XTFOCUSM]) PutCSI('I'); Refresh(); }
    void            LostFocus() override                            { if(modes[XTFOCUSM]) PutCSI('O'); Refresh(); }

    void            RefreshDisplay();

    Rect            GetCaret() const override                       { return caret.IsBlinking() ? caretrect : Null; }

    void            BeginSelectorMode();
    void            EndSelectorMode();
    bool            IsSelectorMode() const                          { return selectormode; }

    virtual void    ProcessSelectorKey(dword key, int count);

    Image           CursorImage(Point p, dword keyflags) override;

    void            SetDeviceId(const String& s)                    { deviceid = s;   }
    void            AnswerBackMessage(const String& s)              { answerback = s; }

    void            FlashDisplay(int ms = 100);

    void            Serialize(Stream& s) override;
    void            Jsonize(JsonIO& jio) override;
    void            Xmlize(XmlIO& xio) override;

    static void     ClearImageCache();
    static void     SetImageCacheMaxSize(int maxsize, int maxcount);

protected:
    virtual void    PreParse()                                      { }
    virtual void    PostParse()                                     { ScheduleRefresh(); }

    const VTPage&   GetPage() const                                 { return *page; }
    const VTCell&   GetAttrs() const                                { return cellattrs;  }
    int             GetSbPos() const                                { return IsAlternatePage() ? 0 : sb; }
    Point           GetCursorPos() const                            { return --page->GetPos(); /* VT cursor position is 1-based */ }
    Rect            MakeCaretRect(Point pt, const VTCell& cell) const;

    // Selector stuff...
    enum TextSelectionTypes : dword {
        SEL_NONE    = 0,
        SEL_TEXT    = 1,
        SEL_RECT    = 2,
        SEL_WORD    = 3,
        SEL_LINE    = 4
    };

    Rect        GetSelectionRect() const;
    WString     GetSelectedText() const;

    void         SetSelection(Point  pl, Point ph, dword selflag, bool multiclick = false);
    bool         GetSelection(Point& pl, Point& ph) const;
    bool         GetLineSelection(const Point& pt, Point& pl, Point& ph) const;
    virtual bool GetWordSelection(const Point& pt, Point& pl, Point& ph) const;

    void        ClearSelection();
    bool        IsSelected(Point pt) const;

    Point       ClientToPagePos(Point pt, bool ignoresb = false) const;
    Point       SelectionToPagePos(Point pt) const;
    void        SetSelPos(Point pt);

private:
    void        InitParser(AnsiParser& vts);

    void        SyncedRefresh(bool enable = false);

    void        SyncPage(bool notify = true);
    void        SwapPage();

    void        ScheduleRefresh();

    void        Blink(bool b);

    void        Scroll();
    void        SyncSb(bool forcescroll = false);

    void        SyncSize(bool notify = true);

    Rect        GetViewRect() const                             { return Rect(GetView().GetSize()); }

    Tuple<String, Size> GetSizeHint();
    void        RefreshSizeHint();

    Rect        GetCaretRect() const;
    Rect        GetSelectorCaretRect() const;
    void        PlaceCaret(bool scroll = false);

    void        NormalizeSelection();
    
    void        GetWordPosL(const VTLine& line, Point& pl) const;
    void        GetWordPosH(const VTLine& line, Point& ph) const;
    bool        IsWord(VTCell& ch, bool iswrapped);

    Point       SnapWordCursor(Point cursor, Size psz, dword dir, Point& anchor, Point& selpos);
    Point       SnapCursor(Point p, Size psz, dword k, Point& anchor, Point& selpos);


    bool        IsMouseTracking(dword keyflags) const;
    bool        IsMouseOverImage(Point pt) const                { return !IsSelected(pt) && page->FetchCell(pt).IsImage(); }
    bool        IsMouseOverHyperlink(Point pt) const            { return !IsSelected(pt) && page->FetchCell(pt).IsHyperlink(); }
    bool        IsMouseOverAnnotation(Point pt) const           { return !IsSelected(pt) && page->FetchCell(pt).IsAnnotation(); }
    bool        IsMouseOverHypertext(Point pt) const            { return IsMouseOverHyperlink() || IsMouseOverAnnotation(); }

    void        HighlightHypertext(Point pt);

    Image       GetInlineImage(Point pt, bool modifier);
    String      GetHypertextContent(Point pt, bool modifier);
    String      GetHyperlinkURI(Point pt, bool modifier)        { return IsMouseOverHyperlink() ? GetHypertextContent(pt, modifier) : Null; }
    String      GetAnnotation(Point pt, bool modifier)          { return IsMouseOverAnnotation() ? GetHypertextContent(pt, modifier) : Null; }
    bool        SelectAnnotatedCells(Point pt, const Event<VTCell&>& fn);

    void        ShowAnnotation(Point pt, const String& s);
    void        HideAnnotation();

    void        Search(const WString& s, int begin, int end, bool visibleonly, bool co,
                                  Gate<const VectorMap<int, WString>&, const WString&> fn);

private:
    using       ImagePart  = Tuple<dword, Point, Rect>;
    using       ImageParts = Vector<ImagePart>;

    struct ImageString : Moveable<ImageString> {
        enum Protocol : dword {
            SIXEL  = 0,
            RASTER = 1,
            RGB    = 2,
            RGBA   = 3,
        };

        enum Flags : dword {
            NONE         = 0,
            KEEPRATIO    = 1 << 0,
            COMPRESSED   = 1 << 1,
            NOBACKGROUND = 1 << 2,
            ENCODED      = 1 << 3,
        };

        int64                 id       = 0;
        String                data     = Null;
        Size                  size     = Null;
        Protocol              format   = SIXEL;
        dword                 flags    = KEEPRATIO;
        SixelStream::Palette *palette  = nullptr;

        ImageString&          FmtSixel()                  { format = SIXEL; return *this; }
        ImageString&          FmtRaster()                 { format = RASTER; return *this; }
        ImageString&          FmtRGB()                    { format = RGB; return *this; }
        ImageString&          FmtRGBA()                   { format = RGBA; return *this; }

        ImageString&          KeepRatio(bool b = true)    { flags = (flags & ~KEEPRATIO) | (-dword(b) & KEEPRATIO); return *this; }
        ImageString&          Compressed(bool b = true)   { flags = (flags & ~COMPRESSED) | (-dword(b) & COMPRESSED); return *this; }
        ImageString&          Transparent(bool b = true)  { flags = (flags & ~NOBACKGROUND) | (-dword(b) & NOBACKGROUND); return *this; }
        ImageString&          Encoded(bool b = true)      { flags = (flags & ~ENCODED) | (-dword(b) & ENCODED); return *this; }

        bool IsSixel() const                              { return format == SIXEL; }
        bool IsRaster() const                             { return format == RASTER; }
        bool IsRGB() const                                { return format == RGB;  }
        bool IsRGBA() const                               { return format == RGBA; }
        bool IsRaw() const                                { return format == RGB || format == RGBA; }
        bool IsKeepRatio() const                          { return flags & KEEPRATIO; }
        bool IsCompressed() const                         { return flags & COMPRESSED; }
        bool IsTransparent() const                        { return flags & NOBACKGROUND; }
        bool IsEncoded() const                            { return flags & ENCODED; }

        dword GetHashValue() const                        { return FoldHash(CombineHash(id, data, size, (format << 8) | (flags & 0xFF))); }

        void  Clear()                                     { id = 0; data = Null; size = Null; format = SIXEL; flags = KEEPRATIO; palette = nullptr; }
        bool  IsNullInstance() const                      { return Upp::IsNull(data); }

        ImageString()                                     { Clear(); }
        ImageString(const Nuller&)                        { Clear(); }
        ImageString(String&& s)                           { Clear(); data = pick(s); }
    }   chunkedimage;                                     // For generic chunked-images (currently used only by Kitty)

    struct InlineImageMaker : LRUCache<InlineImage>::Maker {
        dword   id;
        const   Size& fontsize;
        const   ImageString& imgs;
        String  Key() const override;
        int     Make(InlineImage& imagedata) const override;
        InlineImageMaker(int i, const ImageString& s, const Size& sz)
        : id(i)
        , fontsize(sz)
        , imgs(s)
        {
        }
    };

    void        Paint0(Draw& w, bool print = false);
    void        PaintSizeHint(Draw& w);

    void        PaintImages(Draw& w, ImageParts& parts, const Size& csz);
    void        CollectImage(ImageParts& ip, int x, int y, const VTCell& cell, const Size& sz);
    void        OptimizeImageParts(ImageParts& ip);
    
    void        RenderImage(const ImageString& simg, bool scroll = true);
    InlineImage GetCachedImageData(dword id, const ImageString& simg, const Size& csz);

    dword       RenderHypertext(const String& uri);
    String      GetCachedHypertext(dword id, const String& data = Null);

private:
    enum ModifierKeyFlags : dword {
        MKEY_NONE   = 0,
        MKEY_ESCAPE = 1,
        MKEY_SHIFT  = 2
    };

    enum ClipboardAccessFlags : dword {
        CLIP_NONE   = 0,
        CLIP_READ   = 1,
        CLIP_WRITE  = 2
    };

    Gate<const VTCell&> cellfilter;
    const Display *imgdisplay;
    SixelStream::Palette         sixelpalette; // Shared palette
    VScrollBar  sb;
    Scroller    scroller;
    Point       mousepos;
    Font        font             = Monospace();
    byte        charset;
    Rect        caretrect;
    Point       anchor           = Null;
    Point       selpos           = Null;
    Point       selbegin         = Null;
    Point       selend           = Null;
    Point       cursor           = Null;
    dword       seltype          = SEL_NONE;
    bool        selectormode     = false;
    bool        selecting        = false;
    bool        multiclick       = false;
    bool        ignorescroll     = false;
    bool        mousehidden      = false;
    bool        searching        = false;
    bool        resizing         = false;
    bool        hinting          = false;
    bool        flashing         = false;
    bool        blinking         = false;
    int         blinkinterval    = 500;
    int         wheelstep        = GUI_WheelScrollLines();
    int         metakeyflags     = MKEY_ESCAPE;
    int         clipaccess       = CLIP_NONE;
    dword       activehtext      = 0;
    dword       prevhtext        = 0;
    int         overridetracking = K_SHIFT_CTRL;
    Size        padding          = { 0, 0 };
    int         brightness       = 100;

    bool        eightbit;
    bool        reversewrap;
    bool        keynavigation;
    bool        legacycharsets;
    bool        scrolltoend;
    bool        alternatescroll;
    bool        pcstylefunctionkeys;
    bool        userdefinedkeys;
    bool        userdefinedkeyslocked;
    bool        windowactions;
    bool        windowreports;
    bool        sixelimages;
    bool        jexerimages;
    bool        iterm2images;
    bool        kittyimages;
    bool        hyperlinks;
    bool        annotations;
    bool        delayedrefresh;
    bool        lazyresize;
    bool        sizehint;
    bool        nobackground;
    bool        intensify;
    bool        blinkingtext;
    bool        dynamiccolors;
    bool        adjustcolors;
    bool        lightcolors;
    bool        hidemousecursor;
    bool        highlight;
    bool        notifyprogress;
    bool        ambiguouschartowide;
    bool        semanticinformation;
    bool        allowscreenchecksum;
    bool        optionasmeta;
// Down below is the emulator stuff, formerley known as "Console"...

private:
    VTPage*     page;

private:
    Color       GetColorFromIndex(const VTCell& cell, int which) const;
    void        SetInkAndPaperColor(const VTCell& cell, Color& ink, Color& paper);
    void        ReportANSIColor(int opcode, int index, const Color& c);
    void        ReportDynamicColor(int opcode, const Color& c);
    void        SetProgrammableColors(const AnsiParser::Sequence& seq, int opcode);
    void        ResetProgrammableColors(const AnsiParser::Sequence& seq, int opcode);
    bool        SetSaveColor(int index, const Color& c);
    bool        ResetLoadColor(int index);
    void        ParseExtendedColors(VTCell& attrs, const Vector<String>& opcodes, int& index);

    VectorMap<int, Color> savedcolors;
    Color       colortable[MAX_COLOR_COUNT];

    struct ColorTableSerializer {
        Color   *table;
        void    Serialize(Stream& s);
        void    Jsonize(JsonIO& jio);
        void    Xmlize(XmlIO& xio);
        ColorTableSerializer(Color *ct) : table(ct) {}
    };

private:
    template <class T>
    void PutCharsPick(const T *chars, int length, int width);
    void        PutChars(const int *unicode, const byte *ascii, int length);
    void        PutChar(int chr);

    int         LookupChar(int c);
    bool        CharsNeedLookup();

    void        ParseControlChars(byte c)                                               { DispatchCtl(c); }
    void        ParseEscapeSequences(const AnsiParser::Sequence& seq);
    void        ParseCommandSequences(const AnsiParser::Sequence& seq);
    void        ParseDeviceControlStrings(const AnsiParser::Sequence& seq);
    void        ParseOperatingSystemCommands(const AnsiParser::Sequence& seq);
    void        ParseApplicationProgrammingCommands(const AnsiParser::Sequence& seq);

    bool        Convert7BitC1To8BitC1(const AnsiParser::Sequence& seq);

    void        ClearPage(const AnsiParser::Sequence& seq, dword flags);
    void        ClearLine(const AnsiParser::Sequence& seq, dword flags);
    void        ClearTabs(const AnsiParser::Sequence& seq);

    void        ReportMode(const AnsiParser::Sequence& seq);
    void        ReportDeviceStatus(const AnsiParser::Sequence& seq);
    void        ReportDeviceParameters(const AnsiParser::Sequence& seq);
    void        ReportDeviceAttributes(const AnsiParser::Sequence& seq);
    void        ReportExtendedDeviceAttributes(const AnsiParser::Sequence& seq);
    void        ReportControlFunctionSettings(const AnsiParser::Sequence& seq);
    void        ReportRectAreaChecksum(const AnsiParser::Sequence &seq);
    void        ReportPresentationState(const AnsiParser::Sequence& seq);

    void        RestorePresentationState(const AnsiParser::Sequence& seq);

    void        SelectGraphicsRendition(const AnsiParser::Sequence& seq);
    void        SetGraphicsRendition(VTCell& attrs, const Vector<String>& opcodes);
    void        InvertGraphicsRendition(VTCell& attrs, const Vector<String>& opcodes);
    String      GetGraphicsRenditionOpcodes(const VTCell& attrs);

    void        ParseExtendedUnderlines(VTCell& attrs, const Vector<String>& opcodes, int& index);

    void        ParseiTerm2Protocols(const AnsiParser::Sequence& seq);

    void        ParseTerminalCtrlProtocols(const AnsiParser::Sequence& seq);

    void        ParseConEmuProtocols(const AnsiParser::Sequence& seq);

//    void        ParseKittyProcotocls(const AnsiParser::Sequence& seq);

    void        ParseSixelGraphics(const AnsiParser::Sequence& seq);
    void        ParseJexerGraphics(const AnsiParser::Sequence& seq);
    bool        ParseiTerm2Graphics(const AnsiParser::Sequence& seq);
    bool        ParseKittyGraphics(const AnsiParser::Sequence& seq);

    bool        ParseItem2FeatureReport(const AnsiParser::Sequence& seq);
    bool        ParseiTerm2BackgroundChange(const AnsiParser::Sequence& seq);

    void        ParseHyperlinks(const AnsiParser::Sequence& seq);

    bool        ParseiTerm2Annotations(const AnsiParser::Sequence& seq);
    void        ParseTerminalCtrlAnnotations(const AnsiParser::Sequence& seq);

    void        ParseConEmuProgressEvent(const AnsiParser::Sequence& seq);

    void        ParseClipboardRequests(const AnsiParser::Sequence& seq);

    void        ParseWorkingDirectoryChangeRequest(const AnsiParser::Sequence& seq);
    void        ParseSemanticInformation(const AnsiParser::Sequence& seq);
    void        ParseConEmuWorkingDirectoryChangeRequest(const AnsiParser::Sequence& seq);
    void        ParseConEmuMessageBoxMessage(const AnsiParser::Sequence& seq);

	void        ParseProgramStatus(const AnsiParser::Sequence& seq);
	
    void        ParseMinttyFontGlyphCoverageRequest(const AnsiParser::Sequence& seq);

    void        SetCaretStyle(const AnsiParser::Sequence& seq);

    void        SetProgrammableLEDs(const AnsiParser::Sequence& seq);

    void        SetDeviceConformanceLevel(const AnsiParser::Sequence& seq);

    void        SetUserDefinedKeys(const AnsiParser::Sequence& seq);

    void        ReportXTermCapabilities(const AnsiParser::Sequence& seq);

    void        CopyRectArea(const AnsiParser::Sequence& seq);
    void        FillRectArea(const AnsiParser::Sequence& seq);
    void        ClearRectArea(const AnsiParser::Sequence& seq, bool selective = false);
    void        SelectRectAreaAttrsChangeExtent(const AnsiParser::Sequence& seq);
    void        ChangeRectAreaAttrs(const AnsiParser::Sequence& seq, bool invert);

    void        HandleWindowOpsRequests(const AnsiParser::Sequence& seq);
    void        WindowMoveRequest(TopWindow *w, int x, int y);
    void        WindowResizeRequest(TopWindow *w, int cx, int cy);
    void        WindowPageResizeRequest(TopWindow *w, int cx, int cy);
    void        WindowMaximizeHorzRequest(TopWindow *w);
    void        WindowMaximizeVertRequest(TopWindow *w);

    void        SetHorizontalMargins(const AnsiParser::Sequence& seq);
    void        SetVerticalMargins(const AnsiParser::Sequence& seq);
    void        SetLinesPerPage(const AnsiParser::Sequence& seq);

    void        SetColumns(int cols)                                { WhenSetSize(PageSizeToClient(Size(cols, page->GetSize().cy))); }
    void        SetRows(int rows)                                   { WhenSetSize(PageSizeToClient(Size(page->GetSize().cx, rows))); }

    void        SetDECStyleCellProtection(bool b)                   { page->Attributes(cellattrs.ProtectDEC(b)); }
    dword       GetDECStyleFillerFlags() const;
    void        SetISOStyleCellProtection(bool b)                   { page->Attributes(cellattrs.ProtectISO(b)); }
    dword       GetISOStyleFillerFlags() const;

    void        Backup(bool tpage = true, bool csets = true, bool attrs = true);
    void        Restore(bool tpage = true, bool csets = true, bool attrs = true);

    void        SetEmulation(int level, bool reset = true);

    void        Reset(bool full);

    void        AlternateScreenBuffer(bool b);

    void        VT52MoveCursor();   // VT52 direct cursor addressing.

private:
    AnsiParser  parser;
    VTPage      dpage;
    VTPage      apage;
    VTCell      cellattrs;
    VTCell      cellattrs_backup;
    String      out;
    String      answerback;
    String      deviceid;
    byte        clevel;
    bool        streamfill:1;

private:
    void        SetPageSize(Size sz)                            { page->SetSize(sz); }
    VTPage&     GetDefaultPage()                                { return dpage; }
    VTPage&     GetAlternatePage()                              { return apage; }

    TerminalCtrl&   Put0(const String& s, int cnt = 1);
    TerminalCtrl&   Put0(int c, int cnt = 1);

protected:
    bool        IsDefaultPage() const                           { return page == &dpage; }
    bool        IsAlternatePage() const                         { return page == &apage; }


    TerminalCtrl&   Put(const WString& s, int cnt = 1);
    TerminalCtrl&   Put(int c, int cnt = 1);
    TerminalCtrl&   PutRaw(const String& s, int cnt = 1);
    TerminalCtrl&   PutESC(const String& s, int cnt = 1);
    TerminalCtrl&   PutESC(int c, int cnt = 1);
    TerminalCtrl&   PutCSI(const String& s, int cnt = 1);
    TerminalCtrl&   PutCSI(int c, int cnt = 1);
    TerminalCtrl&   PutOSC(const String& s, int cnt = 1);
    TerminalCtrl&   PutOSC(int c, int cnt = 1);
    TerminalCtrl&   PutDCS(const String& s, int cnt = 1);
    TerminalCtrl&   PutDCS(int c, int cnt = 1);
    TerminalCtrl&   PutAPC(const String& s, int cnt = 1);
    TerminalCtrl&   PutAPC(int c, int cnt = 1);
    TerminalCtrl&   PutSS2(const String& s, int cnt = 1);
    TerminalCtrl&   PutSS2(int c, int cnt = 1);
    TerminalCtrl&   PutSS3(const String& s, int cnt = 1);
    TerminalCtrl&   PutSS3(int c, int cnt = 1);
    TerminalCtrl&   PutEncoded(const WString& s, bool noctl = false);
    TerminalCtrl&   PutEol();

    void        Flush();
    void        CancelOut()                                     { out.Clear(); }

private:
    void        DisplayAlignmentTest();
    int         ReadInt(const String& s, int def);

private:
    bool        GetUDKString(dword key, String& val);

private:
    VectorMap<dword, String> udk;

private:
    Bits        modes;

private:
     // ANSI modes.
    void        ANSIkam(bool b);
    void        ANSIcrm(bool b);
    void        ANSIirm(bool b);
    void        ANSIsrm(bool b);
    void        ANSIlnm(bool b);
    void        ANSIerm(bool b);

    // DEC private modes.
    void        DECanm(bool b);
    void        DECarm(bool b);
    void        DECawm(bool b);
    void        DECbkm(bool b);
    void        DECckm(bool b);
    void        DECcolm(bool b);
    void        DECcolma(bool b);
    void        DECkpam(bool b);
    void        DEClrmm(bool b);
    void        DECom(bool b);
    void        DECsclm(bool b);
    void        DECscnm(bool b);
    void        DECsdm(bool b);
    void        DECtcem(bool b);

    // Private mode extensions.
    void        XTasbm(int mode, bool b);
    void        XTanymm(bool b);
    void        XTascm(bool b);
    void        XTbrpm(bool b);
    void        XTdragm(bool b);
    void        XTfocusm(bool b);
    void        XTaltkeym(bool b);
    void        XTpcfkeym(bool b);
    void        XTrewrapm(bool b);
    void        XTsgrmm(bool b);
    void        XTsgrpxmm(bool b);
    void        XTsrcm(bool b);
    void        XTspreg(bool b);
    void        XTutf8mm(bool b);
    void        XTx10mm(bool b);
    void        XTx11mm(bool b);
    void        XTresizerep(bool b);
    void        XTscrlbar(bool b);
    void        XTsyncout(bool b);

    void        SetMode(const AnsiParser::Sequence& seq, bool enable);

    using CbControl  = Tuple<byte, byte, Event<TerminalCtrl&, byte> >;
    using CbFunction = Tuple<byte, byte, Event<TerminalCtrl&, const AnsiParser::Sequence&> >;
    using CbMode     = Tuple<word, byte, byte, Event<TerminalCtrl&, int, bool> >;

    const CbFunction* FindFunctionPtr(const AnsiParser::Sequence& seq);
    const CbMode*     FindModePtr(word modenum, byte modetype);
    void              DispatchCtl(byte ctl);

private:
    // Key manipulation and VT and PC-style function keys support.
    struct FunctionKey : Moveable<FunctionKey> {
        enum Type : dword { Cursor, EditPad, NumPad, Programmable, Function };
        dword       type;
        dword       level;
        const char* code;
        const char* altcode;

        FunctionKey(dword type, dword level, const char *code, const char *altcode = nullptr)
        : type(type)
        , level(level)
        , code(code)
        , altcode(altcode)
        {
        }
    };

    bool ProcessKey(dword key, bool ctrlkey, bool altkey, int count);
    bool ProcessVTStyleFunctionKey(const FunctionKey& k, dword modkeys, int count);
    bool ProcessPCStyleFunctionKey(const FunctionKey& k, dword modkeys, int count);

public:
    // DEC and xterm style caret (cursor) support.
    class Caret {
        int       style;
        bool      blinking;
        bool      locked;
    public:
        enum : int
        {
            BLOCK = 0,
            BEAM,
            UNDERLINE
        };
        Event<> WhenAction;
        void    Set(int style_, bool blink);
        Caret&  Block(bool blink = true)                        { Set(BLOCK, blink); return *this; }
        Caret&  Beam(bool blink = true)                         { Set(BEAM, blink);  return *this; }
        Caret&  Underline(bool blink = true)                    { Set(UNDERLINE, blink); return *this; }
        Caret&  Blink(bool b = true)                            { if(!locked) { blinking = b; WhenAction(); }; return *this; }
        Caret&  Lock(bool b = true)                             { locked = b; return *this; }
        Caret&  Unlock()                                        { return Lock(false); }
        int     GetStyle() const                                { return style;    }
        bool    IsBlinking() const                              { return blinking; }
        bool    IsLocked() const                                { return locked;   }
        void    Serialize(Stream& s);
        void    Jsonize(JsonIO& jio);
        void    Xmlize(XmlIO& xio);
        Caret();
        Caret(int style, bool blink, bool lock);
    };

private:
    Caret       caret, caretbackup;

public:
    // Terminal legacy character sets ("G-set") support.
    class GSets {
        byte  g[4];
        byte  d[4];
        byte  ss;
        int   l, r;
    public:
        GSets&     G0toGL()                                     { l = 0; return *this; }
        GSets&     G1toGL()                                     { l = 1; return *this; }
        GSets&     G2toGL()                                     { l = 2; return *this; }
        GSets&     G3toGL()                                     { l = 3; return *this; }
        GSets&     G0toGR()                                     { r = 0; return *this; }
        GSets&     G1toGR()                                     { r = 1; return *this; }
        GSets&     G2toGR()                                     { r = 2; return *this; }
        GSets&     G3toGR()                                     { r = 3; return *this; }

        GSets&     G0(byte c)                                   { g[0] = c; return *this; }
        GSets&     G1(byte c)                                   { g[1] = c; return *this; }
        GSets&     G2(byte c)                                   { g[2] = c; return *this; }
        GSets&     G3(byte c)                                   { g[3] = c; return *this; }
        GSets&     SS(byte c)                                   { ss   = c; return *this; }
        GSets&     Broadcast(byte c)                            { g[0] = g[1] = g[2] = g[3] = c; return *this; }

        byte        Get(int c, bool allowgr = true) const       { return c < 0x80 || !allowgr ? g[l] : g[r]; }

        int         GetGLNum()                                  { return l; }
        int         GetGRNum()                                  { return r; }

        byte        GetGL() const                               { return g[l]; }
        byte        GetGR() const                               { return g[r]; }
        byte        GetG0() const                               { return g[0]; }
        byte        GetG1() const                               { return g[1]; }
        byte        GetG2() const                               { return g[2]; }
        byte        GetG3() const                               { return g[3]; }
        byte        GetSS() const                               { return ss;   }

        void        ConformtoANSILevel1();
        void        ConformtoANSILevel2();
        void        ConformtoANSILevel3();

        GSets&      ResetG0()                                   { g[0] = d[0]; return *this; }
        GSets&      ResetG1()                                   { g[1] = d[1]; return *this; }
        GSets&      ResetG2()                                   { g[2] = d[2]; return *this; }
        GSets&      ResetG3()                                   { g[3] = d[3]; return *this; }

        void        Reset();
        void        Serialize(Stream& s);
        void        Jsonize(JsonIO& jio);
        void        Xmlize(XmlIO& xio);

        GSets(byte defgset = CHARSET_ISO8859_1);
        GSets(byte g0, byte g1, byte g2, byte g3);
    };

    void            SetLegacyCharsets(GSets newgsets)           { gsets = newgsets;  }
    const GSets&    GetLegacyCharsets() const                   { return gsets;      }
    TerminalCtrl&   LegacyCharsets(bool b = true)               { legacycharsets = b; return *this; }
    TerminalCtrl&   NoLegacyCharsets()                          { return LegacyCharsets(false); }

private:
    byte            ResolveVTCharset(byte cs)                   { return ResolveCharset(legacycharsets ? cs : charset); }
    int             DecodeCodepoint(int c, byte gset);
    int             EncodeCodepoint(int c, byte gset);
    WString         DecodeDataString(const String& s);
    String          EncodeDataString(const WString& ws);

private:
    GSets           gsets;
    GSets           gsets_backup;


    // Currently supported ANSI and private terminal modes.

    enum TerminalModes : byte
    {
        GATM = 0,
        KAM,
        CRM,
        IRM,
        SRTM,
        ERM,
        VEM,
        HEM,
        PUM,
        SRM,
        FEAM,
        FETM,
        MATM,
        TTM,
        SATM,
        TSM,
        EBM,
        LNM,
        DECANM,
        DECARM,
        DECAWM,
        DECBKM,
        DECCKM,
        DECCOLM,
        DECCOLMA,
        DECKPAM,
        DECLRMM,
        DECOM,
        DECSCLM,
        DECSCNM,
        DECSDM,
        DECTCEM,
        XTASBM,
        XTASCM,
        XTBRPM,
        XTDRAGM,
        XTANYMM,
        XTFOCUSM,
        XTALTESCM,
        XTPCFKEYM,
        XTREWRAPM,
        XTSPREG,
        XTSRCM,
        XTSGRMM,
        XTSGRPXMM,
        XTUTF8MM,
        XTX10MM,
        XTX11MM,
        XTSHOWSB,
        XTGRAPHEME,
        XTSYNCOUT,
        XTRESIZEREP,
        XTSCRLBAR,
        VTMODECOUNT
    };
};

// Custom displays.

const Display& NormalImageCellDisplay();
const Display& ScaledImageCellDisplay();

// Color formatters and converters.

class ConvertHashColorSpec : public Convert {
public:
    ConvertHashColorSpec() {}
    int     Filter(int chr) const override;
    Value   Scan(const Value& text) const override;
    Value   Format(const Value& q) const override;
};

class ConvertRgbColorSpec : public Convert {
public:
    ConvertRgbColorSpec() {}
    int     Filter(int chr) const override;
    Value   Scan(const Value& text) const override;
    Value   Format(const Value& q) const override;
};

class ConvertCmykColorSpec : public Convert {
public:
    ConvertCmykColorSpec() {}
    int     Filter(int chr) const override;
    Value   Scan(const Value& text) const override;
    Value   Format(const Value& q) const override;
};

class ConvertColor : public Convert {
public:
    Value   Scan(const Value& text) const override;
    Value   Format(const Value& q) const override;
};

// Legacy charsets.

extern byte CHARSET_DEC_VT52;   // DEC VT52 graphics character set.
extern byte CHARSET_DEC_DCS;    // DEC VT100+ line drawing character set.
extern byte CHARSET_DEC_MCS;    // DEC VT200+ multinational character set.
extern byte CHARSET_DEC_TCS;    // DEC VT300+ technical character set.

INITIALIZE(DECGSets);
}
#endif