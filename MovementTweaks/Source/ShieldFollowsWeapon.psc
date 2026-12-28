scriptname ShieldFollowsWeapon extends ReferenceAlias
{Takes the player's shield off when the weapon in the right hand is unequipped and nothing replaces it.}

event OnObjectUnequipped(Form item, ObjectReference ref)
	if item as Weapon
		RegisterForSingleUpdate(0.4)
	endIf
endEvent

; a moment later, so swapping one weapon for another leaves the shield on
event OnUpdate()
	Actor you = Game.GetPlayer()
	if (GetOwningQuest() as MovementTweaksMenuScript).ShieldFollowsWeapon() && !you.GetEquippedObject(1)
		Armor shield = you.GetEquippedShield()
		if shield
			you.UnequipItem(shield, false, true)
		endIf
	endIf
endEvent
