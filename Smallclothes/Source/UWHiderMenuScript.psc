scriptname UWHiderMenuScript extends SKI_ConfigBase
{Settings page for Underwear Under Clothes. The plugin reads the same text file, so choices apply right away and to every save.}

string property ListFile = "Data/SKSE/Plugins/UnderwearUnderClothes.txt" autoReadonly

bool _hide = true
string[] _shown
int[] _ids
int _hideId = -1
int _wornId = -1
string _wornKey = ""
int _menuKey = 60	; F2
int _keyId = -1

; ---- a key that opens the mod menu directly
; The pause menu file (Interface/quest_journal.swf, SkyUI 6.12 plus a small change) reads this unused credits-screen setting as it opens.
; With this value it goes straight to Mod Configuration without drawing the pause menu, and closes straight back to the game.
string property OpenFlag = "iCreditsFileMaxLinesLength:Interface" autoReadonly
int property OpenMark = 1207 autoReadonly
int _flagWas = 0

event OnGameReload()
	parent.OnGameReload()
	if Utility.GetINIInt(OpenFlag) == OpenMark
		Utility.SetINIInt(OpenFlag, _flagWas)
	endIf
	UseMenuKey()
endEvent

function UseMenuKey()
	if _menuKey <= 0	; saves made before this key existed
		_menuKey = 60
	endIf
	UnregisterForAllKeys()
	RegisterForKey(_menuKey)
endFunction

event OnKeyDown(int keyCode)
	if keyCode != _menuKey || UI.IsTextInputEnabled()
		return
	endIf
	if UI.IsMenuOpen("Journal Menu")
		CloseModMenu()
	elseIf !Utility.IsInMenuMode()
		OpenModMenu()
	endIf
endEvent

function OpenModMenu()
	int was = Utility.GetINIInt(OpenFlag)
	if was != OpenMark
		_flagWas = was
	endIf
	Utility.SetINIInt(OpenFlag, OpenMark)
	Input.TapKey(1)	; Esc
	int i = 0
	while i < 40 && !UI.IsMenuOpen("Journal Menu")
		Utility.WaitMenuMode(0.05)
		i += 1
	endWhile
	bool opened = i < 40
	i = 0
	while opened && i < 10 && !UI.GetBool("Journal Menu", "_root.QuestJournalFader.Menu_mc.mcmDirect")
		Utility.WaitMenuMode(0.05)
		i += 1
	endWhile
	Utility.SetINIInt(OpenFlag, _flagWas)
	if opened && i >= 10 && UI.IsMenuOpen("Journal Menu")	; another mod's pause menu is in use: do what its Mod Configuration entry does
		UI.Invoke("Journal Menu", "_root.QuestJournalFader.Menu_mc.ConfigPanelOpen")
	endIf
endFunction

function CloseModMenu()
	string panel = "_root.ConfigPanelFader.configPanel."
	if !UI.GetBool("Journal Menu", "_root.ConfigPanelFader._visible")	; the pause menu itself is open, not Mod Configuration
		return
	endIf
	if UI.GetBool("Journal Menu", panel + "_bRemapMode") || UI.GetInt("Journal Menu", panel + "_state") != 0	; choosing a key, a dialog is open, or a page is loading
		return
	endIf
	UI.SetBool("Journal Menu", "_root.QuestJournalFader.Menu_mc.mcmDirect", true)
	int i = 0
	while i < 10 && !UI.GetBool("Journal Menu", "_root.QuestJournalFader.Menu_mc.mcmDirect")
		Utility.WaitMenuMode(0.02)
		i += 1
	endWhile
	UI.Invoke("Journal Menu", "_root.QuestJournalFader.Menu_mc.ConfigPanelClose")
endFunction

event OnOptionKeyMapChange(int option, int keyCode, string conflictControl, string conflictName)
	if option != _keyId || keyCode == 1
		return
	endIf
	if conflictControl != ""
		string text = "That key is already used for " + conflictControl
		if conflictName != ""
			text += " (" + conflictName + ")"
		endIf
		if !ShowMessage(text + ". Use it anyway?", true, "$Yes", "$No")
			return
		endIf
	endIf
	_menuKey = keyCode
	SetKeyMapOptionValue(_keyId, _menuKey)
	UseMenuKey()
