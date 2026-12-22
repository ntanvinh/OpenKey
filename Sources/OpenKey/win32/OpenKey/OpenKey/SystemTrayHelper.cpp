/*----------------------------------------------------------
OpenKey - The Cross platform Open source Vietnamese Keyboard application.

Copyright (C) 2019 Mai Vu Tuyen
Contact: maivutuyen.91@gmail.com
Github: https://github.com/tuyenvm/OpenKey
Fanpage: https://www.facebook.com/OpenKeyVN

This file is belong to the OpenKey project, Win32 version
which is released under GPL license.
You can fork, modify, improve this program. If you
redistribute your new version, it MUST be open source.
-----------------------------------------------------------*/
#include "SystemTrayHelper.h"
#include "AppDelegate.h"
#include "FeatureActions.h"
#include "DonationDialog.h"
#include "CapsLockNotice.h"

#define WM_TRAYMESSAGE (WM_USER + 1)
#define TRAY_ICONUID 100
#define TIMER_CAPSLOCK 1        //the timer of the tray window that looks at Caps Lock
#define CAPSLOCK_POLL_MS 150

#define POPUP_VIET_ON_OFF 900
#define POPUP_SPELLING 901
#define POPUP_SMART_SWITCH 902
#define POPUP_USE_MACRO 903

#define POPUP_TELEX 910
#define POPUP_VNI 911
#define POPUP_SIMPLE_TELEX 912

#define POPUP_UNICODE 930
#define POPUP_TCVN3 931
#define POPUP_VNI_WINDOWS 932
#define POPUP_UNICODE_COMPOUND 933
#define POPUP_VN_LOCALE_1258 934

#define POPUP_CONVERT_TOOL 980
#define POPUP_QUICK_CONVERT 981

#define POPUP_MACRO_TABLE 990

#define POPUP_SNIPPETS 982
#define POPUP_CASE_BAR 983
#define POPUP_FEATURES 984
#define POPUP_AI 985
#define POPUP_AI_SETTINGS 986
#define POPUP_DONATE 987
#define POPUP_DICTIONARY 988

#define POPUP_CONTROL_PANEL 1000
#define POPUP_ABOUT_OPENKEY 1010
#define POPUP_OPENKEY_EXIT 2000

#define MODIFY_MENU(MENU, COMMAND, DATA) ModifyMenu(MENU, COMMAND, \
											MF_BYCOMMAND | (DATA ? MF_CHECKED : MF_UNCHECKED), \
											COMMAND, \
											menuData[COMMAND]);

static HMENU popupMenu;
static HMENU menuInputType;
static HMENU menuCodeTable;

static NOTIFYICONDATA nid;

//Caps Lock as of the last look: the tray icon is red while it is on. The red icons are made once for each icon of the tray and kept.
static bool capsLockOn = false;
static map<int, HICON> redIcons;

static HICON redIconFor(int iconId, bool vietnamese) {
	map<int, HICON>::iterator found = redIcons.find(iconId);
	if (found != redIcons.end())
		return found->second;
	//made from the small icon, the size the tray shows
	HICON base = (HICON)LoadImage(GetModuleHandle(0), MAKEINTRESOURCE(iconId), IMAGE_ICON,
	                              GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR);
	HICON red = base ? CapsLockNotice::makeRedIcon(base, vietnamese) : NULL;
	if (base)
		DestroyIcon(base);
	redIcons[iconId] = red; //NULL is kept too: it is not tried again at every change
	return red;
}

map<UINT, LPCTSTR> menuData = {
	{POPUP_VIET_ON_OFF, _T("Bật Tiếng Việt")},
	{POPUP_SPELLING, _T("Bật kiểm tra chính tả")},
	{POPUP_SMART_SWITCH, _T("Bật loại trừ ứng dụng thông minh")},
	{POPUP_USE_MACRO, _T("Bật gõ tắt")},
	{POPUP_TELEX, _T("Kiểu gõ Telex")},
	{POPUP_VNI, _T("Kiểu gõ VNI")},
	{POPUP_SIMPLE_TELEX, _T("Kiểu gõ Simple Telex")},
	{POPUP_UNICODE, _T("Unicode dựng sẵn")},
	{POPUP_TCVN3, _T("TCVN3 (ABC)")},
	{POPUP_VNI_WINDOWS, _T("VNI Windows")},
	{POPUP_UNICODE_COMPOUND, _T("Unicode tổ hợp")},
	{POPUP_VN_LOCALE_1258, _T("Vietnamese locale CP 1258")},
	{POPUP_CONVERT_TOOL, _T("Công cụ chuyển mã...")},
	{POPUP_QUICK_CONVERT, _T("Chuyển mã nhanh")},
	{POPUP_MACRO_TABLE, _T("Cấu hình gõ tắt...")},
	{POPUP_SNIPPETS, _T("Mở snippet")},
	{POPUP_CASE_BAR, _T("Đổi chữ hoa thường cho đoạn đang chọn")},
	{POPUP_DICTIONARY, _T("Tra từ điển...")},
	{POPUP_FEATURES, _T("Gợi ý, snippet và công cụ...")},
	{POPUP_AI, _T("Mở trợ lý AI")},
	{POPUP_AI_SETTINGS, _T("Cài đặt AI...")},
	{POPUP_CONTROL_PANEL, _T("Bảng điều khiển...")},
	{POPUP_DONATE, _T("Ủng hộ VOpenKey AI")},
	{POPUP_ABOUT_OPENKEY, _T("Giới thiệu VOpenKey AI")},
	{POPUP_OPENKEY_EXIT, _T("Thoát")},
};

