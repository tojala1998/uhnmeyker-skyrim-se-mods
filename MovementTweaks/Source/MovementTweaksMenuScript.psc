scriptname MovementTweaksMenuScript extends SKI_ConfigBase
{Settings page for Movement Tweaks. The plugin reads the walk speed from the same text file, so it applies right away and to every save.}

string property ListFile = "Data/SKSE/Plugins/MovementTweaks.txt" autoReadonly

bool _keepShield = false
int _walk = 1
int[] _ids
int _shieldId = -1
int _steadyId = -1
bool _steady = true
int _sprintId = -1
int _bobId = -1
int _holdKeysId = -1
int _holdPadId = -1
int _limitId = -1
bool _holdKeys = true
bool _holdPad = false

bool function ShieldFollowsWeapon()
	return !_keepShield
endFunction

; the number after a name such as "walk = " in the text file
int function ReadNumber(string name, int usual, int digits = 1)
	string text = MiscUtil.ReadFromFile(ListFile)
	int at = StringUtil.Find(text, name)
	if at < 0
		return usual
	endIf
	return StringUtil.Substring(text, at + StringUtil.GetLength(name), digits) as int
endFunction

; changes only that one number, so speeds edited by hand stay as they are
function WriteNumber(string name, int value, int digits = 1)
	string text = MiscUtil.ReadFromFile(ListFile)
	if text == ""
		text = "; Movement Tweaks\nwalk = 1\nfaster = 0.15\njog = 0.75\nsteady sprint = 1\nsprint speed = 130\nsprint start = 0.5\nsprint stop = 0.4\nsprint camera = 35\nhold to sprint keyboard = 1\nhold to sprint controller = 0\nsprint stick limit = 60\n"
	endIf
	int at = StringUtil.Find(text, name)
	if at > 0
		at += StringUtil.GetLength(name)
		text = StringUtil.Substring(text, 0, at) + value + StringUtil.Substring(text, at + digits)
	else
		text += name + value + "\n"
	endIf
	if !MiscUtil.WriteToFile(ListFile, text, false, false)
		ShowMessage("The settings file couldn't be saved.", false)
	endIf
endFunction

event OnPageReset(string page)
	_walk = ReadNumber("walk = ", 1)
	_steady = ReadNumber("steady sprint = ", 1) != 0
	_holdKeys = ReadNumber("hold to sprint keyboard = ", 1) != 0
	_holdPad = ReadNumber("hold to sprint controller = ", 0) != 0
	_ids = new int[4]
	SetCursorFillMode(TOP_TO_BOTTOM)
	AddHeaderOption("Walk speed")
	_ids[1] = AddToggleOption("Usual walk", _walk == 1)
	_ids[2] = AddToggleOption("Faster walk", _walk == 2)
	_ids[3] = AddToggleOption("Jog", _walk == 3)
	AddHeaderOption("Sprint")
	_sprintId = AddSliderOption("Sprint speed", ReadNumber("sprint speed = ", 130, 3), "{0}%")
	_bobId = AddSliderOption("Camera bobbing", ReadNumber("sprint camera = ", 35, 3), "{0}%")
	_holdKeysId = AddToggleOption("Hold to sprint: keyboard and mouse", _holdKeys)
	_holdPadId = AddToggleOption("Hold to sprint: controller", _holdPad)
	_limitId = AddSliderOption("Sprint ends when the stick is below", ReadNumber("sprint stick limit = ", 60, 2), "{0}%")
	AddHeaderOption("Shield")
	_shieldId = AddToggleOption("Shield comes off with your weapon", !_keepShield)
	AddHeaderOption("Camera")
	_steadyId = AddToggleOption("No FOV change in third-person sprint", _steady)
endEvent

event OnOptionSelect(int option)
	if option == _shieldId
		_keepShield = !_keepShield
		SetToggleOptionValue(option, !_keepShield)
		return
	elseIf option == _steadyId
		_steady = !_steady
		WriteNumber("steady sprint = ", _steady as int)
		SetToggleOptionValue(option, _steady)
		return
	elseIf option == _holdKeysId
		_holdKeys = !_holdKeys
		WriteNumber("hold to sprint keyboard = ", _holdKeys as int)
		SetToggleOptionValue(option, _holdKeys)
		return
	elseIf option == _holdPadId
		_holdPad = !_holdPad
		WriteNumber("hold to sprint controller = ", _holdPad as int)
		SetToggleOptionValue(option, _holdPad)
		return
	endIf
	int i = _ids.Find(option)
	if i >= 1
		_walk = i
		WriteNumber("walk = ", i)
		ForcePageReset()
		; a tiny change to carry weight and back makes the game work out your speed again
		Utility.WaitMenuMode(0.6)
		Game.GetPlayer().ModActorValue("CarryWeight", 0.1)
		Game.GetPlayer().ModActorValue("CarryWeight", -0.1)
	endIf
endEvent

event OnOptionSliderOpen(int option)
	if option == _sprintId
		SetSliderDialogStartValue(ReadNumber("sprint speed = ", 130, 3))
		SetSliderDialogDefaultValue(130)
		SetSliderDialogRange(100, 200)
		SetSliderDialogInterval(5)
	elseIf option == _bobId
		SetSliderDialogStartValue(ReadNumber("sprint camera = ", 35, 3))
		SetSliderDialogDefaultValue(35)
		SetSliderDialogRange(0, 100)
		SetSliderDialogInterval(5)
	elseIf option == _limitId
		SetSliderDialogStartValue(ReadNumber("sprint stick limit = ", 60, 2))
		SetSliderDialogDefaultValue(60)
		SetSliderDialogRange(10, 95)
		SetSliderDialogInterval(5)
	endIf
endEvent

event OnOptionSliderAccept(int option, float value)
	if option == _sprintId
		WriteNumber("sprint speed = ", value as int, 3)
		SetSliderOptionValue(option, value, "{0}%")
	elseIf option == _bobId
		string was = ReadNumber("sprint camera = ", 35, 3) as string
		WriteNumber("sprint camera = ", value as int, StringUtil.GetLength(was))
		SetSliderOptionValue(option, value, "{0}%")
	elseIf option == _limitId
		WriteNumber("sprint stick limit = ", value as int, 2)
		SetSliderOptionValue(option, value, "{0}%")
	endIf
endEvent

event OnOptionHighlight(int option)
	if option == _holdKeysId || option == _holdPadId
		SetInfoText("On: you sprint while you hold the sprint button. Off: one press starts a sprint, and stopping, pulling back or pressing again ends it.")
		return
	endIf
	if option == _sprintId
		SetInfoText("How fast you sprint, with the animation to match. 100% is Skyrim's own speed. Only you, not other people.")
		return
	endIf
	if option == _limitId
		SetInfoText("Controller, with hold to sprint off: you keep full sprint speed until you ease the stick below this much of its travel. Then the sprint ends.")
		return
	endIf
	if option == _bobId
		SetInfoText("How much the camera bobs when you sprint in third person. 0% keeps it still, 100% is Skyrim's own.")
		return
	endIf
	if option == _shieldId
		SetInfoText("When you unequip your weapon, your shield is unequipped too. Swapping weapons or sheathing leaves it on.")
	elseIf option == _steadyId
		SetInfoText("Keeps the view still when you sprint in third person. First person keeps its change.")
	elseIf option == _ids[1]
		SetInfoText("Skyrim's own walk.")
	elseIf option == _ids[2]
		SetInfoText("A little quicker than Skyrim's walk.")
	elseIf option == _ids[3]
		SetInfoText("A jog, a little slower than your run. Running and sprinting don't change.")
	endIf
endEvent
