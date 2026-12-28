scriptname NPCHeightsMenuScript extends SKI_ConfigBase
{Settings page for NPC Heights. The plugin reads the same text file, so choices apply right away and to every save.}

string property ListFile = "Data/SKSE/Plugins/NPCHeights.txt" autoReadonly

bool _on = true
string[] _names
float[] _men
float[] _women
int[] _menIds
int[] _womenIds
int _onId = -1
int _resetId = -1
int _youId = -1
int _unlockId = -1
bool _unlocked = false
float _shortest = 0.81
float _tallest = 1.14

; rows 0 to 10 are the races, 11 is the usual difference, 12 the biggest difference, 13 children, 14 how much children differ
function Defaults()
	_on = true
	_names = new string[15]
	_men = new float[15]
	_women = new float[15]
	Row(0, "Orc", 1.07, 1.02)
	Row(1, "High Elf", 1.05, 1.00)
	Row(2, "Nord", 1.02, 0.97)
	Row(3, "Redguard", 1.01, 0.96)
	Row(4, "Argonian", 1.01, 0.96)
	Row(5, "Dark Elf", 1.00, 0.95)
	Row(6, "Khajiit", 0.99, 0.94)
	Row(7, "Imperial", 0.98, 0.93)
	Row(8, "Breton", 0.97, 0.92)
	Row(9, "Elder", 0.96, 0.91)
	Row(10, "Wood Elf", 0.94, 0.90)
	Row(11, "variation", 0.03, 0.04)
	Row(12, "limit", 0.07, 0.09)
	Row(13, "Child", 0.80, 0.80)
	Row(14, "child variation", 0.02, 0.02)
endFunction

function Row(int i, string name, float man, float woman)
	_names[i] = name
	_men[i] = man
	_women[i] = woman
endFunction

string function Trim(string s)
	int first = 0
	int last = StringUtil.GetLength(s) - 1
	while first <= last && StringUtil.AsOrd(StringUtil.GetNthChar(s, first)) <= 32
		first += 1
	endWhile
	while last >= first && StringUtil.AsOrd(StringUtil.GetNthChar(s, last)) <= 32
		last -= 1
	endWhile
	if last < first
		return ""
	endIf
	return StringUtil.Substring(s, first, last - first + 1)
endFunction

function ReadList()
	Defaults()
	string text = MiscUtil.ReadFromFile(ListFile)
	if text == ""
		return
	endIf
	string[] lines = StringUtil.Split(text, "\n")
	int i = 0
	while i < lines.Length
		int eq = StringUtil.Find(lines[i], "=")
		if eq > 0 && StringUtil.GetNthChar(lines[i], 0) != ";"
			string name = Trim(StringUtil.Substring(lines[i], 0, eq))
			string value = StringUtil.Substring(lines[i], eq + 1)
			int comma = StringUtil.Find(value, ",")
			if name == "enabled"
				_on = (Trim(value) as int) != 0
			elseIf comma > 0
				int at = _names.Find(name)
				if at >= 0
					_men[at] = Trim(StringUtil.Substring(value, 0, comma)) as float
					_women[at] = Trim(StringUtil.Substring(value, comma + 1)) as float
				endIf
			endIf
		endIf
		i += 1
	endWhile
endFunction

string function LineOf(int i)
	return _names[i] + " = " + _men[i] + ", " + _women[i] + "\n"
endFunction

function WriteList()
	string text = "; NPC Heights - settings. You can also change these in the game: Mod Configuration > NPC Heights.\n; 1.00 is Skyrim's standard height. Each line is: race = average man, average woman\n"
	text += "enabled = " + (_on as int) + "\n"
	int i = 0
	while i < 11
		text += LineOf(i)
		i += 1
	endWhile
	text += "; how much people differ (men, women): about two thirds are within this much of their average\n" + LineOf(11)
	text += "; nobody is further than this from their average (men, women)\n" + LineOf(12)
	text += "; children (boys, girls)\n" + LineOf(13) + LineOf(14)
	if !MiscUtil.WriteToFile(ListFile, text, false, false)
		ShowMessage("The settings file couldn't be saved.", false)
	endIf
endFunction

function Sliders(int i, string label)
	int flag = OPTION_FLAG_NONE
	if !_on
		flag = OPTION_FLAG_DISABLED
	endIf
	_menIds[i] = AddSliderOption(label, _men[i], "{2}", flag)
	_womenIds[i] = AddSliderOption(label, _women[i], "{2}", flag)
endFunction

; the shortest woman and the tallest man the settings above can produce
function FindRange()
	_shortest = 9.0
	_tallest = 0.0
	int i = 0
	while i < 11
		if _women[i] < _shortest
			_shortest = _women[i]
		endIf
		if _men[i] > _tallest
			_tallest = _men[i]
		endIf
		i += 1
	endWhile
	_shortest -= _women[12]
	_tallest += _men[12]
	if _shortest < 0.5
		_shortest = 0.5
	endIf
	if _tallest > 1.5
		_tallest = 1.5
	endIf
endFunction

; GetScale counts the race's own height and SetScale doesn't, so work out what a scale of 1 comes to first
function SetOwnHeight(float height)
	Actor you = Game.GetPlayer()
	you.SetScale(1.0)
	float unit = you.GetScale()
	if unit <= 0.0
		unit = 1.0
	endIf
	you.SetScale(height / unit)
