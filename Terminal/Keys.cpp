#include "Terminal.h"

#define LLOG(x)     // RLOG("TerminalCtrl (#" << this << "]: " << x)
#define LTIMING(x)	// RTIMING(x)

namespace Upp {

using namespace TerminalCtrlKeys;

namespace {

static dword sTerminalKey(dword key, bool command = false)
{
#ifdef PLATFORM_COCOA
	dword k = key & ~(K_CTRL|K_ALT|K_OPTION);
	if(key & K_ALT)
		k |= K_CTRL;
	if(key & K_OPTION)
		k |= K_ALT;
	if(command && (key & K_CTRL))
		k |= K_CTRL;
	return k;
#else
	(void) command;
	return key;
#endif
}

static bool sIsCommandKey(dword key)
{
#ifdef PLATFORM_COCOA
	return key & K_CTRL;
#else
	(void) key;
	return false;
#endif
}

static int sKeyToDigit(dword base)
{
	int i = findarg(base, K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9);
	return i >= 0 ? '0' + i : 0;
}

static int sKeyToLetter(dword base)
{
	int i = findarg(base,
			K_A, K_B, K_C, K_D, K_E, K_F, K_G, K_H, K_I, K_J, K_K, K_L, K_M,
			K_N, K_O, K_P, K_Q, K_R, K_S, K_T, K_U, K_V, K_W, K_X, K_Y, K_Z);
	return i >= 0 ? 'a' + i : 0;
}

static int sKeyToCtrlDigit(dword base)
{
	return decode(base,
			K_2, 0x40, K_3, 0x5B, K_4, 0x5C, K_5, 0x5D,
			K_6, 0x5E, K_7, 0x5F, K_8, 0x7F, -1);
}

}

Point TerminalCtrl::SnapWordCursor(Point cursor, Size psz, dword dir, Point& anchor, Point& selpos)
{
	Point p = cursor;
	Point out = cursor;
	
	int cy = GetPage().GetLineCount() - 1;

	if(dir == K_LEFT) {
		bool found = false;
		while(!found) {
			while(p.x > 0) {
				p.x--;
				if(GetWordSelection(p, anchor, selpos)) {
					out = anchor;
					found = true;
					break;
				}
			}
			if(found)
				break;
			if(p.x == 0 && p.y > 0) {
				p.y--;
				p.x = psz.cx;
				continue;
			}
			break;
		}
	}
	else
	if(dir == K_RIGHT) {
		if(GetWordSelection(p, anchor, selpos))
			p = selpos;
		else
			p.x = min(psz.cx, p.x + 1);

		while(true) {
			while(p.x < psz.cx) {
				if(GetWordSelection(p, anchor, selpos)) {
					out = anchor;
					return out;
				}
				p.x++;
			}
			if(p.x >= psz.cx && p.y < cy) {
				p.y++;
				p.x = 0;
				continue;
			}
			break;
		}
	}
	else
	if(dir == K_UP || dir == K_DOWN) {
		if(GetWordSelection(p, anchor, selpos))
			return anchor;

		Point l = p, r = p;
		bool fl = false, fr = false;
		Point la, ra, ls, rs;

		while(l.x > 0) {
			l.x--;
			if(GetWordSelection(l, la, ls)) {
				fl = true;
				break;
			}
		}
		while(r.x < psz.cx) {
			if(GetWordSelection(r, ra, rs)) {
				fr = true;
				break;
			}
			r.x++;
		}

		if(fl && fr)
			out = abs(cursor.x - la.x) <= abs(ra.x - cursor.x) ? la : ra;
		else
		if(fl)
			out = la;
		else
		if(fr)
			out = ra;
	}
	else {
		if(GetWordSelection(p, anchor, selpos))
			out = anchor;
	}
	return out;
}

Point TerminalCtrl::SnapCursor(Point p, Size psz, dword k, Point& anchor, Point& selpos)
{
	if(seltype == SEL_WORD)
		return SnapWordCursor(p, psz, k, anchor, selpos);

	if(p.y < 0 || p.y >= GetPage().GetLineCount())
		return p;

	const VTLine& line = GetPage()[p.y];
	if(p.x < 0 || p.x >= line.GetCount())
		return p;

	if(line[p.x].IsWideCharTrail()) {
		int dir = k == K_RIGHT ? +1 : -1;
		p.x = clamp(p.x + dir, 0, line.GetCount());
	}
	return p;
}
void TerminalCtrl::ProcessSelectorKey(dword key, int count)
{
	if(key & K_KEYUP)
		return;

	// Accelerators of the selector mode are written in terms of the PC modifiers.
	key = sTerminalKey(key, true);

	Size psz = GetPageSize();
	int cy = GetPage().GetLineCount() - 1;

	dword k = 0;

	// Check for custom keyboard actions.
	if(WhenSelectorScan(key))
		return;

	if(Match(AK_SELECTOR_EXIT, key) || key == K_ESCAPE) {
		EndSelectorMode();
		return;
	}
	else
	if(Match(AK_SELECTOR_START, key)) {
		selecting = true;
		if(seltype == SEL_NONE) // Initialize
			seltype = SEL_TEXT;
	}
	else
	if(Match(AK_SELECTOR_COPY, key)) {
		if(IsSelection()) Copy();
		return;
	}
	else
	if(Match(AK_SELECTOR_CANCEL, key)) {
		selecting = false;
	}
	else
	if(Match(AK_SELECTOR_TEXTMODE, key)) {
		seltype = SEL_TEXT;
	}
	else
	if(Match(AK_SELECTOR_LINEMODE, key)) {
		seltype = SEL_LINE;
	}
	else
	if(Match(AK_SELECTOR_RECTMODE, key)) {
		seltype = SEL_RECT;
	}
	else
	if(Match(AK_SELECTOR_WORDMODE, key)) {
		seltype = SEL_WORD;
	}
	else
	if(Match(AK_SELECTOR_UP, key)) {
		k = K_UP;
		cursor.y = max(0, cursor.y - 1);
	}
	else
	if(Match(AK_SELECTOR_DOWN, key)) {
		k = K_DOWN;
		cursor.y = min(cy, cursor.y + 1);
	}
	else
	if(Match(AK_SELECTOR_LEFT, key)) {
		k = K_LEFT;
		if(seltype != SEL_WORD)
			cursor.x = max(0, cursor.x - 1);
	}
	else
	if(Match(AK_SELECTOR_RIGHT, key)) {
		k = K_RIGHT;
		if(seltype != SEL_WORD)
			cursor.x = min(psz.cx, cursor.x + 1);
	}
	else
	if(Match(AK_SELECTOR_LEFTMOST, key)) {
		cursor.x = 0;
	}
	else
	if(Match(AK_SELECTOR_RIGHTMOST, key)) {
		cursor.x = psz.cx;
	}
	else
	if(Match(AK_SELECTOR_HOME, key)) {
		cursor = {0, 0};
	}
	else
	if(Match(AK_SELECTOR_END, key)) {
		cursor = {psz.cx, cy};
	}
	else
	if(Match(AK_SELECTOR_PAGEUP, key)) {
		cursor.y = max(0, cursor.y - psz.cy);
	}
	else
	if(Match(AK_SELECTOR_PAGEDOWN, key)) {
		cursor.y = min(cy, cursor.y + psz.cy);
	}
	else
		return;

	cursor = SnapCursor(cursor, psz, k, anchor, selpos);

	if(!selecting) {
		anchor = selpos = cursor;
	}
	else
	if(seltype == SEL_WORD) {
		GetWordSelection(cursor, anchor, selpos);
	}
	else
	if(seltype == SEL_LINE) {
		// Skip empty lines in the direction of travel.
		while(!GetLineSelection(cursor, anchor, selpos)) {
			int y = cursor.y;
			if(k == K_UP)
				y = max(cursor.y - 1, 0);
			else
			if(k == K_DOWN)
				y = min(cursor.y + 1, cy);
			if(y == cursor.y)
				break;
			cursor.y = y;
		}

		if(k == K_UP)
			cursor = anchor;
		else
		if(k == K_DOWN)
			cursor = selpos;
	}
	else
		selpos = cursor;

	Goto(cursor.y);

	if(IsSelection())
		SetSelection(anchor, selpos, seltype);

	PlaceCaret();
	Refresh();
}

bool TerminalCtrl::ProcessKey(dword key, bool ctrlkey, bool altkey, int count)
{
	key = EncodeCodepoint(key, gsets.Get(key, IsLevel2()));
	if(key == DEFAULTCHAR)
		return false;

	// Apply Ctrl transformation only to ASCII characters.
	// Never reinterpret already-resolved Unicode input.
	if(ctrlkey && key < 0x80) {
		byte ch = (byte)key;

		if(ch >= '@' && ch <= '_')
			key = ch & 0x1F;
		else
		if(ch >= 'a' && ch <= 'z')
			key = ch & 0x1F;
		else
		if(ch >= 'A' && ch <= 'Z')
			key = ch & 0x1F;
	}

	// Meta / Alt handling. ESC prefixing and the 8th-bit mode are exclusive: ESC wins.
	if(key < 0x80 && altkey && metakeyflags != MKEY_NONE) {
		if((metakeyflags & MKEY_ESCAPE) || modes[XTALTESCM]) {
			PutESC(key, count);
		}
		else {
			if(metakeyflags & MKEY_SHIFT)
				key |= 0x80;
			Put(key, count);
		}
	}
	else {
		Put(key, count);
	}

	return true;
}

bool TerminalCtrl::ProcessVTStyleFunctionKey(const FunctionKey& k, dword modkeys, int count)
{
	if(k.type == FunctionKey::Cursor) {
		modes[DECCKM] ? PutSS3(k.code, count) : PutCSI(k.code, count);
		return true;
	}
	else
	if(k.type == FunctionKey::EditPad) {
		PutCSI(String(k.code) << "~", count);
		return true;
	}
	else
	if(k.type == FunctionKey::NumPad && modes[DECKPAM]) {
		PutSS3(k.code, count);
		return true;
	}
	else
	if(k.type == FunctionKey::Programmable) {
		PutSS3(k.code, count);
		return true;
	}
	else
	if(k.type == FunctionKey::Function) {
		PutCSI(String(k.code) << "~", count);
		return true;
	}

	return false;
}

bool TerminalCtrl::ProcessPCStyleFunctionKey(const FunctionKey& k, dword modkeys, int count)
{
	int modifiers = 0;

	switch(modkeys) {
	case K_SHIFT:
		modifiers = 2;
		break;
	case K_ALT:
		modifiers = 3;
		break;
	case K_ALT|K_SHIFT:
		modifiers = 4;
		break;
	case K_CTRL:
		modifiers = 5;
		break;
	case K_CTRL|K_SHIFT:
		modifiers = 6;
		break;
	case K_CTRL|K_ALT:
		modifiers = 7;
		break;
	case K_SHIFT|K_ALT|K_CTRL:
		modifiers = 8;
		break;
	default:
		break;
	}

	if(modifiers) {
		if(k.type == FunctionKey::Cursor || (k.type == FunctionKey::NumPad && modes[DECKPAM])) {
			PutCSI(Format("1;%d`%s", modifiers, k.code));
			return true;
		}
		else
		if(k.type == FunctionKey::Programmable) {
			PutCSI(Format("1;%d`%s", modifiers, k.code));
			return true;
		}
		else
		if(k.type == FunctionKey::EditPad && k.altcode) {
			PutCSI(Format("1;%d`%s", modifiers, k.altcode));
			return true;
		}
		else
		if(k.type == FunctionKey::EditPad || k.type == FunctionKey::Function) {
			PutCSI(Format("%s;%d~", k.code, modifiers));
			return true;
		}
	}
	else
	if(k.type == FunctionKey::EditPad && k.altcode) {
		if(modes[DECCKM]) // Home/End follow the cursor key mode, not the keypad mode.
			PutSS3(k.altcode, count);
		else
			PutCSI(k.altcode, count); // CSI H and CSI F
		return true;
	}

	// Basically, all other f-keys are same as in VT-style f-keys.
	return ProcessVTStyleFunctionKey(k, modkeys, count);
}

bool TerminalCtrl::VTKey(dword key, int count)
{
	const static VectorMap<dword, FunctionKey> sFunctionKeyMap = {
		{ { K_UP,       }, { FunctionKey::Cursor,       LEVEL_0, "A"  } },
		{ { K_DOWN,     }, { FunctionKey::Cursor,       LEVEL_0, "B"  } },
		{ { K_RIGHT,    }, { FunctionKey::Cursor,       LEVEL_0, "C"  } },
		{ { K_LEFT,     }, { FunctionKey::Cursor,       LEVEL_0, "D"  } },
		{ { K_INSERT,   }, { FunctionKey::EditPad,      LEVEL_2, "2"  } },
		{ { K_DELETE,   }, { FunctionKey::EditPad,      LEVEL_2, "3"  } },
		{ { K_HOME,     }, { FunctionKey::EditPad,      LEVEL_2, "1", "H"  } },
		{ { K_END,      }, { FunctionKey::EditPad,      LEVEL_2, "4", "F"  } },
		{ { K_PAGEUP,   }, { FunctionKey::EditPad,      LEVEL_2, "5"  } },
		{ { K_PAGEDOWN, }, { FunctionKey::EditPad,      LEVEL_2, "6"  } },
		{ { K_MULTIPLY, }, { FunctionKey::NumPad,       LEVEL_0, "j"  } },
		{ { K_ADD,      }, { FunctionKey::NumPad,       LEVEL_0, "k"  } },
		{ { K_SEPARATOR,}, { FunctionKey::NumPad,       LEVEL_0, "l"  } },
		{ { K_SUBTRACT, }, { FunctionKey::NumPad,       LEVEL_0, "m"  } },
		{ { K_DECIMAL,  }, { FunctionKey::NumPad,       LEVEL_0, "n"  } },
		{ { K_DIVIDE,   }, { FunctionKey::NumPad,       LEVEL_0, "o"  } },
		{ { K_NUMPAD0,  }, { FunctionKey::NumPad,       LEVEL_0, "p"  } },
		{ { K_NUMPAD1,  }, { FunctionKey::NumPad,       LEVEL_0, "q"  } },
		{ { K_NUMPAD2,  }, { FunctionKey::NumPad,       LEVEL_0, "r"  } },
		{ { K_NUMPAD3,  }, { FunctionKey::NumPad,       LEVEL_0, "s"  } },
		{ { K_NUMPAD4,  }, { FunctionKey::NumPad,       LEVEL_0, "t"  } },
		{ { K_NUMPAD5,  }, { FunctionKey::NumPad,       LEVEL_0, "u"  } },
		{ { K_NUMPAD6,  }, { FunctionKey::NumPad,       LEVEL_0, "v"  } },
		{ { K_NUMPAD7,  }, { FunctionKey::NumPad,       LEVEL_0, "w"  } },
		{ { K_NUMPAD8,  }, { FunctionKey::NumPad,       LEVEL_0, "x"  } },
		{ { K_NUMPAD9,  }, { FunctionKey::NumPad,       LEVEL_0, "y"  } },
		{ { K_F1,       }, { FunctionKey::Programmable, LEVEL_0, "P"  } },  // PF1
		{ { K_F2,       }, { FunctionKey::Programmable, LEVEL_0, "Q"  } },  // PF2
		{ { K_F3,       }, { FunctionKey::Programmable, LEVEL_0, "R"  } },  // PF3
		{ { K_F4,       }, { FunctionKey::Programmable, LEVEL_0, "S"  } },  // PF4
		{ { K_F5,       }, { FunctionKey::Function,     LEVEL_2, "15" } },
		{ { K_F6,       }, { FunctionKey::Function,     LEVEL_2, "17" } },
		{ { K_F7,       }, { FunctionKey::Function,     LEVEL_2, "18" } },
		{ { K_F8,       }, { FunctionKey::Function,     LEVEL_2, "19" } },
		{ { K_F9,       }, { FunctionKey::Function,     LEVEL_2, "20" } },
		{ { K_F10,      }, { FunctionKey::Function,     LEVEL_2, "21" } },
		{ { K_F11,      }, { FunctionKey::Function,     LEVEL_2, "23" } },
		{ { K_F12,      }, { FunctionKey::Function,     LEVEL_2, "24" } },
		{ { K_CTRL_F1,  }, { FunctionKey::Function,     LEVEL_2, "25" } },  // In VT-key mode: F13
		{ { K_CTRL_F2,  }, { FunctionKey::Function,     LEVEL_2, "26" } },  // In VT-key mode: F14
		{ { K_CTRL_F3,  }, { FunctionKey::Function,     LEVEL_2, "28" } },  // In VT-key mode: F15
		{ { K_CTRL_F4,  }, { FunctionKey::Function,     LEVEL_2, "29" } },  // In VT-key mode: F16
		{ { K_CTRL_F5,  }, { FunctionKey::Function,     LEVEL_2, "31" } },  // In VT-key mode: F17
		{ { K_CTRL_F6,  }, { FunctionKey::Function,     LEVEL_2, "32" } },  // In VT-key mode: F18
		{ { K_CTRL_F7,  }, { FunctionKey::Function,     LEVEL_2, "33" } },  // In VT-key mode: F19
		{ { K_CTRL_F8,  }, { FunctionKey::Function,     LEVEL_2, "34" } },  // In VT-key mode: F20
	};

	dword keymask = K_SHIFT|K_ALT|(pcstylefunctionkeys * K_CTRL);

	int i = sFunctionKeyMap.Find(key & ~keymask);
	if(i < 0)
		return false;

	const FunctionKey& k = sFunctionKeyMap[i];
	if(k.level > clevel)
		return false;

	if(IsLevel0()) { // VT52
			if(k.type == FunctionKey::Cursor || k.type == FunctionKey::Programmable) {
				PutESC(k.code, count);
				return true;
			}
			else
			if(k.type == FunctionKey::NumPad && modes[DECKPAM]) {
				PutESC(String("?") << k.code, count);
				return true;
			}
	}
	else
	if(IsLevel1()) { // ANSI/PC
		if(pcstylefunctionkeys)
			return ProcessPCStyleFunctionKey(k, key & keymask, count);
		else
			return ProcessVTStyleFunctionKey(k, key & keymask, count);
	}

	return false;
}

bool TerminalCtrl::UDKey(dword key, int count)
{
	if(!HasUDK())
		return false;

	// DEC user-defined keys (DECUDK) support
	// Note: 'key' is expected in terminal terms (see sTerminalKey()).

	const static Tuple<dword, dword> sUDKMap[] = {
		{ K_F1,      11 },  { K_F2,      12 },
		{ K_F3,      13 },  { K_F4,      14 },
		{ K_F5,      15 },  { K_F6,      17 },
		{ K_F7,      18 },  { K_F8,      19 },
		{ K_F9,      20 },  { K_F10,     21 },
		{ K_F11,     23 },  { K_F12,     24 },
		{ K_CTRL_F1, 25 },  { K_CTRL_F2, 26 },
		{ K_CTRL_F3, 28 },  { K_CTRL_F4, 29 },
		{ K_CTRL_F5, 31 },  { K_CTRL_F6, 32 },
		{ K_CTRL_F7, 33 },  { K_CTRL_F8, 34 },
		{ K_CTRL_F9, 35 },  { K_CTRL_F10,36 },
	};

	auto *k = FindTuple(sUDKMap, __countof(sUDKMap), key & ~(K_SHIFT|K_ALT));
	if(!k)
		return false;

	dword userkey  = 0;

	if(pcstylefunctionkeys) {
		if((key & K_SHIFT) && (key & K_ALT)) {
			userkey = k->b < 25 ? (K_SHIFT|K_ALT|k->b) : 0;
		}
		else
		if(key & K_ALT) {
			userkey = k->b < 25 ? (K_ALT|k->b) : 0;
		}
		else
		if(key & K_SHIFT) {
			userkey = K_SHIFT|k->b;
		}
	}
	else
	if((key & K_SHIFT) && k->b < 35) {
		userkey = K_SHIFT|k->b;
	}

	if(userkey) {
		String s;
		if(GetUDKString(userkey, s)) {
			Put(s.ToWString(), count);
			return true;
		}
	}

	return false;
}

bool TerminalCtrl::NavKey(dword key, int count)
{
	if(!keynavigation)
		return false;

	if(Match(AK_MOVE_UP, key)) {
		sb.PrevLine();
	}
	else
	if(Match(AK_MOVE_DOWN, key)) {
		sb.NextLine();
	}
	else
	if(Match(AK_MOVE_PAGEUP, key)) {
		sb.PrevPage();
	}
	else
	if(Match(AK_MOVE_PAGEDOWN, key)) {
		sb.NextPage();
	}
	else
	if(Match(AK_MOVE_HOME, key)) {
		sb.Begin();
	}
	else
	if(Match(AK_MOVE_END, key)) {
		sb.End();
	}
	else
		return false;

	return true;
}

bool TerminalCtrl::Key(dword key, int count)
{
	if(IsReadOnly() || (!modes[DECARM] && count > 1))
		return MenuBar::Scan(WhenBar, key);

	if(IsSelectorMode()) {
		ProcessSelectorKey(key, count);
		return true;
	}

#ifdef PLATFORM_COCOA
	if(key < K_CHAR_LIM && IsOptionTreatedAsMeta() && GetOption() && !GetAlt() && !GetCtrl())
		return true;
#endif

	bool  ctrlkey    = false;
	bool  altkey     = false;
	bool  shiftkey   = false;
	bool  altgr      = false;
	bool  optiontext = false;
	dword base       = 0;

	// Accepts already-resolved ASCII control chars (Cocoa/macOS)
	// Tab (9) is a key of its own: Shift+Tab is CSI Z.
	auto IsRawCtrlChar = [](dword k) {
		#ifdef PLATFORM_COCOA
		return k <= 0x1F && k != K_TAB;
		#else
		(void) k;
		return false;
		#endif
	};

	if(key & K_KEYUP)
		return false;

	// 'key' is the key as U++ delivers it (accelerators and menus expect that),
	// 'tkey' is the same key in terminal terms (see sTerminalKey()).
	const dword tkey = sTerminalKey(key);

	if(!sIsCommandKey(key) && UDKey(tkey, count)) {
		SyncSb(true);
		goto End;
	}

	if(NavKey(key, count))
		goto End;

	if(MenuBar::Scan(WhenBar, key))
		return true;

#ifdef PLATFORM_COCOA
	if(findarg(key & ~(K_CTRL|K_ALT|K_SHIFT|K_OPTION),
			K_CTRL_KEY, K_ALT_KEY, K_SHIFT_KEY, K_OPTION_KEY) >= 0)
		return false;
	if(sIsCommandKey(key)) // Command belongs to the application; let OS/parent handle it.
		return false;
	optiontext = (key & K_OPTION) && !(key & K_ALT) && !IsOptionTreatedAsMeta();
#else
	if(findarg(key & ~(K_CTRL|K_ALT|K_SHIFT),
			K_CTRL_KEY, K_ALT_KEY, K_SHIFT_KEY) >= 0)
		return false;
#endif

	key      = tkey;
	ctrlkey  = key & K_CTRL;
	altkey   = key & K_ALT;
	shiftkey = key & K_SHIFT;

#ifdef PLATFORM_WIN32
	// Windows reports AltGr as Ctrl+Alt.
	altgr = ctrlkey && altkey;
#endif

	base = key & ~(K_CTRL|K_ALT|K_SHIFT);

	if(optiontext) {
		if(VTKey(key, count)) {
			SyncSb(true);
			goto End;
		}
		if(base != K_BACKSPACE && base != K_ESCAPE)
			return false;
	}

	// Accept AltGr-generated printable chars on Windows.
	if(key == K_RETURN) {
		PutEol();
	}
	else
	if((base >= ' ' && base < K_CHAR_LIM) || IsRawCtrlChar(base)) {
		if(ctrlkey && !altgr && base == ' ')
			base = '@';
		if(!ProcessKey(base, ctrlkey && !altgr, altkey && !altgr, count))
			return false;
	}
	else {
		// Backspace and Escape are valid with Ctrl/Alt too (e.g. Alt+Backspace = ESC DEL).
		dword sel = key & ~K_SHIFT;
		if(base == K_BACKSPACE || base == K_ESCAPE)
			sel = base;

		switch(sel) {
		case K_BACKSPACE:
			key = modes[DECBKM] ? 0x08 : 0x7F;
			break;

		case K_ESCAPE:
			key = 0x1B;
			break;

		case K_TAB:
			if(shiftkey) {
				PutCSI("Z");
				SyncSb(true);
				goto End;
			}
			key = 0x09;
			break;

		case K_ALT|K_PLUS:
		case K_ALT|K_ADD:
			key = '+';
			break;

		case K_ALT|K_MINUS:
		case K_ALT|K_SUBTRACT:
		case K_CTRL_MINUS:
			key = '-';
			break;

		case K_MULTIPLY:
			// In application keypad mode, the numpad '*' is SS3 j.
			if(modes[DECKPAM] && VTKey(key, count)) {
				SyncSb(true);
				goto End;
			}
			key = '*';
			break;

		case K_ALT|K_DIVIDE:
		case K_ALT|K_SLASH:
		case K_CTRL_SLASH:
			key = '/';
			break;

		case K_ALT|K_BACKSLASH:
		case K_CTRL_BACKSLASH:
			key = '\\';
			break;

		case K_ALT|K_COMMA:
		case K_CTRL_COMMA:
			key = ',';
			break;

		case K_ALT|K_PERIOD:
		case K_CTRL_PERIOD:
			key = '.';
			break;

#ifndef PLATFORM_WIN32
		// Win32 U++ historically collides here.
		case K_ALT|K_SEMICOLON:
		case K_CTRL_SEMICOLON:
			key = ';';
			break;
#endif

		case K_ALT|K_GRAVE:
		case K_CTRL_GRAVE:
			key = '`';
			break;

		case K_ALT|K_LBRACKET:
		case K_CTRL_LBRACKET:
			key = '[';
			break;

		case K_ALT|K_RBRACKET:
		case K_CTRL_RBRACKET:
			key = ']';
			break;

		case K_ALT|K_QUOTEDBL:
		case K_CTRL_APOSTROPHE:
			key = '\'';
			break;

		case K_CTRL_BREAK:
			key = 0x03;
			break;

		case K_CTRL_EQUAL:
			key = '=';
			break;

		default:
			if(VTKey(key, count)) {
				SyncSb(true);
				goto End;
			}

			// Alt/meta printable fallback for symbolic key enums
			// Needed because U++ may report Alt+letter as K_ALT|K_A instead of ASCII.
			if(altkey && !altgr) {
				if(int c = sKeyToLetter(base)) {
					key = shiftkey ? ToUpper(c) : c;
					break;
				}
				if(!shiftkey) { // Shifted digits are layout dependent.
					if(int d = sKeyToDigit(base)) {
						key = d;
						break;
					}
				}
				if(base == K_SPACE) {
					key = ' ';
					break;
				}
			}
			if(ctrlkey && !altgr) {
				int c = sKeyToLetter(base);
				if(c)
					key = c;
				else
				if(base == K_SPACE)
					key = '@';
				else
				if((c = sKeyToCtrlDigit(base)) >= 0)
					key = c;
				else
					return false;
			}
			else
				return false;
		}

		if(key > K_DELTA || !ProcessKey(key, ctrlkey && !altgr, altkey && !altgr, count))
			return false;
	}

	SyncSb(true);

End:
	if(hidemousecursor)
		mousehidden = true;

	return true;
}
}