scriptname QuietHUDMenuScript extends SKI_ConfigBase
{Hides the crosshair: always, or whenever your weapon, spells and fists are away. The names and prompts of things you look at are not touched.}

bool _always = false
int _mode = 0
int _neverId = -1
int _drawnId = -1
int _alwaysId = -1
bool _shown = false

event OnGameReload()
	parent.OnGameReload()
	Begin()
endEvent

function Begin()
	RegisterForActorAction(7)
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

function Refresh()
	Show(Wanted(Game.GetPlayer().IsWeaponDrawn()))
endFunction

function Show(bool visible)
	_shown = visible
	UI.InvokeBool("HUD Menu", "_root.HUDMovieBaseInstance.SetCrosshairEnabled", visible)
	if _mode == 0
		UI.SetFloat("HUD Menu", "_root.HUDMovieBaseInstance.CrosshairInstance._alpha", 0.0)
	else
		UI.SetFloat("HUD Menu", "_root.HUDMovieBaseInstance.CrosshairInstance._alpha", 100.0)
	endIf
endFunction

; 7 = starting to draw, 9 = starting to put away, 10 = put away
event OnActorAction(int actionType, Actor who, Form source, int slot)
	if who == Game.GetPlayer()
		Show(Wanted(actionType == 7))
	endIf
endEvent

event OnMenuClose(string menuName)
	Refresh()
endEvent

; catches anything that changes it without an event, such as a werewolf change or another mod
; showing it again only when that's a change leaves True Directional Movement free to hide it while locked on
event OnUpdate()
	bool want = Wanted(Game.GetPlayer().IsWeaponDrawn())
	if !want || !_shown
		Show(want)
	endIf
	RegisterForSingleUpdate(2.0)
endEvent

event OnPageReset(string page)
	SetCursorFillMode(TOP_TO_BOTTOM)
	AddHeaderOption("Crosshair")
	_neverId = AddToggleOption("Never", _mode == 0)
	_drawnId = AddToggleOption("Only with weapons out", _mode == 1)
	_alwaysId = AddToggleOption("Always", _mode == 2)
endEvent

event OnOptionSelect(int option)
	if option == _neverId
		_mode = 0
	elseIf option == _drawnId
		_mode = 1
	elseIf option == _alwaysId
		_mode = 2
	else
		return
	endIf
	Refresh()
	ForcePageReset()
endEvent

event OnOptionHighlight(int option)
	SetInfoText("When to show the crosshair. Names and prompts of things you look at always show.")
endEvent