endEvent

string function GetCustomControl(int keyCode)
	if keyCode == _menuKey
		return "Open mod menu"
	endIf
	return ""
endFunction

function ReadList()
	_hide = true
	_shown = Utility.CreateStringArray(0)
	string text = MiscUtil.ReadFromFile(ListFile)
	if text == ""
		return
	endIf
	string[] lines = StringUtil.Split(text, "\n")
	int i = 0
	while i < lines.Length
		if StringUtil.Find(lines[i], "hide=0") == 0
			_hide = false
		elseIf StringUtil.Find(lines[i], "|") > 0
			_shown = Utility.ResizeStringArray(_shown, _shown.Length + 1, lines[i])
		endIf
		i += 1
	endWhile
endFunction

function WriteList()
	string text = "hide=1\n"
	if !_hide
		text = "hide=0\n"
	endIf
	int i = 0
	while i < _shown.Length
		if _shown[i] != ""
			text += _shown[i] + "\n"
		endIf
		i += 1
	endWhile
	if !MiscUtil.WriteToFile(ListFile, text, false, false)
		ShowMessage("The settings file couldn't be saved.", false)
	endIf
endFunction

; same rule as in the plugin: end of the form ID plus the name, so it survives load order changes
string function KeyOf(Form item)
	return Math.LogicalAnd(item.GetFormID(), 0xFFF) + "|" + item.GetName()
endFunction

string function NameOf(string entry)
	return StringUtil.Substring(entry, StringUtil.Find(entry, "|") + 1)
endFunction

event OnPageReset(string page)
	ReadList()
	SetCursorFillMode(TOP_TO_BOTTOM)
	_wornId = -1
	_wornKey = ""
	_hideId = AddToggleOption("Hide underwear under clothes", _hide)
	_keyId = AddKeyMapOption("Key that opens this mod menu", _menuKey)
	AddEmptyOption()
	AddHeaderOption("Wearing now")
	Form worn = Game.GetPlayer().GetWornForm(0x00000004)
	if worn && worn.GetName() != "" && StringUtil.Find(worn.GetName(), "Undergarments") != 0
		_wornKey = KeyOf(worn)
		AddTextOption(worn.GetName(), "")
		_wornId = AddToggleOption("Show underwear with this", _shown.Find(_wornKey) >= 0)
	else
		AddTextOption("No clothes or armor on your body", "", OPTION_FLAG_DISABLED)
	endIf
	SetCursorPosition(1)
	AddHeaderOption("Underwear shows with these")
	_ids = Utility.CreateIntArray(_shown.Length, -1)
	int i = 0
	while i < _shown.Length && i < 60
		_ids[i] = AddToggleOption(NameOf(_shown[i]), true)
		i += 1
	endWhile
	if _shown.Length == 0
		AddTextOption("Nothing yet", "", OPTION_FLAG_DISABLED)
	endIf
endEvent

event OnOptionSelect(int option)
	if option == _hideId
		_hide = !_hide
	elseIf option == _wornId
		int at = _shown.Find(_wornKey)
		if at >= 0
			_shown[at] = ""
		else
			_shown = Utility.ResizeStringArray(_shown, _shown.Length + 1, _wornKey)
		endIf
	else
		int n = _ids.Find(option)
		if n < 0
			return
		endIf
		_shown[n] = ""
	endIf
	WriteList()
	ForcePageReset()
endEvent

event OnOptionHighlight(int option)
	if option == _hideId
		SetInfoText("On: your separate bra, underwear, garter belt and stockings are hidden while you wear regular clothes or armor. They stay equipped.")
	elseIf option == _keyId
		SetInfoText("Press this key while playing to open Mod Configuration directly, and again to go back to the game. Default: F2.")
	elseIf option == _wornId
		SetInfoText("On: your underwear stays visible with this piece. The choice is remembered for every save.")
	elseIf _ids && _ids.Find(option) >= 0
		SetInfoText("Click to hide underwear under this piece again.")
	endIf
endEvent
