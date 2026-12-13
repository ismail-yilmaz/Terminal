#include "Terminal.h"

#define LLOG(x)     // RLOG("TerminalCtrl (#" << this << "]: " << x)
#define LTIMING(x)	// RTIMING(x)

namespace Upp {

void TerminalCtrl::InitParser(AnsiParser& vts)
{
	vts.ParametrizePayload().Reset();
	vts.WhenCtl = [this](byte c) { ParseControlChars(c); };
	vts.WhenEsc = [this](const AnsiParser::Sequence& seq) { ParseEscapeSequences(seq); };
	vts.WhenCsi = [this](const AnsiParser::Sequence& seq) { ParseCommandSequences(seq); };
	vts.WhenDcs = [this](const AnsiParser::Sequence& seq) { ParseDeviceControlStrings(seq); };
	vts.WhenOsc = [this](const AnsiParser::Sequence& seq) { ParseOperatingSystemCommands(seq); };
	vts.WhenApc = [this](const AnsiParser::Sequence& seq) { ParseApplicationProgrammingCommands(seq); };
	vts.WhenChr = [this](const int* unicode, const byte* ascii, int length) { PutChars(unicode, ascii, length); };
}

Upp::TerminalCtrl& TerminalCtrl::Set8BitMode(bool b)
{
	eightbit = b;

	LLOG(Format("Device IO is set to: %d-bits mode.", Is8BitMode() ? 8 : 7 ));
	return *this;
}

void TerminalCtrl::SetEmulation(int level, bool reset)
{
	if(reset)
		SoftReset();

	if((clevel = clamp(level, int(LEVEL_0), int(LEVEL_4))) == (int) LEVEL_0)
		DECanm(false);

	LLOG(Format("Device conformance level is set to: %d", (int) clevel));
}

void TerminalCtrl::Reset(bool full)
{
	LLOG("Performing " << (full ? "full" : "soft") << " reset...");

	if(full) {
		AlternateScreenBuffer(false);
		DECcolma(true);
		DECcolm(false);
		dpage.Reset();
		apage.Reset();
		gsets_backup.Reset();
		cellattrs_backup = Null;
		dpage.WhenUpdate();
		parser.Reset();
	}
	else {
		apage.Discard();
		dpage.Discard();
	}

	gsets.Reset();

	cellattrs.Clear();

	udk.Clear();

	modes.Clear();

	modes.Set(SRM);
	modes.Set(DECTCEM);
	modes.Set(DECANM);
	modes.Set(DECAWM);
	modes.Set(DECCOLMA);
	modes.Set(XTSPREG);

	dpage.SetTabs(8);
	dpage.Displaced(false);
	dpage.AutoWrap(true);
	dpage.ReverseWrap(false);

	apage.SetTabs(8);
	apage.Displaced(false);
	apage.AutoWrap(true);
	apage.ReverseWrap(false);

	caret = Caret();
	caret.WhenAction = [this] { ScheduleRefresh(); };

	CancelOut();
	WhenReset(full);
}

void TerminalCtrl::Backup(bool tpage, bool csets, bool attrs)
{
	if(tpage)
		page->Backup();
	if(attrs)
		cellattrs_backup = cellattrs;
	if(csets) {
		gsets_backup  = gsets;
		gsets.Reset();
	}
}

void TerminalCtrl::Restore(bool tpage, bool csets, bool attrs)
{
	if(tpage)
		page->Restore();
	if(attrs) {
		cellattrs = cellattrs_backup;
		cellattrs_backup = Null;
	}
	if(csets) {
		gsets = gsets_backup;
		gsets_backup.Reset();
	}
}

void TerminalCtrl::PutChar(int chr)
{
	LTIMING("PutChar");

	VTCell cell = cellattrs;
	cell.chr = CharsNeedLookup() ? LookupChar(chr) : chr;

	if(!modes[IRM])
		page->AddCell(cell);
	else
		page->InsertCell(cell);
}

template <class T>
void TerminalCtrl::PutCharsPick(const T *chars, int length, int width)
{
	LTIMING("PutCharsPick");

	if(!length)
		return;

	if(length == 1) {
		PutChar(chars[0]);
		return;
	}

	// ~32% speedup on bulk text processing
	bool passthrough = !CharsNeedLookup();

	if(!modes[IRM]) {
		Buffer<VTCell> cells(length, cellattrs);
		if(passthrough)
			for(int i = 0; i < length; i++)
				cells[i].chr = chars[i];
		else
			for(int i = 0; i < length; i++)
				cells[i].chr = LookupChar(chars[i]);

		page->AddCells(cells, length, width);
	}
	else {
		VTCell cell = cellattrs;
		if(passthrough)
			for(int i = 0; i < length; i++) {
				cell.chr = chars[i];
				page->InsertCell(cell);
			}
		else
			for(int i = 0; i < length; i++) {
				cell.chr = LookupChar(chars[i]);
				page->InsertCell(cell);
			}
	// TODO: page->InsertCells(cells, length, width);
	}
}

void TerminalCtrl::PutChars(const int *unicode, const byte *ascii, int length)
{
	if(!length)
		return;

	if(ascii)
		PutCharsPick(ascii, length, 1);

	else
	if(unicode)
		PutCharsPick(unicode, length, 0);
}

void TerminalCtrl::Write(const void *data, int size, bool utf8)
{
	LTIMING("Write");

	if(size > 0) {
		PreParse();
		parser.Parse(data, size, utf8);
		PostParse();
	}
}

void TerminalCtrl::Flush()
{
	if(out.IsEmpty())
		return;

	LLOG("Flush() -> " << out.GetLength() << " bytes.");

	WhenOutput(out);
	if(!modes[SRM]) // Local echo on/off.
		Echo(out);
	out = Null;
}

TerminalCtrl& TerminalCtrl::Put0(int c, int cnt)
{
	if(cnt <= 0)
		return *this;

	bool bit8 = Is8BitMode();
	bool lvl2 = IsLevel2();
	c &= 0xFF;

	byte seq[2];
	int len = 0;

	if(c <= 0x7F) {
		seq[len++] = c;
	}
	else if(c <= 0x9F) {
		if(!bit8) seq[len++] = 0x1B;
		seq[len++] = bit8 ? c : c - 0x40;
	}
	else {
		seq[len++] = lvl2 ? c : c - 0x80;
	}

	while(cnt-- > 0)
		out.Cat(seq, len);

	return *this;
}

TerminalCtrl& TerminalCtrl::Put0(const String& s, int cnt)
{
	if(cnt <= 0 || s.IsEmpty())
		return *this;

	bool bit8 = Is8BitMode();
	bool lvl2 = IsLevel2();

	int slen = s.GetLength();

	// Max possible length is exactly double the string (if all chars are 0x80-0x9F)
	StringBuffer tb(slen * 2);
	char *t = ~tb;
	const byte *p = (const byte *) ~s;

	for(int i = 0; i < slen; i++) {
		byte c = p[i];
		if(c <= 0x7F)
			*t++ = c;
		else
		if(c <= 0x9F) {
			if(!bit8) *t++ = 0x1B;
			*t++ = bit8 ? c : c - 0x40;
		}
		else
			*t++ = lvl2 ? c : c - 0x80;
	}

	int tlen = (int)(t - ~tb);
	const char *tstr = ~tb;

	while(cnt-- > 0)
		out.Cat(tstr, tlen);

	return *this;
}

TerminalCtrl& TerminalCtrl::Put(const WString& s, int cnt)
{
	if(IsUtf8Mode()) {
		String txt = ToUtf8(s);
		while(cnt-- > 0) out.Cat(txt);
	}
	else
		Put0(s.ToString(), cnt);
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::Put(int c, int cnt)
{
	if(IsUtf8Mode()) {
		String s = ToUtf8(c);
		while(cnt-- > 0) out.Cat(s);
	}
	else
		Put0(c, cnt);
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutRaw(const String& s, int cnt)
{
	LLOG("PutRaw() -> " << s);

	while(cnt-- > 0) out.Cat(s);
	return *this;
}

TerminalCtrl& TerminalCtrl::PutESC(const String& s, int cnt)
{
	LLOG("PutESC() -> " << s);

	while(cnt-- > 0) { Put0(0x1B).Put0(s); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutESC(int c, int cnt)
{
	while(cnt-- > 0) { Put0(0x1B).Put0(c); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutCSI(const String& s, int cnt)
{
	LLOG("PutCSI() -> " << s);

	while(cnt-- > 0) { Put0(0x9B).Put0(s); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutCSI(int c, int cnt)
{
	while(cnt-- > 0) { Put0(0x9B).Put0(c); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutOSC(const String& s, int cnt)
{
	LLOG("PutOSC() -> " << s);

	while(cnt-- > 0) { Put0(0x9D).PutRaw(s).Put0(0x9C); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutOSC(int c, int cnt)
{
	while(cnt-- > 0) { Put0(0x9D).Put0(c).Put0(0x9C); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutDCS(const String& s, int cnt)
{
	LLOG("PutDCS() -> " << s);

	while(cnt-- > 0) { Put0(0x90).PutRaw(s).Put0(0x9C); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutDCS(int c, int cnt)
{
	while(cnt-- > 0) { Put0(0x90).Put0(c).Put0(0x9C); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutAPC(const String& s, int cnt)
{
	LLOG("PutAPC() -> " << s);

	while(cnt-- > 0) { Put0(0x9F).PutRaw(s).Put0(0x9C); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutAPC(int c, int cnt)
{
	while(cnt-- > 0) { Put0(0x9F).Put0(c).Put0(0x9C); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutSS2(const String& s, int cnt)
{
	LLOG("PutSS2() -> " << s);

	while(cnt-- > 0) { Put0(0x8E).Put0(s); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutSS2(int c, int cnt)
{
	while(cnt-- > 0) { Put0(0x8E).Put0(c); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutSS3(const String& s, int cnt)
{
	LLOG("PutSS3() -> " << s);

	while(cnt-- > 0) { Put0(0x8F).Put0(s); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutSS3(int c, int cnt)
{
	while(cnt-- > 0) { Put0(0x8F).Put0(c); }
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::PutEncoded(const WString& s, bool noctl)
{
	LTIMING("TerminalCtrl::PutEncoded");

	WString txt = s;

	if(!modes[LNM])
		txt.Replace("\r\n", "\r");

	auto sControlCharFilter = [](int c) -> int
	{
		return c * int(c > 0x20 || IsSpace(c));
	};

	return Put(noctl ? Filter(~txt, sControlCharFilter) : txt);
}

TerminalCtrl& TerminalCtrl::PutEol()
{
	Put0(modes[LNM] ? "\r\n" : "\r");
	Flush();
	return *this;
}

TerminalCtrl& TerminalCtrl::Echo(const String& s)
{
	if(s.GetLength()) {
		AnsiParser echoparser;
		InitParser(echoparser);
		PreParse();
		echoparser.Parse(s, IsUtf8Mode());
		PostParse();
	}
	return *this;
}

void TerminalCtrl::Serialize(Stream& s)
{
	ColorTableSerializer cts(colortable);
	String chrset = CharsetName(charset);

	int version = 1;
	s / version;

	if(version >= 1) {
		s % clevel;
		s % chrset;
		s % eightbit;
		s % font;
		s % caret;
		s % reversewrap;
		s % keynavigation;
		s % legacycharsets;
		s % alternatescroll;
		s % wheelstep;
		s % hidemousecursor;
		s % userdefinedkeys;
		s % userdefinedkeyslocked;
		s % pcstylefunctionkeys;
		s % metakeyflags;
		s % optionasmeta;
		s % windowactions;
		s % windowreports;
		s % sixelimages;
		s % jexerimages;
		s % iterm2images;
		s % kittyimages;
		s % hyperlinks;
		s % clipaccess;
		s % delayedrefresh;
		s % lazyresize;
		s % sizehint;
		s % nobackground;
		s % intensify;
		s % blinkingtext;
		s % blinkinterval;
		s % dynamiccolors;
		s % adjustcolors;
		s % lightcolors;
		s % padding;
		s % gsets;
		s % dpage;
		s % cts;
		s % overridetracking;
		s % scrolltoend;
		s % highlight;
		s % annotations;
		s % ambiguouschartowide;
		s % notifyprogress;
		s % brightness;
		s % semanticinformation;
		s % allowscreenchecksum;

	}

	if(s.IsLoading()) {
		SetCharset(CharsetByName(chrset));
		SetEmulation(clevel, false);
		TreatAmbiguousCharsAsWideChars(ambiguouschartowide);
		Layout();
	}
}

void TerminalCtrl::Jsonize(JsonIO& jio)
{
	ColorTableSerializer cts(colortable);
	String chrset  = CharsetName(charset);

	jio ("ConformanceLevel",    clevel)
		("EightBit",            eightbit)
		("Charset",             chrset)
		("LegacyCharsets",      legacycharsets)
		("GSets",               gsets)
		("Page",                dpage)
		("Font",                font)
		("CellPadding",         padding)
		("Caret",               caret)
		("ReverseWrap",         reversewrap)
		("KeyNavigation",       keynavigation)
		("MetaKeyFlags",        metakeyflags)
		("TreatOptionAsMeta",   optionasmeta)
		("PCStyleFunctionKeys", pcstylefunctionkeys)
		("TreatAmbiguousCharsAsWideChars",  ambiguouschartowide)
		("UDK",                 userdefinedkeys)
		("LockUDK",             userdefinedkeyslocked)
		("ScrollToEnd",         scrolltoend)
		("AlternateScroll",     alternatescroll)
		("WheelStep",           wheelstep)
		("AutoHideMouseCursor", hidemousecursor)
		("TrackingOverrideKey", overridetracking)
		("WindowActions",       windowactions)
		("WindowReports",       windowreports)
		("SixelGraphics",       sixelimages)
		("JexerGraphics",       jexerimages)
		("iTerm2Graphics",      iterm2images)
		("KittyGraphics",       kittyimages)
		("Hyperlinks",          hyperlinks)
		("Annotations",         annotations)
		("SemanticInformation", semanticinformation)
		("AllowScreenChecksum", allowscreenchecksum)
		("ClipboardAccess",     clipaccess)
		("DelayedRefresh",      delayedrefresh)
		("LazyResize",          lazyresize)
		("SizeHint",            sizehint)
		("BrightBoldText",      intensify)
		("BlinkingText",        blinkingtext)
		("TextBlinkInterval",   blinkinterval)
		("DynamicColors",       dynamiccolors)
		("LightColors",         lightcolors)
		("AdjustColorstoTheme", adjustcolors)
		("TransparentBackground", nobackground)
		("Highlight",           highlight)
		("NotifyProgress",      notifyprogress)
		("Brightness",          brightness)
		("ColorTable",          cts);

	if(jio.IsLoading()) {
		SetCharset(CharsetByName(chrset));
		SetEmulation(clevel, false);
		Layout();
	}
}

void TerminalCtrl::Xmlize(XmlIO& xio)
{
	XmlizeByJsonize(xio, *this);
}

}