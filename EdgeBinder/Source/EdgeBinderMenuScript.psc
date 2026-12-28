scriptname EdgeBinderMenuScript extends SKI_ConfigBase
{Settings page for EdgeBinder. The plugin reads the choices from the same text file, so they apply right away and to every save.}

string property ListFile = "Data/SKSE/Plugins/EdgeBinder.txt" autoReadonly

int[] _show
int[] _extra
int[] _as
string[] _names
string[] _buttons
int _choice = 0

; the number after a name such as "back left = " in the text file
int function ReadNumber(string text, string name, int most)
	int at = StringUtil.Find(text, name)
	if at < 0
		return 0
	endIf
	int n = StringUtil.Substring(text, at + StringUtil.GetLength(name), 2) as int
	if n < 0 || n > most
		return 0
	endIf
	return n
endFunction

function Load()
	_names = new string[4]
	_names[0] = "back left = "
	_names[1] = "back right = "
	_names[2] = "fn left = "
	_names[3] = "fn right = "
	_buttons = new string[17]
	_buttons[0] = "Its own button"
	_buttons[1] = "Cross"
	_buttons[2] = "Circle"
	_buttons[3] = "Square"
	_buttons[4] = "Triangle"
	_buttons[5] = "L1"
	_buttons[6] = "R1"
	_buttons[7] = "L2"
	_buttons[8] = "R2"
	_buttons[9] = "L3"
	_buttons[10] = "R3"
	_buttons[11] = "Up"
	_buttons[12] = "Down"
	_buttons[13] = "Left"
	_buttons[14] = "Right"
	_buttons[15] = "Create"
	_buttons[16] = "Options"
	string text = MiscUtil.ReadFromFile(ListFile)
	_choice = ReadNumber(text, "buttons = ", 2)
	_as = new int[4]
	int i = 0
	while i < 4
		_as[i] = ReadNumber(text, _names[i], 16)
		i += 1
	endWhile
endFunction

function Save()
	string text = "; EdgeBinder settings. Also in the game: Mod Configuration > EdgeBinder.\n; buttons shown in menus: 0 automatic, 1 PlayStation, 2 Xbox\nbuttons = " + _choice + "\n; 0 = its own button, set in System > Controls; 1 to 16 = copies Cross, Circle, Square, Triangle, L1, R1, L2, R2, L3, R3, Up, Down, Left, Right, Create, Options\n"
	int i = 0
	while i < 4
		text += _names[i] + _as[i] + "\n"
		i += 1
	endWhile
	if !MiscUtil.WriteToFile(ListFile, text, false, false)
		ShowMessage("The settings file couldn't be saved.", false)
	endIf
endFunction

event OnPageReset(string page)
	Load()
	SetCursorFillMode(TOP_TO_BOTTOM)
	_extra = new int[4]
	AddHeaderOption("Extra buttons")
	_extra[0] = AddMenuOption("Left back button", _buttons[_as[0]])
	_extra[1] = AddMenuOption("Right back button", _buttons[_as[1]])
	_extra[2] = AddMenuOption("Left Fn button", _buttons[_as[2]])
	_extra[3] = AddMenuOption("Right Fn button", _buttons[_as[3]])
	SetCursorPosition(1)
	_show = new int[3]
	AddHeaderOption("Buttons shown in menus")
	_show[0] = AddToggleOption("Automatic", _choice == 0)
	_show[1] = AddToggleOption("PlayStation", _choice == 1)
	_show[2] = AddToggleOption("Xbox", _choice == 2)
endEvent

event OnOptionSelect(int option)
	int i = _show.Find(option)
	if i >= 0
		_choice = i
		Save()
		ForcePageReset()
	endIf
endEvent

event OnOptionMenuOpen(int option)
	int i = _extra.Find(option)
	if i >= 0
		SetMenuDialogOptions(_buttons)
		SetMenuDialogStartIndex(_as[i])
		SetMenuDialogDefaultIndex(0)
	endIf
endEvent

event OnOptionMenuAccept(int option, int index)
	int i = _extra.Find(option)
	if i >= 0 && index >= 0
		_as[i] = index
		Save()
		ForcePageReset()
	endIf
endEvent

event OnOptionHighlight(int option)
	if _extra.Find(option) >= 0
		SetInfoText("Its own button: choose what it does in System > Controls. Or pick a button for it to copy, so both do the same thing.")
	elseIf option == _show[0]
		SetInfoText("Matches the controller you connected last. Shows the next time a menu opens.")
	elseIf option == _show[1]
		SetInfoText("Always PlayStation buttons. Shows the next time a menu opens.")
	elseIf option == _show[2]
		SetInfoText("Always Xbox buttons. Shows the next time a menu opens.")
	endIf
endEvent
