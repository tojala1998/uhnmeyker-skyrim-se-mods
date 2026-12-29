scriptname DisplaySettingsMenuScript extends SKI_ConfigBase
{Settings page for Display Settings. The plugin reads the choices from the same text file and says in a second one what is in use.}

string property ListFile = "Data/SKSE/Plugins/DisplaySettings.txt" autoReadonly
string property StatusFile = "Data/SKSE/Plugins/DisplaySettings status.txt" autoReadonly

int _highest = 0
bool _vrr = true
bool _vsync = true
int _mode = 0
int _automatic = 60
int _autoId = -1
int _highestId = -1
int _vrrId = -1
int _vsyncId = -1
int _modeId = -1
int _limitId = -1
int _screenVrrId = -1

string function Value(string text, string name, string usual)
	string[] lines = PapyrusUtil.StringSplit(text, "\n")
	int i = 0
	while i < lines.Length
		if StringUtil.Find(lines[i], name + " = ") == 0
			return StringUtil.Substring(lines[i], StringUtil.GetLength(name) + 3)
		endIf
		i += 1
	endWhile
	return usual
endFunction

string[] function Modes()
	string[] m = new string[3]
	m[0] = "Borderless"
	m[1] = "Window"
	m[2] = "Exclusive fullscreen"
	return m
endFunction

function Save()
	string text = "; Display Settings. Also in the game: Mod Configuration > Display Settings.\n"
	text += "; 30 to 500, or 0 = chosen for your screen\nhighest frame rate = " + _highest + "\n"
	text += "; 1 = never go over what your screen's VRR (G-Sync, FreeSync, Adaptive Sync) can follow\nfit the vrr range = " + (_vrr as int) + "\n"
	text += "; needs a restart. 0 = off, for the least delay; the picture may tear\nv-sync = " + (_vsync as int) + "\n"
	text += "; needs a restart. 0 = borderless, 1 = window, 2 = exclusive fullscreen\nwindow mode = " + _mode + "\n"
	if !MiscUtil.WriteToFile(ListFile, text, false, false)
		ShowMessage("The settings file couldn't be saved.", false)
	endIf
endFunction

; the plugin looks at the file twice a second
function Apply()
	Save()
	Utility.WaitMenuMode(0.8)
	ForcePageReset()
endFunction

string function OnOff(bool on)
	if on
		return "On"
	endIf
	return "Off"
endFunction

event OnPageReset(string page)
	string text = MiscUtil.ReadFromFile(ListFile)
	string status = MiscUtil.ReadFromFile(StatusFile)
	_highest = Value(text, "highest frame rate", "0") as int
	_vrr = (Value(text, "fit the vrr range", "1") as int) != 0
	_vsync = (Value(text, "v-sync", "1") as int) != 0
	_mode = Value(text, "window mode", "0") as int
	if _mode < 0 || _mode > 2
		_mode = 0
	endIf
	_automatic = Value(status, "automatic", "60") as int
	bool vsyncNow = (Value(status, "v-sync", "1") as int) != 0
	int modeNow = Value(status, "mode", "0") as int
	bool live = (Value(status, "live", "1") as int) != 0
	string screenVrr = Value(status, "vrr", "no")
	string[] names = Modes()

	SetCursorFillMode(TOP_TO_BOTTOM)
	AddHeaderOption("Frame rate")
	_autoId = AddToggleOption("Choose the limit for my screen", _highest == 0)
	int flags = OPTION_FLAG_NONE
	int shown = _highest
	if _highest == 0
		flags = OPTION_FLAG_DISABLED
		shown = _automatic
	endIf
	_highestId = AddSliderOption("Highest frame rate", shown, "{0} FPS", flags)
	_vrrId = AddToggleOption("Stay inside the VRR range", _vrr)
	AddHeaderOption("Picture (requires restart)")
	_vsyncId = AddToggleOption("V-Sync", _vsync)
	_modeId = AddMenuOption("Window mode", names[_mode])

	SetCursorPosition(1)
	AddHeaderOption("In use now")
	AddTextOption("Screen", Value(status, "screen", "unknown"), OPTION_FLAG_DISABLED)
	if screenVrr == "no"
		_screenVrrId = AddTextOption("Screen supports VRR", "No")
	else
		_screenVrrId = AddTextOption("Screen supports VRR", "Yes, " + screenVrr)
	endIf
	_limitId = AddTextOption("Frame rate limit", Value(status, "limit", "?") + " FPS")
	AddTextOption("V-Sync asked for", OnOff(vsyncNow), OPTION_FLAG_DISABLED)
	if modeNow >= 0 && modeNow <= 2
		AddTextOption("Window mode", names[modeNow], OPTION_FLAG_DISABLED)
	endIf
	if _vsync != vsyncNow || _mode != modeNow || !live
		AddHeaderOption("Restart Skyrim to use your changes")
	endIf
endEvent

event OnOptionSelect(int option)
	if option == _autoId
		if _highest == 0
			_highest = _automatic
		else
			_highest = 0
		endIf
		Apply()
	elseIf option == _vrrId
		_vrr = !_vrr
		Apply()
	elseIf option == _vsyncId
		_vsync = !_vsync
		Apply()
	endIf
endEvent

event OnOptionSliderOpen(int option)
	if option == _highestId
		SetSliderDialogStartValue(_highest)
		SetSliderDialogDefaultValue(_automatic)
		SetSliderDialogRange(30, 240)
		SetSliderDialogInterval(1)
	endIf
endEvent

event OnOptionSliderAccept(int option, float value)
	if option == _highestId
		_highest = value as int
		Apply()
	endIf
endEvent

event OnOptionMenuOpen(int option)
	if option == _modeId
		SetMenuDialogOptions(Modes())
		SetMenuDialogStartIndex(_mode)
		SetMenuDialogDefaultIndex(0)
	endIf
endEvent

event OnOptionMenuAccept(int option, int index)
	if option == _modeId && index >= 0
		if index == 2 && !ShowMessage("Exclusive fullscreen can be slow to switch away from, and some graphics mods don't like it. If Skyrim doesn't get going with it, the start after that goes back to borderless.", true, "Use it", "Cancel")
			return
		endIf
		_mode = index
		Apply()
	endIf
endEvent

event OnOptionHighlight(int option)
	if option == _autoId
		SetInfoText("Picks the limit each time the game starts: just under the refresh rate if your screen has VRR, 60 if it doesn't, and a little over the refresh rate on a 60 Hz screen. Works right away.")
	elseIf option == _highestId
		SetInfoText("Skyrim never runs faster than this. Works right away.")
	elseIf option == _vrrId
		SetInfoText("Keeps your limit from going over what VRR (G-Sync, FreeSync, Adaptive Sync) can follow, so motion stays smooth. VRR itself is switched on in Windows or your graphics driver. Works right away.")
	elseIf option == _vsyncId
		SetInfoText("Requires restart. Stops the picture from tearing. Some graphics drivers ignore it in Skyrim. With VRR working you don't need it.")
	elseIf option == _modeId
		SetInfoText("Requires restart. Borderless fills the screen and switches away instantly. Window is three quarters of the screen.")
	elseIf option == _limitId
		SetInfoText("What SSE Display Tweaks is holding the game to. Loading screens and some menus have limits of their own.")
	elseIf option == _screenVrrId
		SetInfoText("What your graphics driver says about the screen Skyrim started on. It doesn't say whether VRR is switched on.")
	endIf
endEvent