//The "Ủng hộ" item goes away once the user said they donated, and comes back when they take it back. Done every time the menu is
//about to open, so that nothing has to tell the menu when the setting changes.
static void syncDonateItem() {
	bool present = GetMenuState(popupMenu, POPUP_DONATE, MF_BYCOMMAND) != (UINT)-1;
	if (DonationDialog::acknowledged() && present)
		RemoveMenu(popupMenu, POPUP_DONATE, MF_BYCOMMAND);
	else if (!DonationDialog::acknowledged() && !present)
		InsertMenu(popupMenu, POPUP_ABOUT_OPENKEY, MF_BYCOMMAND | MF_STRING, POPUP_DONATE, menuData[POPUP_DONATE]);
}

LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam) {
	static UINT taskbarCreated;

	switch (message) {
	case WM_CREATE:
		taskbarCreated = RegisterWindowMessage(_T("TaskbarCreated"));
		break;
	case WM_USER+2019:
		AppDelegate::getInstance()->onControlPanel();
		break;
	case WM_TIMER:
		if (wParam == TIMER_CAPSLOCK)
			SystemTrayHelper::checkCapsLock();
		break;
	case AppDelegate::kMessageUpdateFound: {
		//a new version was found by the thread that looks for it
		string* version = (string*)lParam;
		if (version) {
			AppDelegate::getInstance()->onUpdateFound(*version);
			delete version;
		}
		break;
	}
	case WM_TRAYMESSAGE: {
		if (lParam == WM_LBUTTONDBLCLK) {
			AppDelegate::getInstance()->onControlPanel();
		}
		if (lParam == WM_LBUTTONUP) {
			AppDelegate::getInstance()->onToggleVietnamese();
			SystemTrayHelper::updateData();
		} else if (lParam == WM_RBUTTONDOWN) {
			POINT curPoint;
			GetCursorPos(&curPoint);
			SetForegroundWindow(hWnd);
			syncDonateItem();
			UINT commandId = TrackPopupMenu(
				popupMenu,
				TPM_RETURNCMD | TPM_NONOTIFY,
				curPoint.x,
				curPoint.y,
				0,
				hWnd,
				NULL
			);
			switch (commandId) {
			case POPUP_VIET_ON_OFF:
				AppDelegate::getInstance()->onToggleVietnamese();
				break;
			case POPUP_SPELLING:
				AppDelegate::getInstance()->onToggleCheckSpelling();
				break;
			case POPUP_SMART_SWITCH:
				AppDelegate::getInstance()->onToggleUseSmartSwitchKey();
				break;
			case POPUP_USE_MACRO:
				AppDelegate::getInstance()->onToggleUseMacro();
				break;
			case POPUP_MACRO_TABLE:
				AppDelegate::getInstance()->onMacroTable();
				break;
			case POPUP_CONVERT_TOOL:
				AppDelegate::getInstance()->onConvertTool();
				break;
			case POPUP_SNIPPETS:
				FeatureActions::postDelayed(FeatureActions::OpenSnippets, 150);
				break;
			case POPUP_CASE_BAR:
				FeatureActions::postDelayed(FeatureActions::ToggleCaseBar, 150);
				break;
			case POPUP_DICTIONARY:
				FeatureActions::postDelayed(FeatureActions::OpenDictionary, 150);
				break;
			case POPUP_AI:
				FeatureActions::postDelayed(FeatureActions::OpenAIAssistant, 150);
				break;
			case POPUP_AI_SETTINGS:
				FeatureActions::postDelayed(FeatureActions::OpenAISettings, 50);
				break;
			case POPUP_DONATE:
				FeatureActions::postDelayed(FeatureActions::OpenDonation, 150);
				break;
			case POPUP_FEATURES:
				FeatureActions::postDelayed(FeatureActions::OpenFeatureSettings, 50);
				break;
			case POPUP_QUICK_CONVERT:
				AppDelegate::getInstance()->onQuickConvert();
				break;
			case POPUP_TELEX:
				AppDelegate::getInstance()->onInputType(0);
				break;
			case POPUP_VNI:
				AppDelegate::getInstance()->onInputType(1);
				break;
			case POPUP_SIMPLE_TELEX:
				AppDelegate::getInstance()->onInputType(2);
				break;
			case POPUP_UNICODE:
				AppDelegate::getInstance()->onTableCode(0);
				break;
			case POPUP_TCVN3:
				AppDelegate::getInstance()->onTableCode(1);
				break;
			case POPUP_VNI_WINDOWS:
				AppDelegate::getInstance()->onTableCode(2);
				break;
			case POPUP_UNICODE_COMPOUND:
				AppDelegate::getInstance()->onTableCode(3);
				break;
			case POPUP_VN_LOCALE_1258:
				AppDelegate::getInstance()->onTableCode(4);
				break;
			case POPUP_CONTROL_PANEL:
				AppDelegate::getInstance()->onControlPanel();
				break;
			case POPUP_ABOUT_OPENKEY:
				AppDelegate::getInstance()->onOpenKeyAbout();
				break;
			case POPUP_OPENKEY_EXIT:
				AppDelegate::getInstance()->onOpenKeyExit();
				break;
			}
			SystemTrayHelper::updateData();
		}
	}
	break;
	default:
		// if the taskbar is restarted, add the system tray icon again
		if (message == taskbarCreated) {
			Shell_NotifyIcon(NIM_ADD, &nid);
		}
		return DefWindowProc(hWnd, message, wParam, lParam);
	}
	return 0;
}