endFunction

event OnPageReset(string page)
	ReadList()
	_menIds = new int[15]
	_womenIds = new int[15]
	SetCursorFillMode(LEFT_TO_RIGHT)
	_onId = AddToggleOption("Give everyone their own height", _on)
	_resetId = AddTextOption("Back to the original settings", "RESET")
	AddHeaderOption("You")
	AddHeaderOption("")
	FindRange()
	_youId = AddSliderOption("Player height", Game.GetPlayer().GetScale(), "{2}")
	_unlockId = AddToggleOption("Unlock slider", _unlocked)
	AddHeaderOption("Men: average height")
	AddHeaderOption("Women: average height")
	int i = 0
	while i < 11
		if _names[i] == "Elder"
			Sliders(i, "Elderly people")
		else
			Sliders(i, _names[i])
		endIf
		i += 1
	endWhile
	AddHeaderOption("Men: how much they differ")
	AddHeaderOption("Women: how much they differ")
	Sliders(11, "Usual difference")
	Sliders(12, "Biggest difference")
	AddHeaderOption("Boys")
	AddHeaderOption("Girls")
	Sliders(13, "Average height")
	Sliders(14, "Usual difference")
endEvent

event OnOptionSelect(int option)
	if option == _unlockId
		if !_unlocked && !ShowMessage("This will make your character comically small or big. Use with caution.", true, "Unlock", "$Cancel")
			return
		endIf
		_unlocked = !_unlocked
		SetToggleOptionValue(option, _unlocked)
		return
	endIf
	if option == _onId
		_on = !_on
	elseIf option == _resetId
		if !ShowMessage("Put every height back to the original settings?", true, "$Yes", "$No")
			return
		endIf
		Defaults()
	else
		return
	endIf
	WriteList()
	ForcePageReset()
endEvent

event OnOptionSliderOpen(int option)
	if option == _youId
		SetSliderDialogStartValue(Game.GetPlayer().GetScale())
		SetSliderDialogDefaultValue(1.0)
		if _unlocked
			SetSliderDialogRange(0.20, 3.00)
		else
			SetSliderDialogRange(_shortest, _tallest)
		endIf
		SetSliderDialogInterval(0.01)
		return
	endIf
	int i = _menIds.Find(option)
	float now
	float usual
	bool man = i >= 0
	if man
		now = _men[i]
	else
		i = _womenIds.Find(option)
		if i < 0
			return
		endIf
		now = _women[i]
	endIf
	float[] men = _men
	float[] women = _women
	bool wasOn = _on
	Defaults()
	if man
		usual = _men[i]
	else
		usual = _women[i]
	endIf
	_men = men
	_women = women
	_on = wasOn
	SetSliderDialogStartValue(now)
	SetSliderDialogDefaultValue(usual)
	if i == 11 || i == 14
		SetSliderDialogRange(0.0, 0.10)
	elseIf i == 12
		SetSliderDialogRange(0.0, 0.20)
	elseIf i == 13
		SetSliderDialogRange(0.60, 1.00)
	else
		SetSliderDialogRange(0.75, 1.25)
	endIf
	SetSliderDialogInterval(0.01)
endEvent

event OnOptionSliderAccept(int option, float value)
	if option == _youId
		SetOwnHeight(value)
		SetSliderOptionValue(option, Game.GetPlayer().GetScale(), "{2}")
		return
	endIf
	int i = _menIds.Find(option)
	if i >= 0
		_men[i] = value
	else
		i = _womenIds.Find(option)
		if i < 0
			return
		endIf
		_women[i] = value
	endIf
	SetSliderOptionValue(option, value, "{2}")
	WriteList()
endEvent

event OnOptionHighlight(int option)
	if option == _youId
		SetInfoText("Your character's height on the same scale as everyone else, where 1.00 is Skyrim's standard. Goes from the shortest woman to the tallest man you could meet.")
	elseIf option == _unlockId
		SetInfoText("Lets the slider go from 0.20 to 3.00. Will make your character comically small or big, use with caution.")
	elseIf option == _onId
		SetInfoText("Off: everyone goes back to the game's own heights. You, creatures and anyone with a special size are never changed.")
	elseIf option == _resetId
		SetInfoText("Women average about 0.95 and men about 1.00, with Orcs the tallest.")
	elseIf _menIds && (_menIds.Find(option) == 11 || _womenIds.Find(option) == 11 || _menIds.Find(option) == 14 || _womenIds.Find(option) == 14)
		SetInfoText("About two thirds of people are within this much of their average. 0.00 makes everyone the same.")
	elseIf _menIds && (_menIds.Find(option) == 12 || _womenIds.Find(option) == 12)
		SetInfoText("Nobody is taller or shorter than their average by more than this.")
	elseIf _menIds && (_menIds.Find(option) == 13 || _womenIds.Find(option) == 13)
		SetInfoText("Average height of children. The game's own is 0.80.")
	elseIf _menIds && (_menIds.Find(option) >= 0 || _womenIds.Find(option) >= 0)
		SetInfoText("Average height, where 1.00 is Skyrim's standard. People nearby change when you close the menu.")
	endIf
endEvent
