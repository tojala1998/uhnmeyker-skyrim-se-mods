scriptname VolumeMixerMenuScript extends SKI_ConfigBase
{Settings page for Volume Mixer. The plugin fills in the list of sliders and reads the choices from the same text file, so they apply right away and to every save.}

string property ListFile = "Data/SKSE/Plugins/VolumeMixer.txt" autoReadonly

int _overall = 0
bool _voices = false
int _voicePercent = 50
bool _unlocked = false
bool _accepted = false
int _count = 0
string[] _key
string[] _name
int[] _volume
int[] _boost
int[] _volumeId
int[] _boostId
int _overallId = -1
int _lockedId = -1
int _voicesId = -1
int _voicePercentId = -1
int _unlockId = -1

string function Warning()
	return "This can make the game VERY loud.\n\nBoosts add up. The master boost at its maximum plus any one slider at its maximum is +36 decibels, a massive increase.\n\nTurn your speakers or headphones down first, raise one thing at a time, and go a little at a time."
endFunction

int function Number(string line, int from)
	return StringUtil.Substring(line, from) as int
endFunction

bool function Load()
	string[] lines = PapyrusUtil.StringSplit(MiscUtil.ReadFromFile(ListFile), "\n")
	_key = new string[64]
	_name = new string[64]
	_volume = new int[64]
	_boost = new int[64]
	_volumeId = new int[64]
	_boostId = new int[64]
	_count = 0
	int i = 0
	while i < lines.Length
		string line = lines[i]
		if StringUtil.Find(line, "slider = ") == 0 && _count < 64
			string[] part = PapyrusUtil.StringSplit(StringUtil.Substring(line, 9), "|")
			if part.Length >= 5
				_key[_count] = part[0] + "|" + part[1]
				_volume[_count] = part[2] as int
				_boost[_count] = part[3] as int
				_name[_count] = part[4]
				_count += 1
			endIf
		elseIf StringUtil.Find(line, "overall boost = ") == 0
			_overall = Number(line, 16)
		elseIf StringUtil.Find(line, "voice enhancer = ") == 0
			_voices = Number(line, 17) != 0
		elseIf StringUtil.Find(line, "voices louder by = ") == 0
			_voicePercent = Number(line, 19)
		elseIf StringUtil.Find(line, "unlock sliders = ") == 0
			_unlocked = Number(line, 17) != 0
		elseIf StringUtil.Find(line, "warning accepted = ") == 0
			_accepted = Number(line, 19) != 0
		endIf
		i += 1
	endWhile
	return _count > 0
endFunction

function Save()
	string text = "; Volume Mixer settings. Also in the game: Mod Configuration > Volume Mixer.\n"
	text += "; decibels added to the whole game, 0 to 18. Peaks are held back so they don't distort, but this adds to the sliders below: 18 here and 18 there is 36, which is very loud\noverall boost = " + _overall + "\n"
	text += "; 1 = voices are louder by the percentage below, 0 to 200\nvoice enhancer = " + (_voices as int) + "\nvoices louder by = " + _voicePercent + "\n"
	text += "; 1 = the last number of each slider below is used\nunlock sliders = " + (_unlocked as int) + "\n"
	text += "; 1 = the warning about loud settings was accepted in the game\nwarning accepted = " + (_accepted as int) + "\n"
	text += "; mod|number|volume in percent|decibels over 100%, 0 to 18|name. The plugin fills in this list\n"
	int i = 0
	while i < _count
		text += "slider = " + _key[i] + "|" + _volume[i] + "|" + _boost[i] + "|" + _name[i] + "\n"
		i += 1
	endWhile
	if !MiscUtil.WriteToFile(ListFile, text, false, false)
		ShowMessage("The settings file couldn't be saved.", false)
	endIf
endFunction

bool function Accept()
	if !_accepted
		_accepted = ShowMessage(Warning(), true, "I understand", "Cancel")
	endIf
	return _accepted
endFunction