HWND SystemTrayHelper::createFakeWindow(const HINSTANCE & hIns) {
	//create fake window
	WNDCLASSEXW wcex;
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.style = 0;
	wcex.lpfnWndProc = WndProc;
	wcex.cbClsExtra = 0;
	wcex.cbWndExtra = 0;
	wcex.hInstance = hIns;
	wcex.hIcon = LoadIcon(hIns, MAKEINTRESOURCE(IDI_APP_ICON));
	wcex.hCursor = NULL;
	wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
	wcex.lpszMenuName = NULL;
	wcex.lpszClassName = APP_CLASS;
	wcex.hIconSm = NULL;
	ATOM atom = RegisterClassExW(&wcex);
	HWND hWnd = CreateWindowW(APP_CLASS, _T(""), WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, 0, CW_USEDEFAULT, 0, nullptr, nullptr, hIns, nullptr);
	if (!hWnd) {
		return NULL;
	}
	ShowWindow(hWnd, 0);
	UpdateWindow(hWnd);
	return hWnd;
}

void SystemTrayHelper::createPopupMenu() {
	popupMenu = CreatePopupMenu();
	AppendMenu(popupMenu, MF_CHECKED, POPUP_VIET_ON_OFF, menuData[POPUP_VIET_ON_OFF]);
	AppendMenu(popupMenu, MF_SEPARATOR, 0, 0);
	AppendMenu(popupMenu, MF_CHECKED, POPUP_SPELLING, menuData[POPUP_SPELLING]);
	AppendMenu(popupMenu, MF_CHECKED, POPUP_SMART_SWITCH, menuData[POPUP_SMART_SWITCH]);
	AppendMenu(popupMenu, MF_CHECKED, POPUP_USE_MACRO, menuData[POPUP_USE_MACRO]);
	AppendMenu(popupMenu, MF_SEPARATOR, 0, 0);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_MACRO_TABLE, menuData[POPUP_MACRO_TABLE]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_CONVERT_TOOL, menuData[POPUP_CONVERT_TOOL]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_QUICK_CONVERT, menuData[POPUP_QUICK_CONVERT]);
	AppendMenu(popupMenu, MF_SEPARATOR, 0, 0);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_SNIPPETS, menuData[POPUP_SNIPPETS]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_CASE_BAR, menuData[POPUP_CASE_BAR]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_DICTIONARY, menuData[POPUP_DICTIONARY]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_AI, menuData[POPUP_AI]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_AI_SETTINGS, menuData[POPUP_AI_SETTINGS]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_FEATURES, menuData[POPUP_FEATURES]);
	AppendMenu(popupMenu, MF_SEPARATOR, 0, 0);

	menuInputType = CreatePopupMenu();
	AppendMenu(menuInputType, MF_CHECKED, POPUP_TELEX, menuData[POPUP_TELEX]);
	AppendMenu(menuInputType, MF_CHECKED, POPUP_VNI, menuData[POPUP_VNI]);
	AppendMenu(menuInputType, MF_CHECKED, POPUP_SIMPLE_TELEX, menuData[POPUP_SIMPLE_TELEX]);
	AppendMenu(popupMenu, MF_POPUP, (UINT_PTR)menuInputType, _T("Kiểu gõ"));

	menuCodeTable = CreatePopupMenu();
	AppendMenu(menuCodeTable, MF_UNCHECKED, POPUP_UNICODE, menuData[POPUP_UNICODE]);
	AppendMenu(menuCodeTable, MF_UNCHECKED, POPUP_TCVN3, menuData[POPUP_TCVN3]);
	AppendMenu(menuCodeTable, MF_UNCHECKED, POPUP_VNI_WINDOWS, menuData[POPUP_VNI_WINDOWS]);
	AppendMenu(menuCodeTable, MF_UNCHECKED, POPUP_UNICODE_COMPOUND, menuData[POPUP_UNICODE_COMPOUND]);
	AppendMenu(menuCodeTable, MF_UNCHECKED, POPUP_VN_LOCALE_1258, menuData[POPUP_VN_LOCALE_1258]);
	AppendMenu(popupMenu, MF_POPUP, (UINT_PTR)menuCodeTable, _T("Bảng mã"));

	AppendMenu(popupMenu, MF_SEPARATOR, 0, 0);

	AppendMenu(popupMenu, MF_STRING, POPUP_CONTROL_PANEL, menuData[POPUP_CONTROL_PANEL]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_DONATE, menuData[POPUP_DONATE]);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_ABOUT_OPENKEY, menuData[POPUP_ABOUT_OPENKEY]);
	AppendMenu(popupMenu, MF_SEPARATOR, 0, 0);
	AppendMenu(popupMenu, MF_UNCHECKED, POPUP_OPENKEY_EXIT, menuData[POPUP_OPENKEY_EXIT]);

	SetMenuDefaultItem(popupMenu, POPUP_CONTROL_PANEL, false);
}

