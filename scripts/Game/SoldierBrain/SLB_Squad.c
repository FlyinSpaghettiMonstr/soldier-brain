//! What the men of one group do for each other: call out enemies, cover whoever moves, and keep out of each other's cover
class SLB_Squad : Managed
{
	protected ref array<SLB_Brain> m_aMembers = {};
	protected float m_fNextShare_ms;
	protected ref array<ref SLB_Contact> m_aContacts = {};
	protected ref array<SLB_PostSet> m_aBuildings = {};
	protected float m_fNextBuildings_ms;
	protected ref SLB_HouseList m_Houses = new SLB_HouseList();
	protected ref SLB_CloseCombat m_CloseCombat;

	//------------------------------------------------------------------------------------------------
	SLB_CloseCombat GetCloseCombat()
	{
		return m_CloseCombat;
	}

	protected float m_fNextGrenade_ms;
	protected vector m_vDanger;
	protected float m_fDangerEnd_ms;
	protected float m_fNextTeam_ms;
	bool m_bDebug;
	bool m_bStock;
	SLB_EDoctrine m_eDoctrine = SLB_EDoctrine.NATO;
	SLB_EExperience m_eExperience = SLB_EExperience.REGULAR;
	protected ref SLB_Attack m_Attack;
	protected SCR_AIGroup m_Group;
	protected bool m_bAsleep;			//!< Nothing is happening: the base game walks them along their waypoints
	protected bool m_bMaySleep;
	protected float m_fBusy_ms;

	protected static const float SLEEP_AFTER_MS = 30000;
	protected static const float QUIET_CONTACT_S = 75;
	protected static const float WAKE_HEARD = 120;		//!< Shots nearer than that concern them, even when meant for others [m]

	// Garrison
	protected bool m_bGarrison;
	protected bool m_bStartInside;
	protected vector m_vHome;
	protected ref array<vector> m_aStartPlaces = {};
	protected ref array<SLB_Brain> m_aStarted = {};

	protected static const float BUILDINGS_MS = 4000;
	protected static const float BUILDINGS_RADIUS = 50;
	protected static const float GARRISON_RADIUS = 25;
	protected static const float CONTACT_MAX_S = 120;
	protected static const float ENEMY_HOUSE_AGE_S = 60;
	protected static const float ENEMY_HOUSE_SIZE = 8;
	protected static const float GRENADE_INTERVAL_MS = 9000;
	protected static const float DANGER_TIME_MS = 15000;
	protected static const float START_SPREAD = 12;
	protected static const float START_SPACING = 2;
	protected static const float START_WINDOW_BONUS = 3;
	protected static const float START_FLOOR_PENALTY = 4;
	protected static const float PLAYER_DISTANCE = 60;

	protected static const float SHARE_MS = 700;
	protected static const float VOICE_DISTANCE = 70;
	protected static const float SHARE_AGE_S = 3;
	protected static const float COVER_DISTANCE = 60;
	protected static const float CROWDED = 1.7;
	protected static const float CLOSE = 3.5;

	//------------------------------------------------------------------------------------------------
	void Join(notnull SLB_Brain brain)
	{
		if (!m_aMembers.Contains(brain))
			m_aMembers.Insert(brain);
	}

	//------------------------------------------------------------------------------------------------
	void Leave(SLB_Brain brain)
	{
		m_aMembers.RemoveItem(brain);
	}

	//------------------------------------------------------------------------------------------------
	array<SLB_Brain> GetSoldiers() { return m_aMembers; }
	protected ref array<ref SLB_GrenadeWatch> m_aLiveGrenades = {};