event OnPageReset(string page)
	bool listed = Load()
	SetCursorFillMode(LEFT_TO_RIGHT)
	AddHeaderOption("Whole game")
	AddHeaderOption("Voices")
	_overallId = -1
	_lockedId = -1
	if _accepted
		_overallId = AddSliderOption("Master boost", _overall, "+{0} dB")
	else
		_lockedId = AddTextOption("Master boost: +" + _overall + " dB", "READ WARNING")
	endIf
	_voicesId = AddToggleOption("Voice enhancer", _voices)
	AddEmptyOption()
	int flags = OPTION_FLAG_NONE
	if !_voices
		flags = OPTION_FLAG_DISABLED
	endIf
	_voicePercentId = AddSliderOption("Voices louder by", _voicePercent, "{0}%", flags)
	AddHeaderOption("Every volume slider")
	AddHeaderOption("")
	_unlockId = AddToggleOption("Unlock sliders (up to +18 dB)", _unlocked)
	AddEmptyOption()
	if !listed
		AddTextOption("The plugin hasn't listed any sliders yet", "")
	endIf
	int i = 0
	while i < _count
		_volumeId[i] = AddSliderOption(_name[i], _volume[i], "{0}%")
		if _unlocked
			_boostId[i] = AddSliderOption("     over its maximum", _boost[i], "+{0} dB")
		else
			_boostId[i] = -1
		endIf
		i += 1
	endWhile
endEvent

event OnOptionSelect(int option)
	if option == _voicesId
		_voices = !_voices
		Save()
		ForcePageReset()
	elseIf option == _lockedId
		if Accept()
			Save()
			ForcePageReset()
		endIf
	elseIf option == _unlockId
		if _unlocked || Accept()
			_unlocked = !_unlocked
			Save()
			ForcePageReset()
		endIf
	endIf
endEvent

function Dialog(int value, int standard, int low, int high, int step)
	SetSliderDialogStartValue(value)
	SetSliderDialogDefaultValue(standard)
	SetSliderDialogRange(low, high)
	SetSliderDialogInterval(step)
endFunction

event OnOptionSliderOpen(int option)
	if option == _overallId
		Dialog(_overall, 0, 0, 18, 1)
	elseIf option == _voicePercentId
		Dialog(_voicePercent, 50, 0, 200, 5)
	else
		int i = _volumeId.Find(option)
		if i >= 0 && i < _count
			Dialog(_volume[i], 100, 0, 100, 1)
		else
			i = _boostId.Find(option)
			if i >= 0 && i < _count
				Dialog(_boost[i], 0, 0, 18, 1)
			endIf
		endIf
	endIf
endEvent

event OnOptionSliderAccept(int option, float value)
	string format = "{0}%"
	if option == _overallId
		_overall = value as int
		format = "+{0} dB"
	elseIf option == _voicePercentId
		_voicePercent = value as int
	else
		int i = _volumeId.Find(option)
		if i >= 0 && i < _count
			_volume[i] = value as int
		else
			i = _boostId.Find(option)
			if i < 0 || i >= _count
				return
			endIf
			_boost[i] = value as int
			format = "+{0} dB"
		endIf
	endIf
	Save()
	SetSliderOptionValue(option, value, format)
endEvent

event OnOptionHighlight(int option)
	if option == _overallId || option == _lockedId
		SetInfoText("Makes the whole game louder. +6 dB doubles the signal. It adds to every slider below, so the master and one slider both at +18 make +36 dB: use it carefully. Loud moments are held back so they don't distort.")
	elseIf option == _voicesId || option == _voicePercentId
		SetInfoText("Makes everything people say louder, on top of the Voice slider.")
	elseIf option == _unlockId
		SetInfoText("Lets each slider go up to 18 dB over its normal maximum. Boosts add up with the master boost, so raise them a little at a time.")
	elseIf _volumeId.Find(option) >= 0
		SetInfoText("The same slider as in Settings > Audio. Changes made here are remembered; the game itself only remembers eight sliders. Effects also covers footsteps, weather, magic and other sliders that belong to it.")
	elseIf _boostId.Find(option) >= 0
		SetInfoText("Added on top of this slider, and on top of the master boost. +18 dB is eight times the signal: go a little at a time.")
	endIf
endEvent