static void loadTrayIcon() {
	int icon = 0;
	if (vLanguage) {
		icon = vUseGrayIcon ? IDI_ICON_STATUS_VIET_10 : IDI_ICON_STATUS_VIET;
		LoadString(GetModuleHandle(0), IDS_TRAY_TITLE_2, nid.szTip, 128);
	}
	else {
		icon = vUseGrayIcon ? IDI_ICON_STATUS_ENG_10 : IDI_ICON_STATUS_ENG;
		LoadString(GetModuleHandle(0), IDS_TRAY_TITLE, nid.szTip, 128);
	}
	nid.hIcon = LoadIcon(GetModuleHandle(0), MAKEINTRESOURCE(icon));
	if (capsLockOn) {
		HICON red = redIconFor(icon, vLanguage != 0);
		if (red)
			nid.hIcon = red;
		//the tip says it as well: colour alone says nothing to a screen reader
		int used = lstrlenW(nid.szTip);
		if (used + 1 < (int)_countof(nid.szTip)) {
			wstring note = L"\n";
			note += CapsLockNotice::messageFor(true);
			lstrcpynW(nid.szTip + used, note.c_str(), (int)_countof(nid.szTip) - used);
		}
	}
}

void SystemTrayHelper::checkCapsLock() {
	bool on = CapsLockNotice::isOn();
	if (on == capsLockOn)
		return;
	capsLockOn = on;
	updateData();
	if (vCapsLockToast)
		CapsLockNotice::showToast(on);
}

