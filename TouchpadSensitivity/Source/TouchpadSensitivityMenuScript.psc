scriptname TouchpadSensitivityMenuScript extends SKI_ConfigBase
{Settings page for Touchpad Sensitivity. The plugin reads the choices from the same text file, so they apply right away and to every save.}

string property ListFile = "Data/SKSE/Plugins/TouchpadSensitivity.txt" autoReadonly

int _speed = 100
int _speedId = -1
bool _keys = true
int _keysId = -1

function Load()
	string text = MiscUtil.ReadFromFile(ListFile)
	_speed = 100
	int at = StringUtil.Find(text, "laptop touchpad speed = ")
	if at >= 0
		int n = StringUtil.Substring(text, at + 24, 4) as int
		if n >= 100 && n <= 1000
			_speed = n
		endIf
	endIf
	_keys = StringUtil.Find(text, "touchpad works while pressing keys = 0") < 0
endFunction

function Save()
	string text = "; Touchpad Sensitivity settings. Also in the game: Mod Configuration > Touchpad Sensitivity.\n"
	text += "; how fast the laptop's touchpad turns the camera in Skyrim, 100 to 1000. 100 leaves it alone; menus and a mouse never change\nlaptop touchpad speed = " + _speed + "\n"
	text += "; 1 = key presses don't interrupt the laptop's touchpad while Skyrim is in front; 0 = as set in Windows\ntouchpad works while pressing keys = " + (_keys as int) + "\n"
	if !MiscUtil.WriteToFile(ListFile, text, false, false)
		ShowMessage("The settings file couldn't be saved.", false)
	endIf
endFunction

event OnPageReset(string page)
	Load()
	SetCursorFillMode(TOP_TO_BOTTOM)
	AddHeaderOption("Laptop touchpad")
	_speedId = AddSliderOption("Camera speed", _speed, "{0}%")
	_keysId = AddToggleOption("Works while pressing keys", _keys)
endEvent

event OnOptionSelect(int option)
	if option == _keysId
		_keys = !_keys
		Save()
		SetToggleOptionValue(option, _keys)
	endIf
endEvent

event OnOptionSliderOpen(int option)
	if option == _speedId
		SetSliderDialogStartValue(_speed)
		SetSliderDialogDefaultValue(100)
		SetSliderDialogRange(100, 1000)
		SetSliderDialogInterval(25)
	endIf
endEvent

event OnOptionSliderAccept(int option, float value)
	if option == _speedId
		_speed = value as int
		Save()
		SetSliderOptionValue(option, _speed, "{0}%")
	endIf
endEvent

event OnOptionHighlight(int option)
	if option == _keysId
		SetInfoText("Key presses don't interrupt the laptop's touchpad while Skyrim is in front. Your own Windows setting comes back when you switch away or quit.")
	elseIf option == _speedId
		SetInfoText("How fast the laptop's own touchpad turns the camera in Skyrim. 100% leaves it alone. Menus, a mouse and Windows stay as they are.")
	endIf
endEvent
