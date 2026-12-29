//! Hands and weapon: aims like a person, fires in bursts, never through a friend or into the wall in front of him
class SLB_Gun : Managed
{
	protected SLB_Brain m_Brain;
	protected SCR_CharacterControllerComponent m_Controller;
	protected SCR_AIUtilityComponent m_Utility;
	protected IEntity m_Self;

	protected vector m_vTarget;
	protected float m_fTargetSince_ms;
	protected vector m_vError;
	protected vector m_vErrorGoal;
	protected float m_fLastDrift_ms;
	protected float m_fNextError_ms;
	protected float m_fBurstEnd_ms;
	protected float m_fNextBurst_ms;
	protected float m_fLastCall_ms;
	protected ref array<IEntity> m_aMagazines = {};
	protected vector m_vPreFire;
	protected int m_iLikely;
	protected bool m_bAuto;
	protected float m_fNextMagazines_ms;
	protected float m_fSweepStart_ms;
	protected int m_iSweepSide = 1;
	protected int m_iFireMode = -1;
	protected float m_fPreFireEnd_ms;
	protected float m_fNextPreFire_ms;
	int m_iBlindShots;
	protected int m_iLastAmmo;
	string m_sWait;		//!< Why he does not fire although he wants to

	protected static const float ERROR_FIRST = 1.2;		//!< [deg]
	protected static const float ERROR_SETTLED = 0.25;
	protected static const float ERROR_SETTLED_FAR = 0.65;	//!< Long firefights: many rounds, few hits
	protected static const float ERROR_FAR = 90;			//!< [m]
	protected static const float SETTLE_MS = 1600;
	protected static const float ERROR_INTERVAL_MS = 600;
	protected static const float DRIFT_MS = 350;
	protected static const float WALL_CHECK = 2.5;
	protected static const float SWEEP_MS = 1700;			//!< Once from one side to the other
	protected static const float SWEEP_ANGLE = 14;			//!< To each side [deg]
	protected static const float EXACT_S = 4;
	protected static const float PRE_FIRE_MS = 900;
	protected static const float PRE_FIRE_PAUSE_MS = 2600;
	protected static const float PRE_FIRE_DISTANCE = 30;
	protected static const float PRE_FIRE_AGE_S = 30;
	protected static const float FRIEND_WIDTH_FAR = 1.2;
	protected static const float FRIEND_WIDTH_GUESS = 3;
	protected static const float FRIEND_WIDTH_NEAR = 0.45;	//!< Shoulders and a hand more
	protected static const float FRIEND_WIDTH_BESIDE = 0.35;
	protected static const float BARREL_LENGTH = 0.7;
	protected static const float FRIEND_AHEAD_S = 0.25;
	protected static const float FRIENDS_INTERVAL_MS = 500;
	protected static const float SHIFT_ANGLE = 9;
	protected ref array<ChimeraCharacter> m_aFriends = {};
	protected float m_fNextFriends_ms;
	protected static const float FRIEND_DISTANCE = 300;	//!< Across the yard, too: a bullet does not stop at the enemy

	//------------------------------------------------------------------------------------------------
	void SLB_Gun(notnull SLB_Brain brain, notnull SCR_AIUtilityComponent utility, notnull SCR_CharacterControllerComponent controller)
	{
		m_Brain = brain;
		m_Utility = utility;
		m_Controller = controller;
		m_Self = utility.m_OwnerEntity;
		controller.m_SLB_Gun = this;
	}

	protected IEntity m_Held;

	//------------------------------------------------------------------------------------------------
	//! What he had in his hands last, also when he has dropped it
	IEntity GetHeld() { return m_Held; }

	//------------------------------------------------------------------------------------------------
	BaseWeaponComponent GetWeapon()
	{
		if (!m_Controller.GetWeaponManagerComponent())
			return null;

		BaseWeaponComponent weapon = m_Controller.GetWeaponManagerComponent().GetCurrentWeapon();
		if (weapon)
			m_Held = weapon.GetOwner();

		return weapon;
	}

	//------------------------------------------------------------------------------------------------
	int GetAmmo()
	{
		BaseWeaponComponent weapon = GetWeapon();
		if (!weapon || !weapon.GetCurrentMagazine())
			return 0;

		return weapon.GetCurrentMagazine().GetAmmoCount();
	}

	//------------------------------------------------------------------------------------------------
	//! 0..1
	float GetAmmoPart()
	{
		BaseWeaponComponent weapon = GetWeapon();
		if (!weapon || !weapon.GetCurrentMagazine() || weapon.GetCurrentMagazine().GetMaxAmmoCount() <= 0)
			return 0;

		return weapon.GetCurrentMagazine().GetAmmoCount() / (float)weapon.GetCurrentMagazine().GetMaxAmmoCount();
	}

	//------------------------------------------------------------------------------------------------
	//! What he carries for the weapon of somebody else
	int FindMagazinesFor(notnull SLB_Gun other, notnull array<IEntity> result)
	{
		BaseWeaponComponent weapon = other.GetWeapon();
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(m_Self.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory || !weapon || !weapon.GetCurrentMuzzle() || !weapon.GetCurrentMuzzle().GetMagazineWell())
			return 0;

		typename well = weapon.GetCurrentMuzzle().GetMagazineWell().Type();
		array<IEntity> items = {};
		inventory.GetItems(items, EStoragePurpose.PURPOSE_DEPOSIT);
		foreach (IEntity item : items)
		{
			BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
			if (magazine && magazine.GetMagazineWell() && magazine.GetMagazineWell().Type() == well && magazine.GetAmmoCount() > 0)
				result.Insert(item);
		}

		return result.Count();
	}

	//------------------------------------------------------------------------------------------------
	bool UsesSameMagazines(notnull SLB_Gun other)
	{
		BaseWeaponComponent mine = GetWeapon();
		BaseWeaponComponent his = other.GetWeapon();
		if (!mine || !his || !mine.GetCurrentMuzzle() || !his.GetCurrentMuzzle() || !mine.GetCurrentMuzzle().GetMagazineWell() || !his.GetCurrentMuzzle().GetMagazineWell())
			return false;

		return mine.GetCurrentMuzzle().GetMagazineWell().Type() == his.GetCurrentMuzzle().GetMagazineWell().Type();
	}

	ResourceName m_sStockMagazine;
	ResourceName m_sStockGrenade;
	float m_fNextStock_ms;
	float m_fNextStockGrenade_ms;
	int m_iStockGrenades;
	protected bool m_bStockGrenadeAsked;