void SystemTrayHelper::updateData() {
	loadTrayIcon();
	Shell_NotifyIcon(NIM_MODIFY, &nid);

	MODIFY_MENU(popupMenu, POPUP_VIET_ON_OFF, vLanguage);
	MODIFY_MENU(popupMenu, POPUP_SPELLING, vCheckSpelling);
	MODIFY_MENU(popupMenu, POPUP_SMART_SWITCH, vUseSmartSwitchKey);
	MODIFY_MENU(popupMenu, POPUP_USE_MACRO, vUseMacro);
	MODIFY_MENU(menuInputType, POPUP_TELEX, vInputType == 0);
	MODIFY_MENU(menuInputType, POPUP_VNI, vInputType == 1);
	MODIFY_MENU(menuInputType, POPUP_SIMPLE_TELEX, vInputType == 2);
	MODIFY_MENU(menuCodeTable, POPUP_UNICODE, vCodeTable == 0);
	MODIFY_MENU(menuCodeTable, POPUP_TCVN3, vCodeTable == 1);
	MODIFY_MENU(menuCodeTable, POPUP_VNI_WINDOWS, vCodeTable == 2);
	MODIFY_MENU(menuCodeTable, POPUP_UNICODE_COMPOUND, vCodeTable == 3);
	MODIFY_MENU(menuCodeTable, POPUP_VN_LOCALE_1258, vCodeTable == 4);

	wstring hotkey = L"";
	bool hasAdd = false;
	if (convertToolHotKey & 0x100) {
		hotkey += L"Ctrl";
		hasAdd = true;
	}
	if (convertToolHotKey & 0x200) {
		if (hasAdd)
			hotkey += L" + ";
		hotkey += L"Alt";
		hasAdd = true;
	}
	if (convertToolHotKey & 0x400) {
		if (hasAdd)
			hotkey += L" + ";
		hotkey += L"Win";
		hasAdd = true;
	}
	if (convertToolHotKey & 0x800) {
		if (hasAdd)
			hotkey += L" + ";
		hotkey += L"Shift";
		hasAdd = true;
	}

	unsigned short k = ((convertToolHotKey >> 24) & 0xFF);
	if (k != 0xFE) {
		if (hasAdd)
			hotkey += L" + ";
		if (k == VK_SPACE)
			hotkey += L"Space";
		else
			hotkey += (wchar_t)k;
	}

	wstring hotKeyString = menuData[POPUP_QUICK_CONVERT];
	if (hasAdd) {
		hotKeyString += L" - [";
		hotKeyString += hotkey;
		hotKeyString += L"]";
	}
	ModifyMenu(popupMenu, POPUP_QUICK_CONVERT, MF_BYCOMMAND | MF_UNCHECKED, POPUP_QUICK_CONVERT, hotKeyString.c_str());
}

static HINSTANCE ins;
static int recreateCount = 0;

void SystemTrayHelper::_createSystemTrayIcon(const HINSTANCE& hIns) {
	HWND hWnd = createFakeWindow(ins);
	
	if (hWnd == NULL) { //Use timer to create
		if (recreateCount >= 5) {
			PostQuitMessage(0);
			return;
		}
		ins = hIns;
		SetTimer(NULL, 0, 1000 * 3, (TIMERPROC)&WaitToCreateFakeWindow);
		++recreateCount;
		return;
	}
	createPopupMenu();

	//create system tray
	nid.cbSize = sizeof(NOTIFYICONDATA);
	nid.hWnd = hWnd;
	nid.uID = TRAY_ICONUID;
	nid.uVersion = NOTIFYICON_VERSION;
	nid.uCallbackMessage = WM_TRAYMESSAGE;
	//what is on now is not news: the icon is right from the start, no message for it
	capsLockOn = CapsLockNotice::isOn();
	loadTrayIcon();
	LoadString(ins, IDS_APP_TITLE, nid.szTip, 128);
	nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
	//Caps Lock is looked at from the window of the tray: the keyboard hook must answer fast and is not the place for it
	SetTimer(hWnd, TIMER_CAPSLOCK, CAPSLOCK_POLL_MS, NULL);

	// Shell_NotifyIcon may fail if the system tray icon is not fully initialized
	const int maxRetries = 5;
	for (int attempt = 0; attempt < maxRetries; ++attempt) {
		if (Shell_NotifyIcon(NIM_ADD, &nid)) {
			break;
		}
		Sleep(1000);
	}
}


void CALLBACK SystemTrayHelper::WaitToCreateFakeWindow(HWND hwnd, UINT uMsg, UINT timerId, DWORD dwTime) {
	_createSystemTrayIcon(ins);
	KillTimer(0, timerId);
}

void SystemTrayHelper::createSystemTrayIcon(const HINSTANCE& hIns) {
	_createSystemTrayIcon(hIns);
}

void SystemTrayHelper::removeSystemTray() {
	KillTimer(nid.hWnd, TIMER_CAPSLOCK);
	Shell_NotifyIcon(NIM_DELETE, &nid);
	CapsLockNotice::destroy();
	for (map<int, HICON>::iterator it = redIcons.begin(); it != redIcons.end(); ++it)
		if (it->second)
			DestroyIcon(it->second);
	redIcons.clear();
}