	//------------------------------------------------------------------------------------------------
	void AddGrenade(notnull SLB_GrenadeWatch watch)
	{
		for (int i = m_aLiveGrenades.Count() - 1; i >= 0; i--)
		{
			if (!m_aLiveGrenades[i] || m_aLiveGrenades[i].IsOver())
				m_aLiveGrenades.Remove(i);
		}

		m_aLiveGrenades.Insert(watch);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when one of the own grenades goes off near this place in a moment
	bool IsGrenadeLiveAt(vector position)
	{
		foreach (SLB_GrenadeWatch watch : m_aLiveGrenades)
		{
			if (watch && watch.IsLive() && watch.Reaches(position))
				return true;
		}

		return false;
	}

	protected vector m_vBang;
	protected float m_fBang_ms = -100000;

	//------------------------------------------------------------------------------------------------
	void OnBang(vector position)
	{
		m_vBang = position;
		m_fBang_ms = SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	bool HadBangNear(vector position, float radius, float seconds)
	{
		return SLB_Utils.GetTime() - m_fBang_ms < seconds * 1000 && vector.Distance(m_vBang, position) < radius;
	}

	//------------------------------------------------------------------------------------------------
	//! Own grenades which have not gone off yet, in the hand of a thrower or out of it
	int CountGrenades(vector position, float radius, SLB_Brain notFrom = null)
	{
		int count;
		foreach (SLB_GrenadeWatch watch : m_aLiveGrenades)
		{
			if (watch && (watch.IsLive() || watch.IsPending()) && watch.GetThrower() != notFrom && vector.Distance(watch.GetDangerPosition(), position) < radius)
				count++;
		}

		return count;
	}

	array<ref SLB_Contact> GetContacts() { return m_aContacts; }
	bool IsStationary() { return m_bGarrison; }
	bool IsStartingInside() { return m_bStartInside; }

	//------------------------------------------------------------------------------------------------
	void Log(string text)
	{
		if (m_bDebug)
			Print("[SLB SQUAD] " + text);
	}

	//------------------------------------------------------------------------------------------------
	void SetGroup(SCR_AIGroup group)
	{
		m_Group = group;
	}

	bool IsAsleep() { return m_bAsleep; }

	//------------------------------------------------------------------------------------------------
	// Orders of the high command

	protected bool m_bHold;
	protected ref SLB_FallBack m_FallBack;
	protected vector m_vReport;
	protected float m_fReport_ms = -1000000;
	protected static const float REPORT_S = 300;

	//! They keep the enemy busy where they are, somebody else attacks
	void SetHold(bool hold) { m_bHold = hold; }
	bool IsHolding() { return m_bHold; }
	SLB_FallBack GetFallBack() { return m_FallBack; }

	//------------------------------------------------------------------------------------------------
	void StartFallBack(vector destination)
	{
		if (m_FallBack)
		{
			m_FallBack.SetDestination(destination);
			return;
		}

		m_FallBack = new SLB_FallBack(this, destination);
		if (m_Attack)
			m_Attack.Stop("falls back");

		foreach (SLB_Brain member : m_aMembers)
		{
			if (member.GetTask() != SLB_ETaskType.NONE)
				member.EndTask();
		}
	}

	//------------------------------------------------------------------------------------------------
	void StopFallBack()
	{
		if (!m_FallBack)
			return;

		m_FallBack = null;
		foreach (SLB_Brain member : m_aMembers)
			member.EndWithdraw();
	}

	//------------------------------------------------------------------------------------------------
	//! Out of the house and along the waypoints
	void SetMobile()
	{
		m_bMaySleep = true;
		if (!m_bGarrison)
			return;

		m_bGarrison = false;
		m_aBuildings.Clear();
		foreach (SLB_Brain member : m_aMembers)
			member.m_vStartStair = vector.Zero;

		foreach (SLB_Contact contact : m_aContacts)
		{
			if (contact.WasSeenWithin(10))
				return;
		}

		GoToSleep("has orders to leave");
	}

	//------------------------------------------------------------------------------------------------
	//! They hold the buildings at this place from now on, or the cover there when it has none
	void SetDefend(vector home)
	{
		if (m_bGarrison)
			return;

		if (m_Attack)
			m_Attack.Stop("defends");

		SetGarrison(home, false);
		if (!m_bAsleep)
			return;

		m_bAsleep = false;
		m_fBusy_ms = SLB_Utils.GetTime();
		Log("mans the positions");
		foreach (SLB_Brain member : m_aMembers)
			member.OnWake();
	}

	//------------------------------------------------------------------------------------------------
	//! The squad leader heard on the radio where the enemy is, roughly
	void OnRadio(vector position)
	{
		m_vReport = position;
		m_fReport_ms = SLB_Utils.GetTime();
	}

	protected static const float JOIN_DISTANCE = 200;
	protected static const float JOIN_AGE_S = 15;

	//------------------------------------------------------------------------------------------------
	//! Friends near them are in a fight: they go by what those have told on the radio
	bool JoinFight(notnull SLB_Squad friends)
	{
		if (!m_bAsleep || m_bGarrison || m_aMembers.IsEmpty() || friends.IsAsleep())
			return false;

		bool told;
		foreach (SLB_Contact contact : friends.GetContacts())
		{
			if (!contact.m_Enemy || contact.GetSeenAge() > JOIN_AGE_S)
				continue;

			foreach (SLB_Brain member : m_aMembers)
			{
				if (!member || member.IsMounted() || vector.Distance(contact.m_vPosition, member.GetPosition()) > JOIN_DISTANCE)
					continue;

				member.GetKnowledge().OnTold(contact);
				told = true;
			}
		}

		if (!told)
			return false;

		m_bAsleep = false;
		m_fBusy_ms = SLB_Utils.GetTime();
		Log("CONTACT: joins the fight of friends near them, the new brain takes over");
		foreach (SLB_Brain waking : m_aMembers)
			waking.OnWake();

		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool GetReport(out vector position)
	{
		position = m_vReport;
		return SLB_Utils.GetTime() - m_fReport_ms < REPORT_S * 1000;
	}

	//------------------------------------------------------------------------------------------------
	protected void GoToSleep(string reason)
	{
		if (m_Attack)
			m_Attack.Stop("quiet");

		m_bAsleep = true;
		m_aContacts.Clear();
		Log(reason + ", back to the waypoint");
		foreach (SLB_Brain member : m_aMembers)
			member.OnSleep();

		if (m_Group && m_Group.GetGroupUtilityComponent())
			m_Group.GetGroupUtilityComponent().SLB_RepeatOrders();
	}

	//------------------------------------------------------------------------------------------------
	void StartAsleep()
	{
		m_bAsleep = true;
		m_bMaySleep = true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true while his fire lets others move
	bool IsCovering(notnull SLB_Brain soldier)
	{
		return m_Attack && m_Attack.Covers(soldier);
	}

	SLB_Attack GetAttack() { return m_Attack; }
	bool IsAttacking() { return m_Attack && m_Attack.IsActive(); }

	//------------------------------------------------------------------------------------------------
	//! A dead friend whom nobody has reported yet: something is wrong here
	protected void LookForBodies(notnull SLB_Brain finder, float time)
	{
		if (time < m_fNextBody_ms || !m_Group)
			return;

		m_fNextBody_ms = time + BODY_MS;
		m_Finder = finder;
		GetGame().GetWorld().QueryEntitiesBySphere(finder.GetPosition(), BODY_REACH, OnBody, null, EQueryEntitiesFlags.DYNAMIC);
		m_Finder = null;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnBody(IEntity entity)
	{
		SCR_ChimeraCharacter body = SCR_ChimeraCharacter.Cast(entity);
		if (!body || SLB_Utils.IsAlive(body) || body.IsInVehicle() || m_aBodies.Contains(body))
			return true;

		if (!m_Group.GetFaction() || body.GetFaction() != m_Group.GetFaction())
			return true;

		vector eye = m_Finder.GetPosition() + "0 1.5 0";
		vector facing = m_Finder.GetEntity().VectorToParent(vector.Forward);
		if (vector.Dot(facing, SLB_Utils.DirectionXZ(eye, body.GetOrigin())) < 0.3 || !SLB_Utils.IsLineClear(eye, body.GetOrigin() + "0 0.5 0", m_Finder.GetEntity()))
			return true;

		m_aBodies.Insert(body);
		Log(string.Format("%1 finds a dead friend at %2", m_Finder.GetName(), body.GetOrigin()));
		OnRadio(body.GetOrigin());
		GetGame().GetCallqueue().CallLater(ReportBody, BODY_REPORT_MS, false, m_Finder.GetEntity(), body.GetOrigin());
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! It takes a moment until the headquarters knows. Nobody does when the finder dies before that.
	protected void ReportBody(IEntity finder, vector position)
	{
		if (!finder || !SLB_Utils.IsAlive(finder) || !m_Group || !m_Group.GetFaction())
			return;

		SLB_Commander commander = SLB_Commander.GetCommander(m_Group.GetFaction().GetFactionKey());
		if (commander)
			commander.ReportSuspicion(position);
	}

	protected ref array<IEntity> m_aBodies = {};
	protected SLB_Brain m_Finder;
	protected float m_fNextBody_ms;
	protected static const float BODY_MS = 2000;
	protected static const float BODY_REACH = 25;
	protected static const float BODY_REPORT_MS = 8000;

	protected ref SLB_Supply m_Supply;
	array<SLB_PostSet> GetBuildings() { return m_aBuildings; }

	//------------------------------------------------------------------------------------------------
	SLB_Supply GetSupply()
	{
		if (!m_Supply)
			m_Supply = new SLB_Supply(this);

		return m_Supply;
	}

	//------------------------------------------------------------------------------------------------
	//! Before anything happens to them: nobody can tell afterwards what a dead man had in his hands
	protected void WatchWeapons(float time)
	{
		SLB_FallGuard.Update(time);
		if (time < m_fNextWeapons_ms)
			return;

		m_fNextWeapons_ms = time + 5000;
		foreach (SLB_Brain armed : m_aMembers)
		{
			if (!armed || !armed.GetGun())
				continue;

			armed.GetGun().GetWeapon();
			SLB_FallGuard.Watch(armed.GetGun().GetHeld());
		}
	}

	protected float m_fNextFriends_ms;
	protected float m_fNextWeapons_ms;
	protected static const float FRIENDS_MS = 2000;
	protected static const float FRIENDS_REACH = 120;

	//------------------------------------------------------------------------------------------------
	//! Another squad fights right beside them: nobody walks past that, with or without a commander
	protected bool JoinFriends(notnull SLB_Brain soldier, float time)
	{
		if (time < m_fNextFriends_ms || !m_Group)
			return false;

		m_fNextFriends_ms = time + FRIENDS_MS;
		array<SLB_Squad> asked = {};
		array<AIAgent> agents = {};
		GetGame().GetAIWorld().GetAIAgents(agents);
		foreach (AIAgent agent : agents)
		{
			if (!agent)
				continue;

			SCR_AIUtilityComponent utility = SCR_AIUtilityComponent.Cast(agent.FindComponent(SCR_AIUtilityComponent));
			if (!utility || !utility.m_SLB_Brain)
				continue;

			SLB_Squad squad = utility.m_SLB_Brain.GetSquad();
			if (!squad || squad == this || squad.IsAsleep() || asked.Contains(squad) || !squad.m_Group || squad.m_Group.GetFaction() != m_Group.GetFaction())
				continue;

			if (vector.Distance(utility.m_SLB_Brain.GetPosition(), soldier.GetPosition()) > FRIENDS_REACH)
				continue;

			asked.Insert(squad);
			if (JoinFight(squad))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Called by every man while the base game walks him
	void UpdateAsleep(notnull SLB_Brain soldier)
	{
		if (!m_bAsleep)
			return;

		float now = SLB_Utils.GetTime();
		WatchWeapons(now);
		LookForBodies(soldier, now);
		if (JoinFriends(soldier, now))
			return;

		string reason;
		if (soldier.GetKnowledge().IsShotAt(2))
			reason = "is shot at";

		foreach (SLB_Contact contact : soldier.GetKnowledge().m_aContacts)
		{
			if (contact.m_bVisible)
				reason = "sees an enemy";
			else if (reason == "" && contact.m_bNoticed && contact.GetAge() < 2)
				reason = "notices somebody";
			else if (reason == "" && contact.GetAge() < 2 && vector.Distance(contact.m_vPosition, soldier.GetPosition()) < WAKE_HEARD)
				reason = "hears an enemy near";
		}

		if (reason == "")
			return;

		m_bAsleep = false;
		m_fBusy_ms = SLB_Utils.GetTime();
		Log(string.Format("CONTACT: %1 %2 at %3, the new brain takes over", soldier.GetName(), reason, soldier.GetPosition()));
		foreach (SLB_Brain member : m_aMembers)
			member.OnWake();

		soldier.Call(ECommunicationType.REPORT_CONTACT);
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody left to fight: back to the waypoint
	protected bool TrySleep(float time)
	{
		if (!m_bMaySleep)
			return false;

		bool busy = m_CloseCombat && m_CloseCombat.GetPhase() != SLB_EBreachPhase.NONE;
		foreach (SLB_Contact contact : m_aContacts)
		{
			if (contact.GetAge() < QUIET_CONTACT_S)
				busy = true;
		}

		foreach (SLB_Brain member : m_aMembers)
		{
			if (member.GetTask() != SLB_ETaskType.NONE || member.IsThrowing() || member.IsReloading())
				busy = true;
		}

		if (busy)
			m_fBusy_ms = time;

		if (time - m_fBusy_ms < SLEEP_AFTER_MS)
			return false;

		GoToSleep("quiet again");
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! They hold the buildings around this place and never leave them on their own
	void SetGarrison(vector home, bool startInside)
	{
		m_bGarrison = true;
		m_bStartInside = startInside;
		m_vHome = home;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when this destination would take a garrison man out of his house
	bool IsForbidden(vector from, vector to)
	{
		// A step to the side is no way out
		if (!m_bGarrison || vector.Distance(from, to) < 1)
			return false;

		SLB_PostSet building = FindBuildingAt(from);
		if (!building)
			return false;

		if (!building.Contains(to))
			return true;

		// Up on the roof he may go wherever there is roof
		if (Math.AbsFloat(to[1] - from[1]) < 0.8 && !SLB_Utils.IsIndoors(from))
			return false;

		return !SLB_Utils.IsIndoors(to);
	}

	//------------------------------------------------------------------------------------------------
	SLB_PostSet FindBuildingAt(vector position)
	{
		foreach (SLB_PostSet building : m_aBuildings)
		{
			if (building && building.m_bReady && building.Contains(position))
				return building;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! They have this floor already and know that somebody is above it, but not where
	void BeginOnFloor(notnull SLB_PostSet building, float height)
	{
		if (!m_CloseCombat)
			m_CloseCombat = new SLB_CloseCombat(this);

		if (!m_aBuildings.Contains(building))
			m_aBuildings.Insert(building);

		m_CloseCombat.BeginOnFloor(building, height);
	}

	//------------------------------------------------------------------------------------------------
	AIPathfindingComponent FindPathfinding()
	{
		if (m_aMembers.IsEmpty() || !m_aMembers[0])
			return null;

		return m_aMembers[0].GetPathfinding();
	}

	//------------------------------------------------------------------------------------------------
	bool IsEnemyHouse(vector position)
	{
		SLB_PostSet building = FindBuildingAt(position);
		foreach (SLB_Contact contact : m_aContacts)
		{
			if (contact.GetAge() > ENEMY_HOUSE_AGE_S || (contact.WasSeenWithin(10) && !SLB_Utils.IsAlive(contact.m_Enemy)))
				continue;

			if ((vector.Distance(contact.m_vPosition, position) < ENEMY_HOUSE_SIZE || (building && building.Contains(contact.m_vPosition))) && contact.IsIndoors())
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void ForgetContact(notnull SLB_Contact contact)
	{
		foreach (SLB_Brain member : m_aMembers)
		{
			if (!member)
				continue;

			SLB_Contact own = member.GetKnowledge().Find(contact.m_Enemy);
			if (own && !own.m_bVisible)
				member.GetKnowledge().Forget(own);
		}

		m_aContacts.RemoveItem(contact);
	}

	//------------------------------------------------------------------------------------------------
	bool GetDanger(out vector position)
	{
		position = m_vDanger;
		return SLB_Utils.GetTime() < m_fDangerEnd_ms;
	}

	//------------------------------------------------------------------------------------------------
	bool HasMan(notnull IEntity man)
	{
		foreach (SLB_Brain member : m_aMembers)
		{
			if (member && member.GetEntity() == man)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Players and other groups of the same side
	bool IsOutsiderNear(vector target)
	{
		foreach (SLB_Brain member : m_aMembers)
		{
			if (member && member.IsFit())
				return member.GetGun().IsOutsiderNear(target);
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody stands outside right below a window: what misses it falls on him
	bool IsMateBelow(vector window, notnull SLB_Brain thrower)
	{
		foreach (SLB_Brain mate : m_aMembers)
		{
			if (!mate || mate == thrower || !mate.IsFit())
				continue;

			vector body = mate.GetPosition();
			if (window[1] - body[1] > 1.6 && vector.DistanceXZ(body, window) < 6 && !SLB_Utils.IsIndoors(body))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Did one of his mates get into the open right where it will come down?
	bool IsMateInBlast(vector target, notnull SLB_Brain thrower)
	{
		foreach (SLB_Brain mate : m_aMembers)
		{
			if (!mate || mate == thrower || !mate.IsFit() || vector.Distance(mate.GetPosition(), target) > 4)
				continue;

			if (SLB_Utils.IsLineClear(mate.GetPosition() + "0 1 0", target + "0 0.3 0", mate.GetEntity()))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool IsGrenadeSafe(vector target, notnull array<SLB_Brain> except)
	{
		foreach (SLB_Brain soldier : m_aMembers)
		{
			if (!soldier || except.Contains(soldier) || vector.Distance(soldier.GetPosition(), target) > 9)
				continue;

			if (SLB_Utils.IsLineClear(soldier.GetPosition() + "0 1 0", target + "0 0.3 0", soldier.GetEntity()))
				return false;
		}

		return !IsOutsiderNear(target);
	}

	protected ref array<SLB_Brain> m_aAtWindows = {};

	//------------------------------------------------------------------------------------------------
	//! Half of them at the windows, the others inside for the moment when somebody comes in
	bool MayTakeWindow(notnull SLB_Brain soldier, bool far = false)
	{
		int others;
		for (int i = m_aAtWindows.Count() - 1; i >= 0; i--)
		{
			if (!m_aAtWindows[i] || !m_aAtWindows[i].IsFit())
				m_aAtWindows.Remove(i);
			else if (m_aAtWindows[i] != soldier)
				others++;
		}

		// They are still crossing the field: nearly every rifle at a window
		if (far)
			return others < Math.Max(1, m_aMembers.Count() - 1);

		return others < Math.Max(1, (m_aMembers.Count() + 1) / 2);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody of them looks out to that side already
	bool IsSideWatched(notnull SLB_Brain soldier, vector direction)
	{
		foreach (SLB_Brain mate : m_aAtWindows)
		{
			if (mate && mate != soldier && mate.IsFit() && vector.Dot(mate.m_vWindowSide, direction) > 0.7)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void SetAtWindow(notnull SLB_Brain soldier, bool there)
	{
		if (!there)
			m_aAtWindows.RemoveItem(soldier);
		else if (!m_aAtWindows.Contains(soldier))
			m_aAtWindows.Insert(soldier);
	}

	//------------------------------------------------------------------------------------------------
	bool IsMateWithin(notnull SLB_Brain soldier, vector position, float distance)
	{
		foreach (SLB_Brain mate : m_aMembers)
		{
			if (mate && mate != soldier && (vector.Distance(mate.GetPosition(), position) < distance || (mate.GetBody().m_bMove && vector.Distance(mate.GetBody().m_vMove, position) < distance)))
				return true;
		}

		return false;
	}

	protected ref array<ref SLB_Loss> m_aLosses = {};
	protected static const float LOSS_DISTANCE = 18;
	protected static const float BLAST = 6;
	protected static const float AFTER_LOSS_MS = 5000;

	//------------------------------------------------------------------------------------------------
	//! The newest one near him which he can do something about
	SLB_Loss FindLoss(vector position, float age)
	{
		for (int i = m_aLosses.Count() - 1; i >= 0; i--)
		{
			SLB_Loss loss = m_aLosses[i];
			if (loss.GetAge() < age && vector.Distance(loss.m_vPlace, position) < LOSS_DISTANCE && Math.AbsFloat(loss.m_vPlace[1] - position[1]) < 4)
				return loss;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	int CountLosses(vector position, float radius, float age)
	{
		int count;
		foreach (SLB_Loss loss : m_aLosses)
		{
			if (loss.GetAge() < age && vector.Distance(loss.m_vPlace, position) < radius)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! No grenade on a friend who is down but still alive
	bool IsWoundedNear(vector target)
	{
		foreach (SLB_Loss loss : m_aLosses)
		{
			if (!loss.IsWounded())
				continue;

			vector place = loss.m_Man.GetOrigin();
			if (vector.Distance(place, target) < BLAST && SLB_Utils.IsLineClear(target + "0 0.3 0", place + "0 0.4 0", loss.m_Man))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Not everybody throws at once, and never next to a friend who cannot get away
	//! \param urgent somebody was just shot from there
	bool RequestGrenade(vector target, bool urgent = false)
	{
		float time = SLB_Utils.GetTime();
		float next = m_fNextGrenade_ms;
		// A house with men in front of it is what grenades are for
		if (IsStationary())
			next -= 0.5 * GRENADE_INTERVAL_MS;
		else if (urgent)
			next -= GRENADE_INTERVAL_MS - AFTER_LOSS_MS;

		if (time < next || IsWoundedNear(target) || IsOutsiderNear(target))
			return false;

		// One is on its way there already, or somebody is going in there
		if (CountGrenades(target, 8) > 0)
			return false;

		foreach (SLB_Brain mate : m_aMembers)
		{
			if (mate && !IsStationary() && mate.GetTask() == SLB_ETaskType.ASSAULT && !mate.FightsForHimself() && vector.Distance(mate.GetTaskPosition(), target) < 7)
				return false;
		}

		foreach (SLB_Brain soldier : m_aMembers)
		{
			if (!soldier)
				continue;

			float distance = vector.Distance(soldier.GetPosition(), target);
			// A wall in between takes the splinters
			bool open = SLB_Utils.IsLineClear(soldier.GetPosition() + "0 1 0", target + "0 0.3 0", soldier.GetEntity());
			if (distance < 2.5 || (distance < 4 && open))
				return false;

			// Four seconds are enough for a step behind the wall
			vector hidden;
			if (distance < 9 && open && !soldier.FindHidden(target, 5, hidden))
				return false;
		}

		m_fNextGrenade_ms = time + GRENADE_INTERVAL_MS;
		return true;
	}

	vector GetStackWatch(notnull SLB_Brain soldier, vector otherwise)
	{
		if (m_CloseCombat)
			return m_CloseCombat.GetStackWatch(soldier, otherwise);

		return otherwise;
	}

	//------------------------------------------------------------------------------------------------
	bool IsOwnGrenade(notnull IEntity grenade)
	{
		foreach (SLB_GrenadeWatch watch : m_aLiveGrenades)
		{
			if (watch && watch.GetGrenade() == grenade)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void OnThrowMissed(vector target, vector where)
	{
		if (m_CloseCombat)
			m_CloseCombat.OnThrowMissed(target, where);
	}

	//------------------------------------------------------------------------------------------------
	void OnGrenadeTooClose()
	{
		m_fNextGrenade_ms = SLB_Utils.GetTime() + 2 * GRENADE_INTERVAL_MS;
		if (m_CloseCombat)
			m_CloseCombat.OnGrenadeTooClose();
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateBuildings(float time)
	{
		if (time < m_fNextBuildings_ms || m_aMembers.IsEmpty())
			return;

		// Not all groups in the same moment
		m_fNextBuildings_ms = time + BUILDINGS_MS + Math.RandomFloat(0, 1000);
		vector center = m_aMembers[0].GetPosition();
		float radius = BUILDINGS_RADIUS;
		if (m_bGarrison)
		{
			center = m_vHome;
			radius = GARRISON_RADIUS;
		}

		// The ground they are on, and the ground they will have to go to
		int measure = SLB_Perf.Start();
		AIPathfindingComponent pathfinding = FindPathfinding();
		SLB_Navmesh.Load(pathfinding, m_aMembers[0].GetPosition(), 24);
		foreach (SLB_Contact contact : m_aContacts)
		{
			if (contact.GetAge() < 60 && vector.Distance(contact.m_vPosition, center) < 150)
				SLB_Navmesh.Load(pathfinding, (contact.m_vPosition + center) * 0.5, Math.Min(40, 0.5 * vector.Distance(contact.m_vPosition, center) + 8));
		}

		SLB_Perf.Stop("  navmesh", measure);
		measure = SLB_Perf.Start();
		SLB_PostRegistry.FindBuildings(center, radius, pathfinding, m_aBuildings, 2, m_Houses);
		SLB_Perf.Stop("  houses", measure);
	}

	//------------------------------------------------------------------------------------------------
	protected bool m_bHomeLogged;
	protected bool m_bHomeKnown;

	//------------------------------------------------------------------------------------------------
	protected bool HaveAllStarted()
	{
		foreach (SLB_Brain soldier : m_aMembers)
		{
			if (soldier && !m_aStarted.Contains(soldier))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A garrison is already in its house when the mission begins, windows and doors first, spread over the floors
	protected void UpdateStartInside()
	{
		if (!m_bStartInside || m_aBuildings.IsEmpty())
			return;

		// Everybody has his place since long ago
		if (m_bHomeKnown && HaveAllStarted())
		{
			ForgetOldStarts();
			return;
		}

		// Sandbags or a post outside are known at once, the house they are meant to hold takes a moment
		SLB_PostSet home;
		foreach (SLB_PostSet building : m_aBuildings)
		{
			if (building && building.m_Entity && BaseBuilding.Cast(building.m_Entity) && (!home || (!home.Contains(m_vHome) && building.Contains(m_vHome))))
				home = building;
		}

		if (home && (!home.m_bReady || !home.UpdateReach(FindPathfinding())))
			return;

		ForgetOldStarts();
		if (home)
		{
			SLB_Holes.Get(home);	// Now, not in the first firefight
			m_bHomeKnown = true;
		}

		if (!m_bHomeLogged)
		{
			m_bHomeLogged = true;
			foreach (SLB_PostSet building : m_aBuildings)
			{
				if (building && building.m_Entity)
					SLB_Debug.Say(string.Format("[SLB HOME] %1, ready %2, %3 posts, %4 places, home %5", building.m_Entity.GetPrefabData().GetPrefabName(), building.m_bReady, building.m_aPosts.Count(), building.m_aPlaces.Count(), building == home));
			}
		}

		foreach (SLB_Brain soldier : m_aMembers)
		{
			if (!soldier || m_aStarted.Contains(soldier))
				continue;

			m_aStarted.Insert(soldier);
			vector place, direction;
			SLB_Stair stair = FindStartStair(home, m_aStarted.Count());
			vector roof;
			if (m_aStarted.Count() == ROOF_MAN && home && !IsPlayerNear(soldier.GetPosition()) && FindStartRoof(home, roof))
			{
				m_aStartPlaces.Insert(roof);
				s_aAllStartPlaces.Insert(roof);
				soldier.m_bOnRoof = true;
				roof = SLB_RoofMan.GetBack(home, roof);
				soldier.StartAt(roof, SLB_Utils.DirectionXZ(home.m_Entity.GetOrigin(), roof));
				Log(string.Format("starts on the roof at %1", roof));
				continue;
			}

			if (stair && !IsPlayerNear(soldier.GetPosition()))
			{
				place = stair.m_vTop;
				direction = SLB_Utils.DirectionXZ(stair.m_vTop, stair.m_vFoot);
				soldier.m_vStartStair = place;
			}
			else if (IsPlayerNear(soldier.GetPosition()) || !FindStartPlace(home, place, direction))
			{
				Print(string.Format("[SLB] a man of the garrison at %1 does not start inside: a player is near, or no room is left", m_vHome), LogLevel.WARNING);
				continue;
			}

			m_aStartPlaces.Insert(place);
			s_aAllStartPlaces.Insert(place);
			soldier.StartAt(place, direction);
			Log(string.Format("starts inside at %1", place));
		}
	}

	//! Of every garrison: two of them may share one house
	protected static ref array<vector> s_aAllStartPlaces = {};
	protected static BaseWorld s_StartWorld;
	protected static float s_fLastStart_ms;

	//------------------------------------------------------------------------------------------------
	//! Statics outlive the mission in Workbench
	protected static void ForgetOldStarts()
	{
		BaseWorld world = GetGame().GetWorld();
		if (world != s_StartWorld || SLB_Utils.GetTime() < s_fLastStart_ms)
			s_aAllStartPlaces.Clear();

		s_StartWorld = world;
		s_fLastStart_ms = SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsPlayerNear(vector position)
	{
		array<int> players = {};
		GetGame().GetPlayerManager().GetPlayers(players);
		foreach (int player : players)
		{
			IEntity entity = GetGame().GetPlayerManager().GetPlayerControlledEntity(player);
			if (entity && vector.Distance(entity.GetOrigin(), position) < PLAYER_DISTANCE)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! He is about to be put into his house, a window he takes now is taken for nothing
	bool IsWaitingToStart(notnull SLB_Brain soldier)
	{
		return m_bGarrison && m_bStartInside && !m_aStarted.Contains(soldier) && soldier.GetMain() == null && !m_aBuildings.IsEmpty();
	}

	protected static const int ROOF_MAN = 6;		//!< Only a garrison of some size has one to spare

	//------------------------------------------------------------------------------------------------
	protected bool FindStartRoof(notnull SLB_PostSet home, out vector place)
	{
		float best = START_SPACING;
		foreach (vector candidate : home.m_aRoof)
		{
			float spread = 100;
			foreach (vector other : s_aAllStartPlaces)
				spread = Math.Min(spread, vector.Distance(other, candidate));

			if (spread <= best)
				continue;

			best = spread;
			place = candidate;
		}

		return best > START_SPACING;
	}

	//------------------------------------------------------------------------------------------------
	//! Three men of a squad begin at the top of a flight of stairs, on another floor each time, the lowest ones first
	protected SLB_Stair FindStartStair(SLB_PostSet home, int number)
	{
		if (!home || home.m_aStairs.IsEmpty())
			return null;

		if (number < ROOF_MAN && number % 2 == 0)
			return null;

		if (number > ROOF_MAN && number % 3 != 1)
			return null;

		SLB_Stair best;
		float bestScore = -float.MAX;
		foreach (SLB_Stair stair : home.m_aStairs)
		{
			float score = -0.3 * stair.m_vTop[1];
			bool taken;
			foreach (vector other : s_aAllStartPlaces)
			{
				if (vector.Distance(other, stair.m_vTop) < 3)
					taken = true;

				if (Math.AbsFloat(other[1] - stair.m_vTop[1]) < 1.5)
					score -= 1.5;
			}

			if (taken || score <= bestScore)
				continue;

			best = stair;
			bestScore = score;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindStartPlace(SLB_PostSet home, out vector place, out vector direction)
	{
		foreach (SLB_PostSet building : m_aBuildings)
		{
			// Only the house they are meant to hold, nobody knows which rooms of the others can be reached
			if (!building || !building.m_bReady || !building.m_Entity || (home && building != home))
				continue;

			float bestScore = -float.MAX;
			foreach (SLB_Post candidate : building.m_aPosts)
			{
				float spread = GetStartSpread(candidate.m_vPosition);
				float score = spread + 0.5 * candidate.m_fScore + START_WINDOW_BONUS;
				if (spread < START_SPACING || score <= bestScore || !SLB_Utils.IsIndoors(candidate.m_vPosition))
					continue;

				bestScore = score;
				place = candidate.m_vPosition;
				direction = candidate.m_vDirection;
			}

			foreach (vector room : building.m_aPlaces)
			{
				float spread = GetStartSpread(room);
				if (spread < START_SPACING || spread <= bestScore)
					continue;

				bestScore = spread;
				place = room;
				direction = SLB_Utils.DirectionXZ(building.m_Entity.GetOrigin(), room);
			}

			if (bestScore > -float.MAX)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetStartSpread(vector position)
	{
		float nearest = START_SPREAD;
		foreach (vector other : s_aAllStartPlaces)
			nearest = Math.Min(nearest, vector.Distance(other, position));

		foreach (vector man : m_aStartPlaces)
		{
			if (nearest >= START_SPACING && Math.AbsFloat(man[1] - position[1]) < 1.5)
				nearest = Math.Max(START_SPACING, nearest - START_FLOOR_PENALTY);
		}

		return nearest;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateContacts()
	{
		foreach (SLB_Brain member : m_aMembers)
		{
			foreach (SLB_Contact contact : member.GetKnowledge().m_aContacts)
			{
				SLB_Contact known;
				foreach (SLB_Contact candidate : m_aContacts)
				{
					if (candidate.m_Enemy != contact.m_Enemy)
						continue;

					known = candidate;
					break;
				}

				if (!known)
				{
					known = new SLB_Contact(contact.m_Enemy);
					known.m_vPosition = contact.m_vPosition;
					known.m_fRadius = contact.m_fRadius;
					m_aContacts.Insert(known);
				}

				known.Merge(contact);
			}
		}

		for (int i = m_aContacts.Count() - 1; i >= 0; i--)
		{
			if (!m_aContacts[i].m_Enemy || m_aContacts[i].GetAge() > CONTACT_MAX_S || (!SLB_Utils.IsAlive(m_aContacts[i].m_Enemy) && m_aContacts[i].GetSeenAge() > 10 && m_aContacts[i].GetAge() > 10))
				m_aContacts.RemoveOrdered(i);
		}
	}

	//------------------------------------------------------------------------------------------------
	void GetMates(notnull SLB_Brain me, float radius, notnull array<SLB_Brain> mates)
	{
		mates.Clear();
		foreach (SLB_Brain member : m_aMembers)
		{
			if (!member || member == me || !member.IsFit())
				continue;

			if (vector.Distance(member.GetPosition(), me.GetPosition()) < radius)
				mates.Insert(member);
		}
	}

	protected ref array<IEntity> m_aDoors = {};
	protected ref array<bool> m_aDoorsOpen = {};
	protected ref array<IEntity> m_aAtDoor = {};
	protected float m_fDoorsKnown_ms = -100000;

	//------------------------------------------------------------------------------------------------
	protected bool OnDoorOfHouse(IEntity entity)
	{
		if (entity.FindComponent(BaseDoorComponent) && !m_aDoors.Contains(entity))
		{
			m_aDoors.Insert(entity);
			m_aDoorsOpen.Insert(IsDoorOpen(entity));
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnManAtDoor(IEntity entity)
	{
		if (ChimeraCharacter.Cast(entity) && SLB_Utils.IsAlive(entity))
			m_aAtDoor.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsDoorOpen(notnull IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		return door && (door.IsOpen() || Math.AbsFloat(door.GetControlValue()) > 0.3);
	}

	//------------------------------------------------------------------------------------------------
	//! A door which opens and none of them did it: whoever is near enough to hear or see it knows what comes next
	protected void WatchDoors(float time)
	{
		if (!IsStationary())
			return;

		if (time - m_fDoorsKnown_ms > 20000)
		{
			m_fDoorsKnown_ms = time;
			GetGame().GetWorld().QueryEntitiesBySphere(m_aMembers[0].GetPosition(), 16, OnDoorOfHouse, null, EQueryEntitiesFlags.ALL);
		}

		for (int i = m_aDoors.Count() - 1; i >= 0; i--)
		{
			IEntity door = m_aDoors[i];
			if (!door)
			{
				m_aDoors.Remove(i);
				m_aDoorsOpen.Remove(i);
				continue;
			}

			bool open = IsDoorOpen(door);
			if (open == m_aDoorsOpen[i])
				continue;

			m_aDoorsOpen[i] = open;
			if (!open)
				continue;

			vector min, max;
			door.GetWorldBounds(min, max);
			vector place = 0.5 * (min + max);
			place[1] = min[1];
			m_aAtDoor.Clear();
			GetGame().GetWorld().QueryEntitiesBySphere(place + "0 1 0", 2.5, OnManAtDoor, null, EQueryEntitiesFlags.DYNAMIC);
			AIControlComponent control = AIControlComponent.Cast(m_aMembers[0].GetEntity().FindComponent(AIControlComponent));
			SCR_ChimeraAIAgent agent;
			if (control)
				agent = SCR_ChimeraAIAgent.Cast(control.GetAIAgent());

			IEntity enemy;
			foreach (IEntity man : m_aAtDoor)
			{
				if (agent && agent.IsEnemy(man))
					enemy = man;
			}

			Log(string.Format("a door opens at %1, men there %2, enemy there %3", place, m_aAtDoor.Count(), enemy != null));
			if (!enemy)
				continue;

			foreach (SLB_Brain listener : m_aMembers)
			{
				if (vector.Distance(listener.GetPosition(), place) < 11 && Math.AbsFloat(listener.GetPosition()[1] - place[1]) < 2)
					listener.OnDoorOpened(place, enemy);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Between two updates of the team nobody has taken the fallen off the list yet
	protected bool AreAllFit()
	{
		foreach (SLB_Brain member : m_aMembers)
		{
			if (!member || !member.IsFit())
				return false;
		}

		return !m_aMembers.IsEmpty();
	}

	protected float m_fNextHurry_ms;
	protected static const float HURRY_MS = 50;

	//------------------------------------------------------------------------------------------------
	//! Called by every member, does its work once per interval
	void Update(float time)
	{
		int posts = SLB_Perf.Start();
		if (!m_aMembers.IsEmpty())
			SLB_PostRegistry.Update(this);

		SLB_Perf.Stop("  posts", posts);

		if (time <= m_fNextTeam_ms && time > m_fNextHurry_ms && m_CloseCombat && m_CloseCombat.m_bHurry && !m_FallBack && AreAllFit())
		{
			m_fNextHurry_ms = time + HURRY_MS;
			m_CloseCombat.Update(time);
		}

		if (time > m_fNextTeam_ms)
		{
			m_fNextTeam_ms = time + 200;
			WatchWeapons(time);
			for (int k = m_aMembers.Count() - 1; k >= 0; k--)
			{
				if (m_aMembers[k] && m_aMembers[k].IsFit())
					continue;

				if (m_aMembers[k])
				{
					m_vDanger = m_aMembers[k].GetPosition();
					m_aLosses.Insert(new SLB_Loss(m_aMembers[k].GetEntity()));
					if (m_aMembers[k].GetGun())
						SLB_FallGuard.Watch(m_aMembers[k].GetGun().GetHeld());

					m_fDangerEnd_ms = time + DANGER_TIME_MS;
				}

				m_aMembers.RemoveOrdered(k);
			}

			if (m_aMembers.IsEmpty())
				return;

			int measure = SLB_Perf.Start();
			UpdateContacts();
			SLB_Perf.Stop("  contacts", measure);
			UpdateBuildings(time);
			measure = SLB_Perf.Start();
			WatchDoors(time);
			SLB_Perf.Stop("  doors", measure);
			UpdateStartInside();
			if (m_FallBack)
			{
				m_FallBack.Update(time);
				if (m_FallBack.IsContactBroken())
					GoToSleep("nobody follows them");

				ShareContacts(time);
				return;
			}

			if (!m_CloseCombat)
				m_CloseCombat = new SLB_CloseCombat(this);

			measure = SLB_Perf.Start();
			m_CloseCombat.Update(time);
			if (SLB_Perf.s_bOn)
				SLB_Perf.Stop("  close combat " + typename.EnumToString(SLB_EBreachPhase, m_CloseCombat.GetPhase()), measure);

			measure = SLB_Perf.Start();
			GetSupply().Update(time);
			SLB_Perf.Stop("  supply", measure);
			if (!m_bGarrison)
			{
				if (!m_Attack)
					m_Attack = new SLB_Attack(this);

				measure = SLB_Perf.Start();
				m_Attack.Update(time, m_CloseCombat.GetPhase() != SLB_EBreachPhase.NONE && m_CloseCombat.GetPhase() != SLB_EBreachPhase.SEARCH);
				SLB_Perf.Stop("  attack", measure);
				if (TrySleep(time))
					return;
			}

			// Knocked out and back on his feet: the others have gone on without him
			foreach (SLB_Brain member : m_aMembers)
			{
				if (member.GetTask() != SLB_ETaskType.NONE && member.GetTask() != SLB_ETaskType.HOLD && !m_CloseCombat.IsInStack(member))
					member.EndTask();
			}
		}

		ShareContacts(time);
	}

	//------------------------------------------------------------------------------------------------
	protected void ShareContacts(float time)
	{
		if (time < m_fNextShare_ms)
			return;

		m_fNextShare_ms = time + SHARE_MS;
		for (int i = m_aMembers.Count() - 1; i >= 0; i--)
		{
			if (!m_aMembers[i] || !m_aMembers[i].IsFit())
				m_aMembers.Remove(i);
		}

		array<SLB_Brain> mates = {};
		foreach (SLB_Brain speaker : m_aMembers)
		{
			bool asked;
			foreach (SLB_Contact contact : speaker.GetKnowledge().m_aContacts)
			{
				// Only what he saw himself. Everybody hears the shots on his own.
				if (!contact.m_Enemy || contact.GetSeenAge() > SHARE_AGE_S || contact.m_bTold)
					continue;

				if (!asked)
				{
					asked = true;
					GetMates(speaker, VOICE_DISTANCE, mates);
				}

				foreach (SLB_Brain mate : mates)
					mate.GetKnowledge().OnTold(contact);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! One moves, somebody else covers him. A man on his own has to do without.
	bool MayMoveUp(notnull SLB_Brain me)
	{
		// Over open ground the group decides who goes
		if (IsCovering(me) || me.HasBound() || m_bHold || m_FallBack)
			return false;

		array<SLB_Brain> mates = {};
		GetMates(me, COVER_DISTANCE, mates);
		if (mates.IsEmpty())
			return true;

		int moving;
		int covering;
		foreach (SLB_Brain mate : mates)
		{
			if (mate.IsMovingUp())
				moving++;
			else if (mate.IsReadyToCover())
				covering++;
		}

		return covering > 0 && moving < Math.Max(1, (mates.Count() + 1) / 2);
	}

	//------------------------------------------------------------------------------------------------
	bool HasMovingMate(notnull SLB_Brain me)
	{
		if (IsCovering(me))
			return true;

		// Asked in every frame: no list for it, and the cheapest question first
		foreach (SLB_Brain mate : m_aMembers)
		{
			if (mate && mate != me && mate.IsMovingUp() && mate.IsFit() && vector.Distance(mate.GetPosition(), me.GetPosition()) < COVER_DISTANCE)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Penalty for a place where somebody already is, or is running to
	float GetCrowd(notnull SLB_Brain me, vector place)
	{
		float result;
		foreach (SLB_Brain member : m_aMembers)
		{
			if (!member || member == me || !member.IsFit())
				continue;

			vector taken = member.GetPosition();
			if (member.GetCover())
				taken = member.GetCover().m_vPosition;

			float distance = vector.Distance(taken, place);
			if (distance < CROWDED)
				result += 5;
			else if (distance < CLOSE)
				result += 1;
		}

		return result;
	}
}

modded class SCR_AIGroup
{
	protected ref SLB_Squad m_SLB_Squad;

	//------------------------------------------------------------------------------------------------
	SLB_Squad SLB_GetSquad()
	{
		if (!m_SLB_Squad)
			m_SLB_Squad = new SLB_Squad();

		return m_SLB_Squad;
	}
}