	//------------------------------------------------------------------------------------------------
	//! What he started with is what the boxes in his house hold
	void RememberStock()
	{
		if (m_sStockMagazine.IsEmpty())
		{
			GetMagazines();
			if (!m_aMagazines.IsEmpty() && m_aMagazines[0] && m_aMagazines[0].GetPrefabData())
				m_sStockMagazine = m_aMagazines[0].GetPrefabData().GetPrefabName();
		}

		if (m_bStockGrenadeAsked)
			return;

		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(m_Self.FindComponent(SCR_InventoryStorageManagerComponent));
		if (!inventory)
			return;

		m_bStockGrenadeAsked = true;
		array<IEntity> items = {};
		inventory.GetItems(items, EStoragePurpose.PURPOSE_ANY);
		foreach (IEntity item : items)
		{
			BaseWeaponComponent weapon = BaseWeaponComponent.Cast(item.FindComponent(BaseWeaponComponent));
			if (!weapon || weapon.GetWeaponType() != EWeaponType.WT_FRAGGRENADE || !item.GetPrefabData())
				continue;

			m_sStockGrenade = item.GetPrefabData().GetPrefabName();
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Magazines which are worth a reload, those with a few rounds left do not count
	int CountFull()
	{
		GetMagazines();
		int count;
		foreach (IEntity item : m_aMagazines)
		{
			if (!item)
				continue;

			BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
			if (magazine && magazine.GetAmmoCount() > 0.7 * magazine.GetMaxAmmoCount())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! \param swap one with a few rounds left stays behind for it
	bool Take(ResourceName prefab, bool swap = false)
	{
		SCR_InventoryStorageManagerComponent inventory = SCR_InventoryStorageManagerComponent.Cast(m_Self.FindComponent(SCR_InventoryStorageManagerComponent));
		if (prefab.IsEmpty() || !inventory)
			return false;

		if (swap)
		{
			foreach (IEntity item : m_aMagazines)
			{
				if (!item)
					continue;

				BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
				if (!magazine || magazine.GetAmmoCount() > 0.7 * magazine.GetMaxAmmoCount())
					continue;

				inventory.TryDeleteItem(item);
				break;
			}
		}

		m_fNextMagazines_ms = 0;
		if (!inventory.TrySpawnPrefabToStorage(prefab, purpose: EStoragePurpose.PURPOSE_DEPOSIT))
			return false;

		m_fNextMagazines_ms = 0;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return how many magazines changed hands
	int Give(notnull SLB_Gun other, int count)
	{
		SCR_InventoryStorageManagerComponent own = SCR_InventoryStorageManagerComponent.Cast(m_Self.FindComponent(SCR_InventoryStorageManagerComponent));
		SCR_InventoryStorageManagerComponent his = SCR_InventoryStorageManagerComponent.Cast(other.m_Self.FindComponent(SCR_InventoryStorageManagerComponent));
		array<IEntity> magazines = {};
		if (!own || !his || FindMagazinesFor(other, magazines) == 0)
			return 0;

		int given;
		foreach (IEntity magazine : magazines)
		{
			if (given >= count || !magazine.GetPrefabData() || !his.TrySpawnPrefabToStorage(magazine.GetPrefabData().GetPrefabName(), purpose: EStoragePurpose.PURPOSE_DEPOSIT))
				break;

			own.TryDeleteItem(magazine);
			given++;
		}

		m_fNextMagazines_ms = 0;
		other.m_fNextMagazines_ms = 0;
		return given;
	}

	//------------------------------------------------------------------------------------------------
	//! Magazines in his pockets which fit
	int GetMagazines()
	{
		float time = SLB_Utils.GetTime();
		if (time < m_fNextMagazines_ms)
			return m_aMagazines.Count();

		m_fNextMagazines_ms = time + 2000;
		m_aMagazines.Clear();
		return FindMagazinesFor(this, m_aMagazines);
	}

	//------------------------------------------------------------------------------------------------
	//! The fullest one
	float m_fAsked_ms = -100000;	//!< The last reload which was wanted, all others come from the game

	//------------------------------------------------------------------------------------------------
	bool Reload()
	{
		m_fAsked_ms = SLB_Utils.GetTime();
		m_fNextMagazines_ms = 0;
		GetMagazines();
		IEntity best;
		int bestCount = GetAmmo();
		foreach (IEntity item : m_aMagazines)
		{
			if (!item)
				continue;

			int count = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent)).GetAmmoCount();
			if (count <= bestCount)
				continue;

			best = item;
			bestCount = count;
		}

		m_fNextMagazines_ms = 0;
		return best && m_Controller.ReloadWeaponWith(best);
	}

	protected vector m_vWatchDirection;
	protected float m_fWatch_ms;
	protected float m_fTurnWanted_ms;
	protected static const float WATCH_NEAR = 2.2;
	protected static const float TURN_AFTER_MS = 700;

	//------------------------------------------------------------------------------------------------
	//! Walking past the place he watches is no reason to turn around, and neither is one short thought.
	//! Whoever sees somebody or is shot at turns at once.
	protected vector KeepDirection(vector position)
	{
		float time = SLB_Utils.GetTime();
		vector me = m_Self.GetOrigin();
		bool fresh = time - m_fWatch_ms < 1500 && m_vWatchDirection != vector.Zero;
		m_fWatch_ms = time;
		vector direction = SLB_Utils.DirectionXZ(me, position);
		vector ahead = me + m_vWatchDirection * 6 + "0 1.3 0";
		if (fresh && vector.DistanceXZ(me, position) < WATCH_NEAR)
			return ahead;

		if (fresh && vector.Dot(direction, m_vWatchDirection) < 0.2 && !m_Brain.GetKnowledge().IsShotAt(1) && !m_Brain.IsBreached())
		{
			if (m_fTurnWanted_ms == 0)
				m_fTurnWanted_ms = time;

			if (time - m_fTurnWanted_ms < TURN_AFTER_MS)
				return ahead;
		}

		m_fTurnWanted_ms = 0;
		m_vWatchDirection = direction;
		return position;
	}

	//------------------------------------------------------------------------------------------------
	//! Looks along the barrel at a place, without firing
	void Watch(vector position)
	{
		// Just refused to fire back there: no turning around to look at it either, or he spins
		// On the way in the room is ahead, nobody looks back at the door he came through
		if ((SLB_Utils.GetTime() - m_fBehind_ms < 2500 || m_Brain.GetTask() == SLB_ETaskType.ASSAULT) && m_Brain.IsGuessBehind(position))
		{
			m_Brain.GetBody().AimAt(m_Brain.GetAhead());
			m_Brain.GetBody().m_bFire = false;
			return;
		}

		m_vWanted = m_Brain.ToOpening(position);
		m_fWanted_ms = SLB_Utils.GetTime();
		m_Brain.GetBody().AimAt(KeepDirection(m_vWanted));
		m_Brain.GetBody().m_bFire = false;
	}

	vector m_vWanted;				//!< Where his decision wants him to look, before anything else is put in its place
	float m_fWanted_ms = -1;

	//------------------------------------------------------------------------------------------------
	//! In place of what his decision has just asked for. The other one is not remembered, or he would look
	//! from one to the other and back.
	void WatchInstead(vector position)
	{
		m_vWatchDirection = SLB_Utils.DirectionXZ(m_Self.GetOrigin(), position);
		m_fWatch_ms = SLB_Utils.GetTime();
		m_fTurnWanted_ms = 0;
		m_Brain.GetBody().AimAt(position);
		m_Brain.GetBody().m_bFire = false;
	}

	//------------------------------------------------------------------------------------------------
	void Down()
	{
		m_Brain.GetBody().m_bAim = false;
		m_Brain.GetBody().m_bFire = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Shoots at the corner or the doorway where somebody he does not see would show up.
	//! Short, with pauses, and only as long as the magazine allows it.
	//! \return false when there is no reason to, then he only watches
	//! Is there a magazine with more in it?
	bool HasFuller()
	{
		int count = GetAmmo();
		GetMagazines();
		foreach (IEntity item : m_aMagazines)
		{
			if (!item)
				continue;

			BaseMagazineComponent magazine = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
			if (magazine && magazine.GetAmmoCount() > count + 5)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Belts and drums: long bursts, short pauses, and no reload with half of it left
	bool IsMachineGun()
	{
		BaseWeaponComponent weapon = GetWeapon();
		return weapon && weapon.GetCurrentMagazine() && weapon.GetCurrentMagazine().GetMaxAmmoCount() >= 90;
	}

	//------------------------------------------------------------------------------------------------
	bool HasAmmoToSpare()
	{
		// A belt lasts
		if (IsMachineGun())
			return GetAmmoPart() > 0.12;

		if (GetMagazines() > 1)
			return GetAmmoPart() > 0.4;

		return GetAmmoPart() > 0.6;
	}

	//------------------------------------------------------------------------------------------------
	bool PreFire(SLB_Contact contact, float distanceMax = PRE_FIRE_DISTANCE)
	{
		// The pause between two bursts: nothing else can change the answer
		float time = SLB_Utils.GetTime();
		if (time > m_fPreFireEnd_ms && time < m_fNextPreFire_ms)
			return false;

		if (!contact || contact.m_bVisible || contact.GetAge() > PRE_FIRE_AGE_S || !HasAmmoToSpare() || contact.m_fRadius > 8)
			return false;

		vector me = m_Self.GetOrigin();
		if (Math.AbsFloat(contact.m_vPosition[1] - me[1]) > 2 || vector.Distance(contact.m_vPosition, me) > distanceMax)
			return false;

		if (time > m_fPreFireEnd_ms)
		{
			// One after the other: every edge where he could step out, not always the same spot
			vector watch = m_Brain.GetWatchPoint(contact);
			array<vector> places = {};
			m_Brain.FindLikelyPlaces(contact.m_vPosition, places);

			// From one edge to the next beside it, not from one side of the room to the other and back
			vector barrel = SLB_Utils.DirectionXZ(vector.Zero, m_Self.VectorToParent(vector.Forward));
			for (int i = places.Count() - 1; i >= 0; i--)
			{
				if ((vector.Dot(SLB_Utils.DirectionXZ(me, places[i]), barrel) < 0.5 && places.Count() > 1) || m_Brain.IsAtBack(contact.m_vPosition, places[i]))
					places.RemoveOrdered(i);
			}

			if (!places.IsEmpty())
			{
				m_iLikely++;
				watch = places[m_iLikely - places.Count() * (m_iLikely / places.Count())];
			}
			else if (vector.Dot(SLB_Utils.DirectionXZ(me, watch), SLB_Utils.DirectionXZ(me, contact.m_vPosition)) < 0.7)
			{
				m_fNextPreFire_ms = time + 500;
				return false;
			}

			// Only heard, and he would have to turn his back to the rest: he looks, but does not shoot there
			float seen = 5;
			if (m_Brain.GetTask() == SLB_ETaskType.ASSAULT || m_Brain.GetTask() == SLB_ETaskType.CLEAR)
				seen = 1.5;

			if ((contact.GetSeenAge() > seen || vector.DistanceXZ(watch, me) < WATCH_NEAR) && m_Brain.GetTurn(SLB_Utils.DirectionXZ(me, watch)) > 80)
			{
				m_fNextPreFire_ms = time + 500;
				return false;
			}

			// He covers something: no turning away from it for a guess, and back again
			if (time - m_fWatch_ms < 1500 && !m_Brain.GetKnowledge().IsShotAt(1) && !m_Brain.IsBreached() && vector.Dot(SLB_Utils.DirectionXZ(me, watch), m_vWatchDirection) < 0.3)
			{
				m_fNextPreFire_ms = time + 500;
				return false;
			}

			m_vPreFire = watch;
			m_fPreFireEnd_ms = time + PRE_FIRE_MS;
			if (IsMachineGun())
				m_fPreFireEnd_ms = time + 2.2 * PRE_FIRE_MS;

			float pause = PRE_FIRE_PAUSE_MS;
			if (vector.Distance(contact.m_vPosition, me) < 18)
				pause = Math.RandomFloat(700, 1500);

			if (IsMachineGun())
				pause *= 0.5;

			// Whoever holds a house fires at the door they will come through
			if (m_Brain.IsStationary())
			{
				pause *= 0.6;
				if (vector.Distance(contact.m_vPosition, me) < CRAZY)
				{
					pause *= 0.6;
					m_fPreFireEnd_ms += 600;
				}
			}

			m_fNextPreFire_ms = m_fPreFireEnd_ms + pause;
		}

		Shoot(m_vPreFire);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The same at a place somebody else has chosen
	protected vector m_vSpread;
	protected float m_fSpreadEnd_ms;
	protected vector m_vSlow;
	protected int m_iSlowAmmo = -1;		//!< Rounds when the slow shot began, -1: waiting for the next one
	protected int m_iSlowSeen;
	protected float m_fSlowEnd_ms;
	protected float m_fSlowBurst_ms;
	protected float m_fNextSlow_ms;
	protected static const float SLOW_MS = 5000;		//!< A house they want to take never gets a longer rest
	protected static const float SLOW_MATE = 12;

	//------------------------------------------------------------------------------------------------
	//! A window or door on this side of his house, or simply where he was
	protected vector PickLikely(notnull SLB_Contact contact)
	{
		SLB_PostSet house;
		if (m_Brain.GetSquad())
			house = m_Brain.GetSquad().FindBuildingAt(contact.m_vPosition);

		array<vector> places = {};
		if (house)
		{
			vector toMe = SLB_Utils.DirectionXZ(contact.m_vPosition, m_Brain.GetPosition());
			foreach (SLB_Post post : house.m_aPosts)
			{
				if (vector.Dot(post.m_vDirection, toMe) > 0.35 && vector.Distance(post.m_vPosition, contact.m_vPosition) < 14)
					places.Insert(post.m_vPosition + "0 1.2 0");
			}
		}

		if (places.IsEmpty())
			return contact.GetAimPoint();

		return places[Math.Min(Math.RandomInt(0, places.Count()), places.Count() - 1)];
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody seen for some seconds: not everybody at the same window
	vector GetSpread(notnull SLB_Contact contact)
	{
		if (contact.m_bVisible || contact.GetTrueAge() < 6)
			return contact.GetAimPoint();

		float time = SLB_Utils.GetTime();
		if (time > m_fSpreadEnd_ms)
		{
			m_fSpreadEnd_ms = time + Math.RandomFloat(3000, 6000);
			m_vSpread = PickLikely(contact);
		}

		return m_vSpread;
	}

	//------------------------------------------------------------------------------------------------
	//! Quiet for long and not many magazines left: slow fire is enough to keep heads down
	bool IsSlowEnough(notnull SLB_Contact contact)
	{
		return !IsMachineGun() && contact.m_bHeld && contact.GetTrueAge() > 25 && GetMagazines() < 4;
	}

	//------------------------------------------------------------------------------------------------
	//! A round every few seconds at a place they have decided to take, also when nobody shows up there
	bool SlowFire(SLB_Contact contact)
	{
		int ammo = GetAmmo();
		float time = SLB_Utils.GetTime();
		float interval = SLOW_MS * Math.Min(1, 0.85 * SLB_Experience.GetPause(m_Brain.GetExperience(), 0));
		if (!contact || !contact.m_bHeld || contact.m_bVisible || ammo == 0 || (GetMagazines() == 0 && GetAmmoPart() < 0.5))
		{
			m_iSlowAmmo = -1;
			return false;
		}

		if (m_iSlowAmmo < 0)
		{
			// Any other shot counts as well
			if (ammo < m_iSlowSeen)
				m_fNextSlow_ms = time + interval;

			m_iSlowSeen = ammo;
			if (time < m_fNextSlow_ms)
				return false;

			m_vSlow = PickLikely(contact);
			if (m_Brain.GetSquad() && m_Brain.GetSquad().IsMateWithin(m_Brain, m_vSlow, SLOW_MATE))
			{
				m_fNextSlow_ms = time + 1000;
				return false;
			}

			m_iSlowAmmo = ammo;
			m_fSlowEnd_ms = time + 3000;
			m_fSlowBurst_ms = 0;
		}

		if (ammo < m_iSlowAmmo && m_fSlowBurst_ms == 0)
		{
			m_fSlowBurst_ms = time;
			if (IsMachineGun())
				m_fSlowBurst_ms = time + 600;
		}

		if (time > m_fSlowEnd_ms || (m_fSlowBurst_ms > 0 && time >= m_fSlowBurst_ms))
		{
			m_iSlowAmmo = -1;
			m_iSlowSeen = ammo;
			m_fNextSlow_ms = time + interval;
			return false;
		}

		Shoot(m_vSlow);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool PreFireAt(SLB_Contact contact, vector position)
	{
		float time = SLB_Utils.GetTime();
		if (time > m_fPreFireEnd_ms && time < m_fNextPreFire_ms)
			return false;

		if (!contact || contact.m_bVisible || contact.GetAge() > PRE_FIRE_AGE_S || !HasAmmoToSpare() || vector.Distance(contact.m_vPosition, position) > 5)
			return false;

		if (time > m_fPreFireEnd_ms)
		{
			m_vPreFire = position;
			m_fPreFireEnd_ms = time + PRE_FIRE_MS;
			m_fNextPreFire_ms = m_fPreFireEnd_ms + PRE_FIRE_PAUSE_MS;
			if (IsMachineGun())
			{
				m_fPreFireEnd_ms = time + 2.2 * PRE_FIRE_MS;
				m_fNextPreFire_ms = m_fPreFireEnd_ms + 0.4 * PRE_FIRE_PAUSE_MS;
			}
		}

		Shoot(m_vPreFire);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The longest burst this weapon can fire, and back again
	protected void SetFullAuto(bool on)
	{
		if (on == (m_iFireMode >= 0) || !GetWeapon() || !GetWeapon().GetCurrentMuzzle())
			return;

		BaseMuzzleComponent muzzle = GetWeapon().GetCurrentMuzzle();
		if (!on)
		{
			muzzle.SetFireMode(m_iFireMode);
			m_iFireMode = -1;
			return;
		}

		int best = -1;
		array<BaseFireMode> modes = {};
		muzzle.GetFireModesList(modes);
		m_bAuto = false;
		foreach (int i, BaseFireMode mode : modes)
		{
			if (mode.GetFiremodeType() == EWeaponFiremodeType.Auto)
			{
				best = i;
				m_bAuto = true;
			}
			else if (best < 0 && mode.GetFiremodeType() == EWeaponFiremodeType.Burst)
				best = i;
		}

		if (best < 0)
			return;

		m_iFireMode = muzzle.GetFireModeIndex();
		muzzle.SetFireMode(best);
	}

	//------------------------------------------------------------------------------------------------
	//! Straight at him when he knows where he is, else once across the whole area
	protected void ShootBlind(vector position, float time)
	{
		SLB_Body body = m_Brain.GetBody();
		SetFullAuto(true);
		if (time - m_fLastCall_ms > 700)
		{
			m_fSweepStart_ms = time;
			m_iSweepSide = -m_iSweepSide;
			m_iBlindShots = 0;
			m_iLastAmmo = GetAmmo();
		}

		m_fLastCall_ms = time;
		m_iBlindShots += Math.Max(0, m_iLastAmmo - GetAmmo());
		m_iLastAmmo = GetAmmo();
		SLB_Contact contact = m_Brain.GetMain();
		bool exact = contact && contact.GetSeenAge() < EXACT_S && contact.m_fRadius <= 2 && vector.Distance(contact.m_vPosition, position) < 3;
		vector aim = position;
		if (!exact)
		{
			float part = (time - m_fSweepStart_ms) / SWEEP_MS;
			int passes = part;
			part -= passes;
			if (passes - 2 * (passes / 2) == 1)
				part = 1 - part;

			vector me = m_Self.GetOrigin();
			aim = me + SLB_Utils.RotateY(position - me, m_iSweepSide * SWEEP_ANGLE * (2 * part - 1));
		}

		body.AimAt(ShiftFromFriends(aim));

		// Weapons without full auto need the trigger pulled again
		bool pull = m_bAuto || (time - m_fSweepStart_ms) - 330 * Math.Floor((time - m_fSweepStart_ms) / 330) < 250;
		body.m_bFire = pull && MayFire(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Call it on every update as long as he should shoot there. Blind: arms out of the cover, no look at the sights.
	void Shoot(vector position, bool blind = false, bool guess = true)
	{
		SLB_Body body = m_Brain.GetBody();
		float time = SLB_Utils.GetTime();
		if (guess && m_Brain.IsGuessBehind(position))
		{
			m_fBehind_ms = time;
			m_fPreFireEnd_ms = 0;
			body.AimAt(m_Brain.GetAhead());
			body.m_bFire = false;
			return;
		}

		m_fShoot_ms = time;
		if (blind)
		{
			ShootBlind(position, time);
			return;
		}

		float distance = vector.Distance(m_Self.GetOrigin(), position);
		SetFullAuto(distance < 12);
		if (time - m_fLastCall_ms > 700 || vector.Distance(position, m_vTarget) > 3 + 0.03 * distance)
			m_fTargetSince_ms = time;

		m_fLastCall_ms = time;
		m_vTarget = position;
		if (time > m_fNextError_ms)
		{
			m_fNextError_ms = time + ERROR_INTERVAL_MS;
			float settled = Math.Clamp((time - m_fTargetSince_ms) / SETTLE_MS, 0, 1);
			float degrees = Math.Lerp(ERROR_FIRST, Math.Lerp(ERROR_SETTLED, ERROR_SETTLED_FAR, Math.Clamp((distance - 12) / (ERROR_FAR - 12), 0, 1)), settled) * SLB_Experience.GetError(m_Brain.GetExperience(), m_Brain.GetKnowledge().m_fSuppression);
			if (body.m_bMove)
				degrees *= 1.6;

			float radius = distance * Math.Tan(degrees * Math.DEG2RAD);
			m_vErrorGoal = Vector(Math.RandomFloat(-1, 1), Math.RandomFloat(-0.7, 0.7), Math.RandomFloat(-1, 1)) * radius;
		}

		// The barrel wanders, it does not jump: a jump would keep him from firing until it caught up
		m_vError = vector.Lerp(m_vError, m_vErrorGoal, Math.Clamp((time - m_fLastDrift_ms) / DRIFT_MS, 0, 1));
		m_fLastDrift_ms = time;
		SLB_Contact seen = m_Brain.GetMain();
		if (!(seen && seen.m_bVisible))
		{
			vector opening = m_Brain.ToOpening(position);

			// The way to him begins at his back: he may look there, but no shot at a guess behind him
			if (guess && m_Brain.IsAtBack(position, opening))
			{
				m_fPreFireEnd_ms = 0;
				m_sWait = "the opening is behind him";
				body.AimAt(KeepDirection(opening));
				body.m_bFire = false;
				return;
			}

			position = opening;
		}

		body.AimAt(position + m_vError);
		if (time < m_fBurstEnd_ms)
		{
			body.m_bFire = MayFire(blind);
			return;
		}

		body.m_bFire = false;
		if (time < m_fNextBurst_ms || !MayFire(blind))
			return;

		// Near: long bursts and short pauses. Far: single aimed shots.
		float far = Math.Clamp((distance - 10) / 90, 0, 1);
		float burst = Math.Lerp(Math.RandomFloat(300, 550), Math.RandomFloat(60, 150), far);
		float pause = Math.Lerp(Math.RandomFloat(200, 450), Math.RandomFloat(700, 1500), far);

		// Fire that keeps heads down does not wait for a good picture
		if (m_Brain.GetSquad() && m_Brain.GetSquad().IsCovering(m_Brain))
		{
			burst = Math.Max(burst, Math.RandomFloat(120, 320));
			pause = Math.Min(pause, Math.RandomFloat(450, 900));
		}

		if (IsMachineGun())
		{
			burst *= Math.Lerp(2.8, 4, far);
			pause *= 0.5;
		}

		// They are at his house: whoever holds it gives everything he has
		if (m_Brain.IsStationary() && distance < CRAZY)
		{
			burst *= 1.9;
			pause *= 0.45;
		}

		pause *= SLB_Experience.GetPause(m_Brain.GetExperience(), m_Brain.GetKnowledge().m_fSuppression);

		m_fBurstEnd_ms = time + burst;
		m_fNextBurst_ms = m_fBurstEnd_ms + pause;
		body.m_bFire = true;
	}

	//------------------------------------------------------------------------------------------------
	void Force(float duration_ms)
	{
		m_fForce_ms = SLB_Utils.GetTime() + duration_ms;
	}

	protected float m_fForce_ms;
	protected static const float BLIND_CLEAR = 6;	//!< So far blind rounds have to fly at least, or most of the way to the target [m]
	float m_fBlindMiss;								//!< Where the last blind rounds came down, from the target [m]
	protected static const float CRAZY = 20;
	protected float m_fShoot_ms;
	protected float m_fNextRoom_ms;
	protected float m_fRoomEnd_ms;

	//------------------------------------------------------------------------------------------------
	//! Somebody told him to shoot in this very moment, even when he waits between two bursts
	bool IsShooting()
	{
		return SLB_Utils.GetTime() - m_fShoot_ms < 60;
	}

	//------------------------------------------------------------------------------------------------
	//! Going in where somebody is known to be: short bursts ahead, on the move, without seeing him
	bool FireAhead(vector ahead)
	{
		float time = SLB_Utils.GetTime();
		if (!HasAmmoToSpare())
			return false;

		if (time > m_fRoomEnd_ms)
		{
			if (time < m_fNextRoom_ms)
				return false;

			m_fRoomEnd_ms = time + Math.RandomFloat(450, 750);
			m_fNextRoom_ms = m_fRoomEnd_ms + Math.RandomFloat(300, 600);
		}

		Shoot(ahead);
		return true;
	}


	//------------------------------------------------------------------------------------------------
	//! The look before he pulls the trigger. It comes only 5 to 25 times a second, in between MayKeepFiring looks after it.
	protected bool MayFire(bool blind)
	{
		// Let go since the last look: off for this whole tick, so that the fire node starts again
		float time = SLB_Utils.GetTime();
		if (m_bLetGo)
		{
			m_bLetGo = false;
			m_fLetGo_ms = time;
		}

		if (time == m_fLetGo_ms)
		{
			m_sWait = m_sLetGo;
			return false;
		}

		if (!CheckFire(blind))
			return false;

		vector muzzle[4];
		if (!m_Controller.GetWeaponManagerComponent().GetCurrentMuzzleTransform(muzzle))
			return false;

		CollectNear(muzzle[3], muzzle[2], time);
		m_fWorstTurn = Math.Min(180, GetAngle(muzzle[2], m_Brain.GetBody().m_vAim - muzzle[3]) + TURN_SPARE);
		return true;
	}

	protected ref array<ChimeraCharacter> m_aNear = {};		//!< Who could get into the line before the next look
	protected ref array<float> m_aWallEnds = {};			//!< So long a wall in front of that one counts [ms]
	protected float m_fNear_ms = -100000;
	protected float m_fWorstTurn = 180;		//!< Further off the aim the barrel was not checked for anything [deg]
	protected bool m_bLetGo;
	protected float m_fLetGo_ms = -1;
	protected string m_sLetGo;
	float m_fGuard_ms = -100000;			//!< Last look in a frame, for the log
	static int s_iGuardLooks;				//!< For tests: does the game ask at all, and how often did he let go
	static int s_iGuardStops;
	protected static const float NEAR_MS = 250;
	protected static const float TURN_SPARE = 12;
	protected static const float GUARD_AHEAD_S = 0.08;
	protected static const float WALL_MS = 120;

	//------------------------------------------------------------------------------------------------
	protected static float GetAngle(vector a, vector b)
	{
		if (a.LengthSq() < 0.0001 || b.LengthSq() < 0.0001)
			return 180;

		return Math.Acos(Math.Clamp(vector.Dot(a.Normalized(), b.Normalized()), -1, 1)) * Math.RAD2DEG;
	}

	//------------------------------------------------------------------------------------------------
	protected void CollectNear(vector from, vector direction, float time)
	{
		// The barrel has not moved since the last call in this tick
		if (time == m_fNear_ms)
			return;

		m_fNear_ms = time;
		UpdateFriends(time);
		m_aNear.Clear();
		m_aWallEnds.Clear();
		foreach (ChimeraCharacter friend : m_aFriends)
		{
			if (!friend)
				continue;

			vector offset = friend.GetOrigin() - from;
			float along = vector.Dot(offset, direction);
			if (offset.Length() > 4 && (along < 0 || (offset - direction * along).Length() > 3 + 0.08 * along))
				continue;

			m_aNear.Insert(friend);
			m_aWallEnds.Insert(0);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! In every frame in which the trigger is pulled: only those near the line, hardly ever a trace.
	//! \return false when he has to let go right now
	bool MayKeepFiring()
	{
		if (!m_Brain || !m_Self || m_Controller.IsPlayerControlled() || m_Brain.IsMounted() || m_Brain.IsThrowing())
			return true;

		vector muzzle[4];
		if (!m_Controller.GetWeaponManagerComponent() || !m_Controller.GetWeaponManagerComponent().GetCurrentMuzzleTransform(muzzle))
			return true;

		float time = SLB_Utils.GetTime();
		s_iGuardLooks++;
		m_fGuard_ms = time;
		SLB_Body body = m_Brain.GetBody();

		// Asleep the base game aims and fires, nobody knows at what
		float distance = 0;
		if (!m_Brain.IsAsleep())
		{
			// His last look said no, and the rest of the burst belongs to that as well
			if (!body.m_bFire || !body.m_bAim)
			{
				s_iGuardStops++;
				return false;
			}

			vector aim = body.m_vAim - muzzle[3];
			distance = aim.Length();
			if (distance > 0.5 && GetAngle(muzzle[2], aim) > m_fWorstTurn)
				return LetGo("the barrel has left the target");
		}

		if (time - m_fNear_ms > NEAR_MS)
			CollectNear(muzzle[3], muzzle[2], time);

		foreach (int i, ChimeraCharacter friend : m_aNear)
		{
			if (!friend || !friend.GetCharacterController() || friend.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD || time < m_aWallEnds[i])
				continue;

			m_bWallBetween = false;
			if (IsInLine(friend, muzzle[3], muzzle[2], distance, 0, GUARD_AHEAD_S))
			{
				m_fFriend_ms = time;
				return LetGo("friend stepped in the way");
			}

			// A wall does not go away from one frame to the next
			if (m_bWallBetween)
				m_aWallEnds[i] = time + WALL_MS;
		}

		return true;
	}

	protected bool m_bWallBetween;		//!< Somebody was in the line, but behind a wall

	//------------------------------------------------------------------------------------------------
	protected bool LetGo(string why)
	{
		m_bLetGo = true;
		m_sLetGo = why;
		s_iGuardStops++;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool CheckFire(bool blind)
	{
		SLB_Body body = m_Brain.GetBody();
		m_sWait = "";
		if (!m_Controller.IsWeaponRaised())
			m_sWait = "weapon is down";
		else if (m_Controller.IsReloading())
			m_sWait = "reloading";
		else if (GetAmmo() == 0)
			m_sWait = "empty";

		if (m_sWait != "")
			return false;

		vector muzzle[4];
		if (!m_Controller.GetWeaponManagerComponent().GetCurrentMuzzleTransform(muzzle))
			return false;

		// Before anything can end the look: with a gap in it nobody knows how fast the barrel turns
		NoteBarrel(muzzle[2]);
		vector aim = body.m_vAim - muzzle[3];
		float distance = aim.Length();
		if (distance < 0.5)
			return !IsFriendInLine(muzzle[3], muzzle[2], distance);

		float miss = Math.Sqrt(Math.Max(0, 1 - Math.Pow(Math.Clamp(vector.Dot(muzzle[2], aim.Normalized()), 0, 1), 2)));
		float tolerance = Math.Max(0.35, 0.03 * distance);

		// Close by nobody waits for a perfect picture, the first rounds go out while the barrel comes up
		SLB_Contact near = m_Brain.GetMain();
		if (near && near.m_bVisible && distance < 12)
			tolerance = 0.75;

		if (blind)
			tolerance = Math.Max(0.8, 0.2 * distance);

		if (miss * distance > tolerance || vector.Dot(muzzle[2], aim) < 0)
		{
			m_sWait = "aim is off";
			if (m_Brain.m_bDebug || SLB_Debug.s_bOn)
				m_sWait = string.Format("aim is %1 m off, barrel up %2, wall %3", miss * distance, muzzle[2][1], m_Controller.GetObstructionAlpha());

			return false;
		}

		// Blind fire is for where they are, not for the floor or the rail in front of him
		if (blind)
		{
			float reach = Math.Min(BLIND_CLEAR, 0.75 * distance);
			if (!SLB_Utils.IsLineClear(muzzle[3], muzzle[3] + muzzle[2] * reach, m_Self))
			{
				m_sWait = "blind it would only hit something right in front of him";
				return false;
			}

			float clear = SLB_Utils.GetClearDistance(muzzle[3], muzzle[2], distance + 2, m_Self);
			m_fBlindMiss = vector.Distance(muzzle[3] + muzzle[2] * clear, body.m_vAim);
		}

		// Nothing else helped, so he fires anyway
		if (SLB_Utils.GetTime() < m_fForce_ms)
			return !IsFriendInLine(muzzle[3], muzzle[2], distance);

		// Not into the edge right in front of the barrel
		float check = Math.Min(WALL_CHECK, 0.8 * distance);
		SLB_Contact seen = m_Brain.GetMain();

		// He sees him, so a railing further on is no wall
		if (seen && seen.m_bVisible)
			check = Math.Min(check, 0.7);

		if (!SLB_Utils.IsLineClear(muzzle[3], muzzle[3] + muzzle[2] * check, m_Self))
		{
			m_sWait = "something in front of the barrel";
			return false;
		}

		if (!IsFriendInLine(muzzle[3], muzzle[2], distance))
			return true;

		m_sWait = "friend in the way";
		m_fFriend_ms = SLB_Utils.GetTime();
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Everybody on his side, not only his own group
	protected void UpdateFriends(float time)
	{
		if (time < m_fNextFriends_ms)
			return;

		m_fNextFriends_ms = time + FRIENDS_INTERVAL_MS;
		// Whoever is knocked out is no active agent any more, but he still lies there
		for (int i = m_aFriends.Count() - 1; i >= 0; i--)
		{
			ChimeraCharacter known = m_aFriends[i];
			if (!known || !known.GetCharacterController() || known.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD || vector.Distance(known.GetOrigin(), m_Self.GetOrigin()) > FRIEND_DISTANCE)
				m_aFriends.Remove(i);
		}

		SCR_ChimeraAIAgent me = SCR_ChimeraAIAgent.Cast(m_Utility.GetAIAgent());
		if (!me)
			return;

		if (m_Brain.GetSquad())
		{
			foreach (SLB_Brain mate : m_Brain.GetSquad().GetSoldiers())
			{
				if (mate)
					AddFriend(ChimeraCharacter.Cast(mate.GetEntity()), me);
			}
		}

		UpdatePeople(time);
		foreach (ChimeraCharacter person : s_aPeople)
			AddFriend(person, me);
	}

	//------------------------------------------------------------------------------------------------
	//! The cheap questions first
	protected void AddFriend(ChimeraCharacter friend, notnull SCR_ChimeraAIAgent me)
	{
		if (!friend || friend == m_Self || vector.Distance(friend.GetOrigin(), m_Self.GetOrigin()) > FRIEND_DISTANCE || m_aFriends.Contains(friend) || me.IsEnemy(friend))
			return;

		m_aFriends.Insert(friend);
	}

	protected static ref array<ChimeraCharacter> s_aPeople = {};	//!< Everybody in the world, collected once for all men
	protected static float s_fPeople_ms = -100000;
	protected static const float PEOPLE_MS = 250;

	//------------------------------------------------------------------------------------------------
	static void UpdatePeople(float time)
	{
		// The clock starts again with every game
		if (time >= s_fPeople_ms && time - s_fPeople_ms < PEOPLE_MS)
			return;

		if (time < s_fPeople_ms || s_mTracks.Count() > TRACKS_MAX)
			s_mTracks.Clear();

		s_fPeople_ms = time;

		// Whoever is knocked out may be no agent any more, but he still lies there
		array<ChimeraCharacter> wounded = {};
		foreach (ChimeraCharacter before : s_aPeople)
		{
			if (before && before.GetCharacterController() && before.GetCharacterController().GetLifeState() == ECharacterLifeState.INCAPACITATED)
				wounded.Insert(before);
		}

		s_aPeople.Clear();
		array<AIAgent> agents = {};
		GetGame().GetAIWorld().GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (!agent)
				continue;

			ChimeraCharacter soldier = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (soldier)
				s_aPeople.Insert(soldier);
		}

		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int player : players)
		{
			ChimeraCharacter man = ChimeraCharacter.Cast(GetGame().GetPlayerManager().GetPlayerControlledEntity(player));
			if (man)
				s_aPeople.Insert(man);
		}

		foreach (ChimeraCharacter lies : wounded)
		{
			if (!s_aPeople.Contains(lies))
				s_aPeople.Insert(lies);
		}

		foreach (ChimeraCharacter person : s_aPeople)
			GetFriendSpeed(person);
	}

	//------------------------------------------------------------------------------------------------
	//! From the feet to the top of the head, where he is and where he will be in a moment
	protected bool IsFriendInLine(vector from, vector direction, float distance)
	{
		// At somebody he does not see he only fires with room to spare
		float spare = 0;
		SLB_Contact target = m_Brain.GetMain();
		if (!target || !target.m_bVisible)
			spare = SPARE_UNSEEN;

		// A long burst climbs and wanders until somebody looks again
		if (IsMachineGun())
			spare += SPARE_BURST;

		if (IsAnyFriendInLine(from, direction, distance, spare))
			return true;

		// Where the barrel will point a moment later, while he turns
		float turn = vector.Dot(direction, m_vBarrelAhead);
		if (turn > 0.99999)
			return false;

		if (IsAnyFriendInLine(from, m_vBarrelAhead, distance, spare))
			return true;

		// And what it sweeps over on the way there
		return turn < 0.99 && IsAnyFriendInLine(from, (direction + m_vBarrelAhead).Normalized(), distance, spare);
	}

	protected vector m_vBarrelAhead;	//!< Where it will point in a moment

	//------------------------------------------------------------------------------------------------
	//! On every look along the barrel, also when he does not fire
	protected void NoteBarrel(vector direction)
	{
		float now = SLB_Utils.GetTime();
		float passed = now - m_fBarrel_ms;

		// Asked twice in the same tick
		if (passed <= 5)
			return;

		m_vBarrelAhead = direction;
		if (passed < 400)
			m_vBarrelAhead = (direction + (direction - m_vBarrel) * Math.Min(TURN_AHEAD_MS / passed, 2)).Normalized();

		m_vBarrel = direction;
		m_fBarrel_ms = now;
	}

	protected static const float TURN_AHEAD_MS = 150;
	protected static const float SPARE_UNSEEN = 0.3;
	protected static const float SPARE_BURST = 0.35;
	protected static const float CLOSE_FRIEND = 1.3;
	protected static const float MUZZLE_ROOM = 0.6;
	protected static const float CLOSE_FRIEND_DOT = 0.77;	//!< 40 degrees to each side
	protected vector m_vBarrel;
	protected float m_fBarrel_ms;

	//------------------------------------------------------------------------------------------------
	//! From where he was a moment ago, in the world and not relative to himself. Everybody in the world is looked at
	//! all the time, so it is known before the first shot.
	protected static vector GetFriendSpeed(notnull ChimeraCharacter friend)
	{
		SLB_FriendTrack track = s_mTracks.Get(friend);
		float time = SLB_Utils.GetTime();
		if (!track)
		{
			track = new SLB_FriendTrack();
			track.m_vPosition = friend.GetOrigin();
			track.m_fTime_ms = time;
			s_mTracks.Insert(friend, track);
			return vector.Zero;
		}

		float passed = time - track.m_fTime_ms;
		if (passed > 90)
		{
			track.m_vSpeed = (friend.GetOrigin() - track.m_vPosition) * (1000 / passed);
			if (passed > 1500 || track.m_vSpeed.Length() > 9)
				track.m_vSpeed = vector.Zero;

			track.m_vPosition = friend.GetOrigin();
			track.m_fTime_ms = time;
		}

		return track.m_vSpeed;
	}

	protected static ref map<IEntity, ref SLB_FriendTrack> s_mTracks = new map<IEntity, ref SLB_FriendTrack>();
	protected static const int TRACKS_MAX = 400;

	//------------------------------------------------------------------------------------------------
	//! Players and men of other groups get no word from the thrower's group, so there has to be more room for them
	bool IsOutsiderNear(vector target)
	{
		UpdateFriends(SLB_Utils.GetTime());
		foreach (ChimeraCharacter friend : m_aFriends)
		{
			if (!friend || vector.Distance(friend.GetOrigin(), target) > OUTSIDER_DISTANCE)
				continue;

			if (!friend.GetCharacterController() || friend.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
				continue;

			if (m_Brain.GetSquad() && m_Brain.GetSquad().HasMan(friend))
				continue;

			// A wall in between takes the splinters
			if (SLB_Utils.IsLineClear(friend.GetOrigin() + "0 1 0", target + "0 0.3 0", friend) || SLB_Utils.IsLineClear(friend.GetOrigin() + "0 0.4 0", target + "0 0.3 0", friend))
				return true;
		}

		return false;
	}

	protected static const float OUTSIDER_DISTANCE = 8;

	//------------------------------------------------------------------------------------------------
	//! For choosing where to look: is a friend standing there?
	protected float m_fBehind_ms = -100000;
	float m_fFriend_ms = -100000;	//!< Last shot he did not take because of a friend

	bool IsFriendNear(vector eye, vector direction)
	{
		UpdateFriends(SLB_Utils.GetTime());
		foreach (ChimeraCharacter friend : m_aFriends)
		{
			if (!friend)
				continue;

			// Somebody on the floor above or below is not in the way
			vector offset = friend.GetOrigin() - eye;
			if (Math.AbsFloat(offset[1] + 1.3) > 2)
				continue;

			offset[1] = 0;
			if (offset.Length() < 10 && vector.Dot(offset.Normalized(), direction) > 0.94)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsAnyFriendInLine(vector from, vector direction, float distance, float spare)
	{
		UpdateFriends(SLB_Utils.GetTime());
		m_Brain.m_fFireChecked_ms = SLB_Utils.GetTime();
		foreach (ChimeraCharacter friend : m_aFriends)
		{
			// The wounded on the floor count as well
			if (!friend || !friend.GetCharacterController() || friend.GetCharacterController().GetLifeState() == ECharacterLifeState.DEAD)
				continue;

			if (IsInLine(friend, from, direction, distance, spare, FRIEND_AHEAD_S))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! One of them: from his feet to the top of his head, and his hands with the weapon in front of him
	//! \param ahead_s all the way he goes in that time counts, not only its end
	protected bool IsInLine(notnull ChimeraCharacter friend, vector from, vector direction, float distance, float spare, float ahead_s)
	{
		// Nowhere near the line, without looking any closer
		vector feet = friend.GetOrigin();
		vector rough = feet - from;
		float along = vector.Dot(rough, direction);
		float far = rough.Length();
		if (far > 6 && (along < 0 || (rough - direction * along).Length() > 5))
			return false;

		vector body = friend.EyePosition() + "0 0.15 0" - feet;

		// Within arm's length one step puts him in front of the barrel
		vector beside = rough;
		beside[1] = 0;
		vector level = direction;
		level[1] = 0;

		// Held out at arm's length the weapon swings about: nobody may stand right beside its muzzle
		if (m_Brain.GetBody().m_ePose != SLB_EArmPose.NONE && beside.Length() < MUZZLE_ROOM && Math.AbsFloat(from[1] - feet[1] - 1) < 1.3)
			return true;

		if (beside.Length() < CLOSE_FRIEND && level.Length() > 0.2 && Math.AbsFloat(from[1] - feet[1] - 1) < 1.3 && vector.Dot(beside.Normalized(), level.Normalized()) > CLOSE_FRIEND_DOT)
			return true;

		// Lying down his arms and legs reach further than his middle
		float lying = 0;
		bool upright = friend.GetCharacterController().GetLifeState() == ECharacterLifeState.ALIVE;
		if (!upright)
			lying = 0.35;

		// A guess far away: his rounds land all around it
		float widest = FRIEND_WIDTH_FAR;
		if (spare > 0)
			widest = FRIEND_WIDTH_GUESS;

		vector step = GetFriendSpeed(friend) * ahead_s;
		float ahead;
		for (int part = 0; part <= 4; part++)
		{
			vector offset = rough + body * (part * 0.25);
			float gap = GetGap(offset, step, direction, ahead);
			if (ahead < -BARREL_LENGTH || ahead > FRIEND_DISTANCE)
				continue;

			// Right beside the barrel he stands in it with one step
			float width = FRIEND_WIDTH_BESIDE;
			if (ahead > 0)
				width = Math.Min(widest, FRIEND_WIDTH_NEAR + 0.035 * ahead) + spare * Math.Min(1, ahead);

			if (gap > width + lying)
				continue;

			// Behind the target a wall may stop it, a miss does not stop by itself. The look goes to him and not
			// along the barrel: that line often ends in the ground or a sill just beside him, and the next round does not.
			float start = distance + 0.6;
			if (ahead > start + 1 && IsProtected(friend, from + direction * start, from + offset, lying))
			{
				m_bWallBetween = true;
				continue;
			}

			return true;
		}

		// Shoulder to shoulder it is the arms of the other one which get into the line
		if (far > 4 || !upright || !friend.GetCharacterController().IsWeaponRaised())
			return false;

		vector hands = rough + body * 0.8 + friend.VectorToParent(vector.Forward) * HANDS_REACH;
		return GetGap(hands, step, direction, ahead) < HANDS_WIDTH && ahead > -BARREL_LENGTH;
	}

	//------------------------------------------------------------------------------------------------
	//! \param lying more than 0: he lies on the ground, a line to his very middle would end in the grass
	protected static bool IsProtected(notnull ChimeraCharacter friend, vector from, vector place, float lying)
	{
		if (lying > 0)
			place = place + "0 0.25 0";

		vector way = place - from;
		float length = way.Length();
		if (length < 1)
			return false;

		return !SLB_Utils.IsLineClear(from, from + way * ((length - 0.4) / length), friend);
	}

	protected static const float HANDS_REACH = 0.5;
	protected static const float HANDS_WIDTH = 0.25;

	//------------------------------------------------------------------------------------------------
	//! How near something which moves by this step comes to the line
	//! \param[out] ahead how far down the line that is
	protected static float GetGap(vector offset, vector step, vector direction, out float ahead)
	{
		ahead = vector.Dot(offset, direction);
		vector side = offset - direction * ahead;
		float forward = vector.Dot(step, direction);
		vector across = step - direction * forward;
		float square = across.LengthSq();
		if (square < 0.0004)
			return side.Length();

		float part = Math.Clamp(-vector.Dot(side, across) / square, 0, 1);

		// By then he is behind the muzzle, so where he is now counts
		if (ahead + forward * part < -BARREL_LENGTH)
			return side.Length();

		ahead += forward * part;
		return (side + across * part).Length();
	}

	//------------------------------------------------------------------------------------------------
	//! Blind fire goes on beside a friend instead of through him
	protected vector ShiftFromFriends(vector aim)
	{
		vector muzzle[4];
		if (!m_Controller.GetWeaponManagerComponent().GetCurrentMuzzleTransform(muzzle))
			return aim;

		// The same room as before the shot, or he takes a direction in which he does not fire then
		float spare = SPARE_UNSEEN;
		if (IsMachineGun())
			spare += SPARE_BURST;

		vector offset = aim - muzzle[3];
		float distance = offset.Length();
		if (!IsAnyFriendInLine(muzzle[3], offset.Normalized(), distance, spare))
			return aim;

		for (int i = 1; i <= 3; i++)
		{
			for (int side = -1; side <= 1; side += 2)
			{
				vector turned = SLB_Utils.RotateY(offset, side * i * SHIFT_ANGLE);
				if (!IsAnyFriendInLine(muzzle[3], turned.Normalized(), distance, spare))
					return muzzle[3] + turned;
			}
		}

		return aim;
	}
}

class SLB_FriendTrack : Managed
{
	vector m_vPosition;
	vector m_vSpeed;
	float m_fTime_ms;
}

//! Tests: who hits his own people, and what he was doing
modded class SCR_CharacterDamageManagerComponent
{
	protected static int s_iSLB_FriendlyHits;

	//------------------------------------------------------------------------------------------------
	protected override void OnDamage(notnull BaseDamageContext damageContext)
	{
		super.OnDamage(damageContext);
		if (!damageContext.instigator || damageContext.damageType != EDamageType.KINETIC)
			return;

		IEntity shooter = damageContext.instigator.GetInstigatorEntity();
		IEntity victim = GetOwner();
		if (!shooter || shooter == victim)
			return;

		AIControlComponent control = AIControlComponent.Cast(shooter.FindComponent(AIControlComponent));
		if (!control || !control.GetAIAgent())
			return;

		SCR_ChimeraAIAgent agent = SCR_ChimeraAIAgent.Cast(control.GetAIAgent());
		SCR_AIUtilityComponent utility = SCR_AIUtilityComponent.Cast(control.GetAIAgent().FindComponent(SCR_AIUtilityComponent));
		if (!agent || agent.IsEnemy(victim) || !utility || !utility.m_SLB_Brain)
			return;

		s_iSLB_FriendlyHits++;
		SLB_Debug.s_iFriendlyHits++;
		vector muzzle[4];
		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(shooter.FindComponent(SCR_CharacterControllerComponent));
		if (controller && controller.GetWeaponManagerComponent() && controller.GetWeaponManagerComponent().GetCurrentMuzzleTransform(muzzle))
			SLB_Debug.Say(string.Format("[SLB FRIENDLY] bullet flew %1, barrel points %2, muzzle at %3, state of the victim %4, trigger %5, waits '%6'", damageContext.impactVelocity, muzzle[2], muzzle[3], ChimeraCharacter.Cast(victim).GetCharacterController().GetLifeState(), utility.m_SLB_Body.m_bFire, utility.m_SLB_Brain.GetGun().m_sWait));

		SLB_Debug.Say(string.Format("[SLB FRIENDLY] last look in a frame %1 ms ago, all looks %2, let go %3 times", SLB_Utils.GetTime() - utility.m_SLB_Brain.GetGun().m_fGuard_ms, SLB_Gun.s_iGuardLooks, SLB_Gun.s_iGuardStops));
		SLB_Debug.Say(string.Format("[SLB FRIENDLY] hit %1: from %2 m, damage %3, group %4 %5 at %6, victim at %7, last checked %8 ms ago: %9", s_iSLB_FriendlyHits, vector.Distance(shooter.GetOrigin(), victim.GetOrigin()), damageContext.damageValue, agent.GetParentGroup(), utility.m_SLB_Brain.GetName(), shooter.GetOrigin(), victim.GetOrigin(), SLB_Utils.GetTime() - utility.m_SLB_Brain.m_fFireChecked_ms, utility.m_SLB_Brain.GetReport()));
	}
}
