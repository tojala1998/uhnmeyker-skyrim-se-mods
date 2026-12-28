scriptname QuietHUDMenuScript extends SKI_ConfigBase
{Hides the crosshair: always, or whenever your weapon, spells and fists are away. It can still show while you aim a bow or crossbow. The names and prompts of things you look at are not touched.}

bool _always = false
int _mode = 0
int _neverId = -1
int _drawnId = -1
int _alwaysId = -1
int _aimId = -1
bool _noAim = false
bool _shown = false

event OnGameReload()
	parent.OnGameReload()
	Begin()
endEvent

function Begin()
	RegisterForActorAction(7)
	RegisterForActorAction(8)
	RegisterForActorAction(9)
	RegisterForActorAction(10)
	RegisterForMenu("Loading Menu")
	RegisterForMenu("Journal Menu")
	RegisterForMenu("RaceSex Menu")
	Refresh()
	RegisterForSingleUpdate(2.0)
endFunction

; 0 = never, 1 = only with weapons out, 2 = always. 0 is also what a save from before this choice starts with
bool function Wanted(bool drawn)
	return _mode == 2 || (_mode == 1 && drawn)
endFunction

; a bow or crossbow in hand, so aiming has to be watched closely
bool function Watching(Actor who, bool drawn)
	if _noAim || _mode == 2 || !drawn
		return false
	endIf
	int held = who.GetEquippedItemType(1)
	return held == 7 || held == 12
endFunction

; bBowDrawn is on while a bow is held drawn or a crossbow is raised. iState covers the pull itself, which only bows have
bool function Aiming(Actor who)
	if who.GetAnimationVariableBool("bBowDrawn")
		return true
	endIf
	if who.GetEquippedItemType(1) != 7
		return false
	endIf
	int now = who.GetAnimationVariableInt("iState")
	return now > 0 && (now == who.GetAnimationVariableInt("iState_NPCBowDrawn") || now == who.GetAnimationVariableInt("iState_NPCBowDrawnQuickShot"))
endFunction

function Refresh()
	Actor who = Game.GetPlayer()
	bool drawn = who.IsWeaponDrawn()
	Show(Wanted(drawn) || (Watching(who, drawn) && Aiming(who)))
endFunction

function Show(bool visible)
	_shown = visible
	UI.InvokeBool("HUD Menu", "_root.HUDMovieBaseInstance.SetCrosshairEnabled", visible)
	if _mode == 0 && !visible
		UI.SetFloat("HUD Menu", "_root.HUDMovieBaseInstance.CrosshairInstance._alpha", 0.0)
	else
		UI.SetFloat("HUD Menu", "_root.HUDMovieBaseInstance.CrosshairInstance._alpha", 100.0)
	endIf
endFunction

; 7 = starting to draw, 8 = drawn, 9 = starting to put away, 10 = put away
event OnActorAction(int actionType, Actor who, Form source, int slot)
	if who == Game.GetPlayer()
		if actionType == 8
			RegisterForSingleUpdate(0.1)
			return
		endIf
		Show(Wanted(actionType == 7))
	endIf
endEvent

event OnMenuClose(string menuName)
	Refresh()
endEvent

; catches anything that changes it without an event, such as a werewolf change or another mod
; showing it again only when that's a change leaves True Directional Movement free to hide it while locked on
event OnUpdate()
	Actor who = Game.GetPlayer()
	bool drawn = who.IsWeaponDrawn()
	bool want = Wanted(drawn)
	if Watching(who, drawn)
		if !want
			want = Aiming(who)
		endIf
		if want != _shown
			Show(want)
		endIf
		RegisterForSingleUpdate(0.1)
		return
	endIf
	if !want || !_shown
		Show(want)
	endIf
	if drawn && !_noAim
		RegisterForSingleUpdate(0.5)
	else
		RegisterForSingleUpdate(2.0)
	endIf
endEvent

event OnPageReset(string page)
	SetCursorFillMode(TOP_TO_BOTTOM)
	AddHeaderOption("Crosshair")
	_neverId = AddToggleOption("Never", _mode == 0)
	_drawnId = AddToggleOption("Only with weapons out", _mode == 1)
	_alwaysId = AddToggleOption("Always", _mode == 2)
	AddEmptyOption()
	_aimId = AddToggleOption("Also while aiming a bow or crossbow", !_noAim)
endEvent

event OnOptionSelect(int option)
	if option == _neverId
		_mode = 0
	elseIf option == _drawnId
		_mode = 1
	elseIf option == _alwaysId
		_mode = 2
	elseIf option == _aimId
		_noAim = !_noAim
	else
		return
	endIf
	Refresh()
	ForcePageReset()
endEvent

event OnOptionHighlight(int option)
	SetInfoText("When to show the crosshair. Names and prompts of things you look at always show.")
endEvent
