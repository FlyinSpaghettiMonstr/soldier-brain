//! A dropped rifle can fall through the ground. It then falls for kilometres until the engine stops on
//! "Entity out of world bounds". Whatever is far below the ground is removed before that.
//! Whoever is knocked out may hold his rifle for minutes before he dies, so it is watched until it has been lying for a while.
class SLB_FallGuard
{
	protected static const float DEPTH = 30;		//!< No cellar is that deep
	protected static const float INTERVAL_MS = 4000;
	protected static const int CHECKS = 12;			//!< So often after it left his hands

	protected static ref array<IEntity> s_aWeapons = {};
	protected static ref array<int> s_aLeft = {};
	protected static float s_fNext_ms;

	//------------------------------------------------------------------------------------------------
	static void Watch(IEntity weapon)
	{
		if (!weapon)
			return;

		int index = s_aWeapons.Find(weapon);
		if (index >= 0)
		{
			s_aLeft[index] = CHECKS;
			return;
		}

		s_aWeapons.Insert(weapon);
		s_aLeft.Insert(CHECKS);
	}

	//------------------------------------------------------------------------------------------------
	//! Called by every squad, works once in a while
	static void Update(float time)
	{
		// The clock starts again with every game
		if (time < s_fNext_ms - 2 * INTERVAL_MS)
		{
			s_aWeapons.Clear();
			s_aLeft.Clear();
			s_fNext_ms = 0;
		}

		if (time < s_fNext_ms)
			return;

		s_fNext_ms = time + INTERVAL_MS;
		WatchPlayers();
		for (int i = s_aWeapons.Count() - 1; i >= 0; i--)
		{
			IEntity weapon = s_aWeapons[i];
			bool done = !weapon;
			if (weapon && !weapon.GetParent())
			{
				vector place = weapon.GetOrigin();
				if (place[1] < GetGame().GetWorld().GetSurfaceY(place[0], place[2]) - DEPTH)
				{
					SLB_Debug.Say(string.Format("[SLB] a dropped weapon fell through the ground at %1, removed", place));
					SCR_EntityHelper.DeleteEntityAndChildren(weapon);
					done = true;
				}
				else
				{
					s_aLeft[i] = s_aLeft[i] - 1;
					done = s_aLeft[i] <= 0;
				}
			}

			if (!done)
				continue;

			s_aWeapons.RemoveOrdered(i);
			s_aLeft.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Their rifles fall like all others
	protected static void WatchPlayers()
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int player : players)
		{
			ChimeraCharacter man = ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(player));
			if (!man || !man.GetCharacterController() || !man.GetCharacterController().GetWeaponManagerComponent())
				continue;

			BaseWeaponComponent weapon = man.GetCharacterController().GetWeaponManagerComponent().GetCurrentWeapon();
			if (weapon)
				Watch(weapon.GetOwner());
		}
	}
}
