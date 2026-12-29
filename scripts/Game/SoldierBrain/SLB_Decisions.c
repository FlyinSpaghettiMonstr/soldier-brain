//! One thing a soldier can decide to do. Only one is active, and he keeps it until its reason is gone or something clearly matters more.
class SLB_Decision : Managed
{
	protected SLB_Brain m_Brain;
	protected SLB_Body m_Body;
	protected SLB_Gun m_Gun;
	protected SLB_Knowledge m_Knowledge;
	string m_sReason;
	float m_fStart_ms;

	//------------------------------------------------------------------------------------------------
	void SLB_Decision(notnull SLB_Brain brain)
	{
		m_Brain = brain;
		m_Body = brain.GetBody();
		m_Gun = brain.GetGun();
		m_Knowledge = brain.GetKnowledge();
	}

	string GetName();

	//------------------------------------------------------------------------------------------------
	//! How much it matters now. 0: there is no reason for it. Sets the reason.
	float Rate(bool active);

	//! The most it can ever rate. Nobody asks when something already matters more, that saves the search.
	float GetHighest() { return 100; }

	//------------------------------------------------------------------------------------------------
	void OnStart();
	void OnUpdate(float time);
	void OnStop();

	//------------------------------------------------------------------------------------------------
	protected float GetDuration()
	{
		return (SLB_Utils.GetTime() - m_fStart_ms) * 0.001;
	}
}

//! A live grenade next to him
class SLB_EscapeGrenade : SLB_Decision
{
	override float GetHighest() { return 100; }

	protected static const float RADIUS = 9;
	protected static const int SEARCH_MS = 8;

	override string GetName()
	{
		return "GRENADE";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		IEntity grenade = m_Knowledge.m_Grenade;
		if (!grenade)
			return 0;

		// Once he runs he runs until it is over, whatever comes between them for a moment
		float distance = vector.Distance(grenade.GetOrigin(), m_Brain.GetPosition());
		if (active && distance < RADIUS + 4)
			return 100;

		if (distance > RADIUS)
			return 0;

		// A wall does, but a step or a friend in between does not help him
		if (distance <= SLB_GrenadeWatch.NEAR_DISTANCE && SLB_Utils.IsWallBetween(grenade.GetOrigin(), m_Brain.GetPosition(), grenade))
			return 0;

		if (distance > SLB_GrenadeWatch.NEAR_DISTANCE && !SLB_Utils.IsLineClear(grenade.GetOrigin() + "0 0.3 0", m_Brain.GetPosition() + "0 0.6 0", grenade))
			return 0;

		m_sReason = "runs from a grenade";
		return 100;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("grenade");
		m_iTries = 0;
		Run();
	}

	protected int m_iTries;
	protected bool m_bWall;
	protected float m_fNextWall_ms;
	protected vector m_vLast;
	protected float m_fLast_ms;

	//------------------------------------------------------------------------------------------------
	protected void Run()
	{
		m_vLast = m_Brain.GetPosition();
		m_fLast_ms = SLB_Utils.GetTime();
		vector grenade = m_Knowledge.m_Grenade.GetOrigin();
		vector origin = m_Brain.GetPosition();
		vector best = origin + SLB_Utils.DirectionXZ(grenade, origin) * 10;
		float bestScore = -float.MAX;
		array<vector> places = {};
		array<float> scores = {};
		for (int i = 0; i < 36; i++)
		{
			float way = 5;
			if (i >= 24)
				way = 2.5;		// A step out of its sight is often enough
			else if (i >= 12)
				way = 10;

			vector place;
			if (!m_Brain.FindOnNavmesh(origin + SLB_Utils.RotateY(vector.Forward, 30 * i) * way, 1, place))
				continue;

			float score = vector.Distance(place, grenade) - 0.3 * way;
			if (!SLB_Utils.IsLineClear(grenade + "0 0.3 0", place + "0 0.6 0"))
				score += 8;

			// Nobody runs over the grenade
			if (vector.Dot(SLB_Utils.DirectionXZ(origin, place), SLB_Utils.DirectionXZ(origin, grenade)) > 0.5)
				score -= 10;

			// Not into the man beside him, and the other way when he got stuck
			if (m_Gun.IsFriendNear(origin + "0 1.2 0", SLB_Utils.DirectionXZ(origin, place)))
				score -= 7;

			score += Math.RandomFloat(0, 5 * m_iTries + 0.01);
			int index = scores.Count();
			while (index > 0 && scores[index - 1] < score)
			{
				index--;
			}

			places.InsertAt(place, index);
			scores.InsertAt(score, index);
		}

		// The way there is the expensive part: the best ones first, and only until nothing better can come
		int since = System.GetTickCount();
		foreach (int k, vector spot : places)
		{
			float value = scores[k];
			if (value <= bestScore)
				break;

			// A place behind a wall or on another floor may have its way right past the grenade
			if (Math.AbsFloat(spot[1] - origin[1]) > 0.6 || !SLB_Utils.IsLineClear(origin + "0 1 0", spot + "0 1 0", m_Brain.GetEntity()))
			{
				vector next;
				float left;
				SLB_WalkMap walk = SLB_WalkMap.FindReady(origin, spot);
				if (!walk || System.GetTickCount(since) > SEARCH_MS || !walk.GetNextOnWay(origin, spot, next, left))
					value -= 6;
				else if (vector.Distance(next, grenade) < vector.Distance(origin, grenade) || left > 2.5 * vector.Distance(origin, spot))
					value -= 12;
			}

			if (value <= bestScore)
				continue;

			best = spot;
			bestScore = value;
		}

		m_Gun.Down();
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(best, EMovementType.SPRINT);
	}

	//------------------------------------------------------------------------------------------------
	//! Nowhere further to go and still in its sight: flat on the ground
	override void OnUpdate(float time)
	{
		IEntity grenade = m_Knowledge.m_Grenade;
		if (!grenade)
			return;

		// Behind a wall is enough: he turns around and waits for whoever comes after it
		if (time > m_fNextWall_ms)
		{
			m_fNextWall_ms = time + 150;
			m_bWall = vector.Distance(grenade.GetOrigin(), m_Brain.GetPosition()) > 2.5 && SLB_Utils.IsWallBetween(grenade.GetOrigin(), m_Brain.GetPosition(), grenade);
		}

		if (m_bWall)
		{
			m_Body.Stop();
			if (m_Brain.GetMain())
				m_Gun.Watch(m_Brain.GetWatchPoint(m_Brain.GetMain()));

			return;
		}

		if (!m_Brain.HasArrived() && m_iTries < 4)
		{
			if (vector.Distance(m_vLast, m_Brain.GetPosition()) > 0.5)
			{
				m_vLast = m_Brain.GetPosition();
				m_fLast_ms = time;
			}
			else if (time - m_fLast_ms > 600)
			{
				m_iTries++;
				Run();
			}

			return;
		}

		m_Body.Stop();
		m_Body.m_eStance = ECharacterStance.CROUCH;
		if (SLB_Utils.IsLineClear(grenade.GetOrigin() + "0 0.3 0", m_Brain.GetPosition() + "0 0.6 0", grenade))
			m_Body.m_eStance = ECharacterStance.PRONE;
	}
}

//! One of the own grenades is about to go off where he wants to go: whatever he had in mind, it waits
class SLB_WaitForBang : SLB_Decision
{
	override float GetHighest() { return 97; }

	protected vector m_vGoal;
	protected float m_fNext_ms;

	protected static const float CHECK_MS = 100;

	override string GetName()
	{
		return "WAIT";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Squad squad = m_Brain.GetSquad();
		if (!squad)
			return 0;

		if (active)
		{
			if (squad.IsGrenadeLiveAt(m_vGoal))
				return 97;

			return 0;
		}

		float time = SLB_Utils.GetTime();
		if (!m_Body.m_bMove || time < m_fNext_ms)
			return 0;

		m_fNext_ms = time + CHECK_MS;
		vector me = m_Brain.GetPosition();
		if (squad.IsGrenadeLiveAt(me))
			return 0;	// He has to get out of there first

		// Also when only the way leads past it
		vector ahead = me + SLB_Utils.DirectionXZ(me, m_Body.m_vMove) * Math.Min(1.5, vector.Distance(me, m_Body.m_vMove));
		if (squad.IsGrenadeLiveAt(m_Body.m_vMove))
			m_vGoal = m_Body.m_vMove;
		else if (squad.IsGrenadeLiveAt(ahead))
			m_vGoal = ahead;
		else
			return 0;

		m_sReason = "waits for the bang";
		return 97;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		m_Body.Stop();
		m_Body.m_fLean = 0;
		SLB_Contact contact = m_Brain.GetMain();
		if (contact && contact.m_bVisible)
			m_Gun.Shoot(contact.GetAimPoint());
		else
			m_Gun.Watch(m_vGoal + "0 1.2 0");
	}
}

//! Empty or nearly empty: get out of view first, or lie down when there is nothing near
class SLB_Reload : SLB_Decision
{
	override float GetHighest() { return 90; }

	protected bool m_bRunning;
	protected float m_fTry_ms;
	protected float m_fNextTry_ms;

	protected static const float REACH = 10;
	protected static const float LOW = 0.35;
	protected static const float BEFORE_PUSH = 0.6;
	protected static const float TIMEOUT_S = 12;

	override string GetName()
	{
		return "RELOAD";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		if (m_Brain.IsReloading())
		{
			m_sReason = "changes magazine";
			return 90;
		}

		if (m_Gun.GetMagazines() == 0 || SLB_Utils.GetTime() < m_fNextTry_ms)
			return 0;

		// The grenade in his hand or on its way there first
		if (m_Brain.m_bThrowPlan)
			return 0;

		float part = m_Gun.GetAmmoPart();
		if (part == 0)
		{
			m_sReason = "magazine is empty";
			return 90;
		}

		// With somebody around the next corner the rounds he has are worth more than a full magazine
		SLB_Contact contact = m_Brain.GetMain();
		float low = LOW;
		bool close = contact && contact.GetAge() < 15 && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < 20;
		if (close)
			low = 0.2;

		// Too few rounds to spend on a guess and nobody in sight for a while: that is the moment
		if (close && !m_Knowledge.IsShotAt(3) && contact.GetSeenAge() > 4)
			low = 0.42;

		if (part < low && (!contact || !contact.m_bVisible) && m_Gun.HasFuller())
		{
			m_sReason = string.Format("%1 percent left and nobody in sight", Math.Round(part * 100));

			// Behind the edge at the top of the stairs is the best place for it
			if (m_Brain.GetStair() && m_Brain.GetStairGuard().IsHidden())
				return 89;

			return 84;
		}

		// Before he goes on: nobody walks up to an enemy with half a magazine
		float enough = BEFORE_PUSH;
		if (close && m_Brain.GetTask() != SLB_ETaskType.STACK)
			enough = low;

		if (m_Gun.IsMachineGun())
			enough = 0.15;

		if (part < enough && contact && !contact.m_bVisible && contact.GetSeenAge() > 1.5 && !m_Knowledge.IsShotAt(1.5) && m_Gun.HasFuller())
		{
			m_sReason = string.Format("%1 percent left, fills up before he goes on", Math.Round(part * 100));
			if (m_Brain.GetTask() == SLB_ETaskType.STACK && !m_Brain.IsDoorLean() && !m_Brain.IsBlindTask())
				return 88;

			if (m_Brain.IsStationary())
				return 83.5;

			return 79;
		}

		if (part < 0.7 && (!contact || contact.GetAge() > 30) && m_Gun.HasFuller())
		{
			m_sReason = "quiet, fills up";
			return 45;
		}

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_fTry_ms = 0;
		m_bRunning = false;
		m_Gun.Down();
		m_iMoves = 0;
		m_fNextSafe_ms = 0;
		GetSafe();
	}

	protected bool m_bWentLow;

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		if (m_bWentLow && m_Body.m_eStance == ECharacterStance.CROUCH)
			m_Body.m_eStance = ECharacterStance.STAND;

		m_bWentLow = false;
	}

	protected int m_iMoves;
	protected float m_fNextSafe_ms;
	protected static const float NEAR_ENEMY = 40;
	protected static const float KNOWN_S = 12;
	protected static const float RETREAT = 14;

	//------------------------------------------------------------------------------------------------
	//! Where somebody could shoot at him from in the next seconds: he himself, or the doorway he comes through
	protected bool FindThreat(out vector threat)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact || (contact.GetAge() > KNOWN_S && !m_Knowledge.IsShotAt(3)))
			return false;

		threat = contact.m_vPosition;
		if (vector.Distance(threat, m_Brain.GetPosition()) > NEAR_ENEMY && !contact.m_bVisible && !contact.m_bCanHurt)
			return false;

		if (contact.m_bVisible || contact.m_bCanHurt)
			return true;

		// Behind a wall: he shows up where the way to him bends
		vector danger;
		if (m_Brain.FindDangerPoint(contact.m_vPosition, danger) && vector.Distance(danger, m_Brain.GetPosition()) > 1.5)
			threat = danger - "0 1.2 0";

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Out of sight in the stance he is going to have, not in any other
	protected bool IsSafeFrom(vector threat, ECharacterStance stance)
	{
		vector me = m_Brain.GetPosition();
		vector eye = threat + "0 1.5 0";
		float top = 1.6;
		if (stance == ECharacterStance.CROUCH)
			top = 0.92;	// The helmet when he ducks
		else if (stance == ECharacterStance.PRONE)
			top = 0.35;

		return !m_Brain.IsInDoorway(me) && !SLB_Utils.IsLineClear(eye, me + Vector(0, top, 0), m_Brain.GetEntity()) && !SLB_Utils.IsLineClear(eye, me + Vector(0, 0.5 * top, 0), m_Brain.GetEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody changes a magazine where an enemy can look at him
	protected void GetSafe()
	{
		vector threat;
		m_Body.m_fLean = 0;
		if (!FindThreat(threat))
		{
			m_Body.Stop();
			return;
		}

		if (IsSafeFrom(threat, m_Body.m_eStance))
		{
			m_sReason += ", out of sight here";
			m_Body.Stop();
			return;
		}

		// Below the sill or behind the low wall right here, that is quicker than any other place
		if (m_Body.m_eStance == ECharacterStance.STAND && IsSafeFrom(threat, ECharacterStance.CROUCH))
		{
			m_sReason += ", goes low right here";
			m_Body.m_eStance = ECharacterStance.CROUCH;
			m_Body.Stop();
			return;
		}

		m_iMoves++;
		m_Body.m_eStance = ECharacterStance.STAND;
		vector place;
		if (m_Brain.FindHidden(threat, 7, place) && !m_Brain.GetSquad().IsForbidden(m_Brain.GetPosition(), place) && !m_Brain.IsInDoorway(place))
			m_sReason += ", gets out of his line first";
		else if (m_Brain.FindRetreat(threat, RETREAT, place))
			m_sReason += ", runs to another room first";
		else
		{
			SLB_Cover cover = m_Brain.FindCover(threat, 0, REACH);
			if (!cover)
			{
				m_Body.Stop();
				m_Body.m_eStance = ECharacterStance.CROUCH;
				if (!SLB_Utils.IsIndoors(m_Brain.GetPosition()))
					m_Body.m_eStance = ECharacterStance.PRONE;

				m_sReason += ", nowhere to go, gets down";
				m_Brain.Log(GetName() + ": " + m_sReason);
				return;
			}

			m_Brain.TakeCover(cover);
			place = cover.m_vPosition;
			m_sReason += ", behind " + cover.m_sObject + " first";
		}

		// A sprint drops the magazine from his hand. In front of somebody that is still better than standing there.
		m_Body.MoveTo(place, EMovementType.SPRINT);
		m_bRunning = true;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		m_Body.m_fLean = 0;
		m_Gun.Down();
		if (m_bRunning)
		{
			if (!m_Brain.HasArrived() && GetDuration() < 5)
				return;

			m_bRunning = false;
			m_Body.Stop();
		}

		// Somebody came into view, or the place was no good
		if (time > m_fNextSafe_ms && m_iMoves < 3)
		{
			m_fNextSafe_ms = time + 250;
			vector threat;
			if (FindThreat(threat) && !IsSafeFrom(threat, m_Body.m_eStance) && (m_Gun.GetAmmo() == 0 || m_iMoves > 0 || m_Brain.IsInDanger()))
			{
				GetSafe();
				m_fNextSafe_ms = time + 1200;
				if (m_bRunning)
					return;
			}
		}

		if (m_Brain.GetCover() && m_Brain.IsAtCover())
			m_Body.m_eStance = m_Brain.GetCover().m_eHide;

		// Nobody changes a magazine upright, hidden or not. Up again when it is in.
		if (m_Body.m_eStance == ECharacterStance.STAND)
		{
			m_Body.m_eStance = ECharacterStance.CROUCH;
			m_bWentLow = true;
		}

		// Lying down or getting up takes the magazine out of his hands, so first the stance and then again if it was interrupted
		// No room to lie down is no reason to stand there with an empty weapon
		if (!m_Brain.IsReloading() && !m_Body.IsLeaning() && (m_Body.IsStanceReached() || GetDuration() > 2.5) && time > m_fTry_ms)
		{
			m_fTry_ms = time + 1500;
			m_Gun.Reload();
		}

		if (GetDuration() > TIMEOUT_S)
			m_fNextTry_ms = time + 4000;
	}
}

//! Somebody can hit him where he is
class SLB_GetToCover : SLB_Decision
{
	override float GetHighest() { return 80; }

	protected float m_fNextSearch_ms;
	protected ref SLB_Cover m_Found;
	protected bool m_bSprints;

	protected static const float SPRINT_MIN = 2.5;
	protected static const float SHOOT_DISTANCE = 60;
	protected static const float SHOOT_MS = 1500;
	protected static const float SPRINT_LEFT = 4;
	protected static const float FACE_TO_FACE = 9;
	protected static const float NEAR_ENEMY = 25;		//!< Nearer than this he only makes for cover which is a few steps away
	protected static const float NEAR_COVER = 4;
	protected static const float COVERING_REACH = 9;	//!< While the other team moves

	override string GetName()
	{
		return "TO COVER";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact)
			return 0;

		if (active)
		{
			if (!m_Brain.GetCover() || m_Brain.IsAtCover() || GetDuration() > 9)
				return 0;

			// The way there turned out to be a detour
			if (GetDuration() > 1 + m_fWay / 2)
			{
				m_Brain.LeaveCover("cannot get there straight");
				m_fNextSearch_ms = SLB_Utils.GetTime() + 1500;
				return 0;
			}

			if (IsTooFar(contact, m_Brain.GetCover()))
			{
				m_Brain.LeaveCover("the enemy is too close to run");
				m_fNextSearch_ms = SLB_Utils.GetTime() + 2500;
				return 0;
			}

			return 80;
		}

		if (m_Brain.IsAtCover() || !m_Brain.IsInDanger() || !m_Brain.FightsForHimself())
			return 0;

		// Turning the back to somebody across the room is worse
		if (contact.m_bVisible && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < FACE_TO_FACE && m_Gun.GetAmmo() > 0)
			return 0;

		float time = SLB_Utils.GetTime();
		if (time < m_fNextSearch_ms)
			return 0;

		m_Found = m_Brain.FindCover(contact.m_vPosition, 0, 0);
		if (!m_Found || IsTooFar(contact, m_Found) || IsOtherRoom(m_Found.m_vPosition))
		{
			m_fNextSearch_ms = time + 2500;
			return 0;
		}

		// The others are moving, he fires for them: a few steps to something, not a run of his own
		if (m_Brain.GetSquad() && m_Brain.GetSquad().IsCovering(m_Brain))
		{
			vector me = m_Brain.GetPosition();
			float ahead = vector.DistanceXZ(me, contact.m_vPosition) - vector.DistanceXZ(m_Found.m_vPosition, contact.m_vPosition);
			if (vector.Distance(me, m_Found.m_vPosition) > COVERING_REACH || ahead > 4)
			{
				m_fNextSearch_ms = time + 2500;
				return 0;
			}
		}

		m_sReason = "can be hit here";
		if (m_Knowledge.IsShotAt(1.5))
			m_sReason = "is shot at in the open";

		m_sReason += ", goes behind " + m_Found.m_sObject;
		return 80;
	}

	protected float m_fWay;

	//------------------------------------------------------------------------------------------------
	//! Three steps away but behind the wall: that is a run around the whole house
	protected bool IsOtherRoom(vector place)
	{
		vector me = m_Brain.GetPosition();
		return SLB_Utils.IsIndoors(me) && !SLB_Utils.IsLineClear(me + "0 1.2 0", place + "0 1.2 0", m_Brain.GetEntity());
	}

	//------------------------------------------------------------------------------------------------
	//! Running from somebody who sees him across a short distance is how he gets shot in the back
	protected bool IsTooFar(notnull SLB_Contact contact, notnull SLB_Cover cover)
	{
		if (!contact.m_bVisible || m_Gun.GetAmmo() == 0)
			return false;

		// Under fire a sprint of a few more steps is better than standing there
		float reach = NEAR_COVER;
		if (m_Knowledge.IsShotAt(2))
			reach = 8;

		return vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < NEAR_ENEMY && vector.Distance(cover.m_vPosition, m_Brain.GetPosition()) > reach;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.TakeCover(m_Found);
		m_fWay = vector.Distance(m_Brain.GetPosition(), m_Found.m_vPosition);
		m_Body.m_eStance = ECharacterStance.STAND;
		m_bSprints = m_Knowledge.IsShotAt(2) && vector.Distance(m_Brain.GetPosition(), m_Found.m_vPosition) > SPRINT_MIN;
		if (m_bSprints)
		{
			m_sReason = "is shot at, sprints behind " + m_Found.m_sObject;
			m_Gun.Down();
			m_Body.MoveTo(m_Found.m_vPosition, EMovementType.SPRINT);
			return;
		}

		m_Body.MoveTo(m_Found.m_vPosition, EMovementType.RUN);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		SLB_Cover cover = m_Brain.GetCover();
		if (!contact || !cover)
			return;

		m_Body.m_fLean = 0;
		float left = vector.Distance(m_Brain.GetPosition(), cover.m_vPosition);
		if (m_bSprints && left > 1)
		{
			m_Gun.Down();
			if (m_Brain.IsMoveFailing())
			{
				m_Brain.LeaveCover("cannot get there");
				m_fNextSearch_ms = time + 1000;
			}

			return;
		}

		bool shoot = contact.m_bVisible && time - m_fStart_ms < SHOOT_MS && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < SHOOT_DISTANCE;
		if (shoot || left < 2)
		{
			if (shoot)
				m_Gun.Shoot(contact.GetAimPoint());
			else
				m_Gun.Watch(contact.GetAimPoint());

			m_Body.MoveTo(cover.m_vPosition, EMovementType.RUN);
			return;
		}

		m_Gun.Down();
		if (left > SPRINT_LEFT)
			m_Body.MoveTo(cover.m_vPosition, EMovementType.SPRINT);

		if (!m_Brain.IsMoveFailing())
			return;

		m_Brain.LeaveCover("cannot get there");
		m_fNextSearch_ms = time + 1000;
	}
}

//! Behind something which really hides him: hide, come out at an edge, shoot, go back, come out somewhere else
class SLB_FightFromCover : SLB_Decision
{
	override float GetHighest() { return 70; }

	protected bool m_bOut;
	protected int m_iSide;
	protected int m_iBurntHits;			//!< So often he had to go back in there
	protected static const int BURNT_MAX = 2;
	protected int m_iBurnt = -2;		//!< The side where he was shot at
	protected float m_fStateEnd_ms;
	protected float m_fStateStart_ms;
	protected float m_fNextCheck_ms;
	protected int m_iEmptyLooks;		//!< Looks in a row without seeing anybody
	protected SLB_EArmPose m_eBlind;
	protected float m_fNextBlind_ms;

	protected static const float FRESH_S = 60;
	protected static const float CHECK_MS = 600;
	protected static const float PRE_FIRE_S = 30;
	protected static const float HEAD_DOWN_MAX_MS = 2500;
	protected static const float HEAD_DOWN_CLOSE_MS = 1200;	//!< Waiting for somebody who is coming only helps him
	protected static const float CLOSE = 20;
	protected static const float COVER_FIRE_S = 45;
	protected static const float FACE_TO_FACE = 5;	//!< Closer than that nobody turns his back
	protected float m_fBurstEnd_ms;		//!< Then he is back in before the answer comes
	protected float m_fFound_ms;		//!< Seen although he hides, since then
	protected bool m_bLong;				//!< This time he stays out longer, for the others

	override string GetName()
	{
		if (m_eBlind != SLB_EArmPose.NONE)
			return "BLIND FIRE";

		if (m_bOut)
			return "PEEK";

		return "HIDE";
	}

	//------------------------------------------------------------------------------------------------
	int GetEmptyLooks()
	{
		return m_iEmptyLooks;
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact || !m_Brain.IsAtCover() || contact.GetAge() > FRESH_S)
			return 0;

		if (!active)
			m_sReason = "in cover";

		return 70;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Body.Stop();
		m_iEmptyLooks = 0;
		m_iBurnt = -2;
		m_iBurntHits = 0;
		GoIn(SLB_Utils.GetTime(), Math.RandomFloat(200, 900), "arrived behind " + m_Brain.GetCover().m_sObject);
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		m_bOut = false;
		m_Body.m_fLean = 0;
		StopBlind();
	}

	//------------------------------------------------------------------------------------------------
	protected void StopBlind()
	{
		m_eBlind = SLB_EArmPose.NONE;
		m_Body.m_ePose = SLB_EArmPose.NONE;
	}

	//------------------------------------------------------------------------------------------------
	protected void GoIn(float time, float duration, string reason)
	{
		m_bOut = false;
		m_fStateStart_ms = time;
		m_fStateEnd_ms = time + duration * SLB_Experience.GetHide(m_Brain.GetExperience(), m_Knowledge.m_fSuppression);
		m_Body.m_fLean = 0;
		m_Body.m_eStance = m_Brain.GetCover().m_eHide;
		m_sReason = reason;
	}

	//------------------------------------------------------------------------------------------------
	protected static const float PEEK_MIN_MS = 1000;
	protected static const float PEEK_MAX_MS = 1900;
	protected static const float BURST_MIN_MS = 500;
	protected static const float BURST_MAX_MS = 1200;

	//------------------------------------------------------------------------------------------------
	protected bool GoOut(float time)
	{
		SLB_Cover cover = m_Brain.GetCover();
		array<int> sides = {};
		for (int side = -1; side <= 1; side++)
		{
			if (cover.HasSide(side) && side != m_iBurnt)
				sides.Insert(side);
		}

		// The only way out, somebody is waiting for him there. Not a third time.
		if (sides.IsEmpty() && m_iBurnt > -2 && m_iBurntHits >= BURNT_MAX && !m_Brain.HoldsPosition() && !m_Brain.IsLame())
		{
			m_iBurntHits = 0;
			m_Brain.LeaveCover("they have that edge under fire", true);
			return true;
		}

		if (sides.IsEmpty() && m_iBurnt > -2 && cover.HasSide(m_iBurnt))
			sides.Insert(m_iBurnt);

		if (sides.IsEmpty())
			return false;

		// Not twice at the same edge when there is another one
		int last = m_iSide;
		m_iSide = sides[Math.Min(Math.RandomInt(0, sides.Count()), sides.Count() - 1)];
		if (m_iSide == last && sides.Count() > 1 && Math.RandomFloat01() < 0.6)
			m_iSide = sides[Math.Min(Math.RandomInt(0, sides.Count()), sides.Count() - 1)];

		m_bOut = true;
		m_fBurstEnd_ms = 0;
		m_fStateStart_ms = time;
		m_bLong = m_Brain.GetSquad() && m_Gun.GetAmmoPart() > 0.4 && (m_Gun.IsMachineGun() || m_Brain.GetSquad().HasMovingMate(m_Brain));
		m_fStateEnd_ms = time + Math.RandomFloat(PEEK_MIN_MS, PEEK_MAX_MS);
		if (m_bLong)
			m_fStateEnd_ms = time + Math.RandomFloat(2200, 3600);

		m_Body.m_eStance = cover.GetStance(m_iSide);
		m_Body.m_fLean = m_iSide;
		m_sReason = "looks over the top";
		if (m_iSide < 0)
			m_sReason = "leans out left";
		else if (m_iSide > 0)
			m_sReason = "leans out right";

		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		SLB_Cover cover = m_Brain.GetCover();
		if (!contact || !cover)
			return;

		if (time > m_fNextCheck_ms)
		{
			m_fNextCheck_ms = time + CHECK_MS;

			// The enemy went around: this thing is no cover any more
			if (vector.Distance(contact.m_vPosition, cover.m_vThreat) > 1.5)
			{
				SLB_Cover again = SLB_Cover.JudgeEdge(cover.m_vPosition, contact.m_vPosition, m_Brain.GetEntity());
				if (again && (again.HasExit() || !cover.HasExit()))
				{
					m_Brain.TakeCover(again);
					m_Body.MoveTo(again.m_vPosition, EMovementType.RUN);
					cover = again;
				}
				else if (!SLB_Cover.StillHides(m_Brain.GetPosition(), contact.m_vPosition, m_Brain.GetEntity(), cover.m_eHide))
				{
					m_Brain.LeaveCover("the enemy moved, it does not hide him any more");
					return;
				}
			}
		}

		// Somebody who sees him gets aimed fire
		if (m_eBlind != SLB_EArmPose.NONE && contact && contact.m_bVisible)
			StopBlind();

		if (m_eBlind != SLB_EArmPose.NONE)
		{
			m_Gun.Shoot(contact.GetAimPoint(), true);
			if (time > m_fStateEnd_ms || m_Gun.GetAmmo() == 0)
			{
				m_Brain.Log(string.Format("blind fire over, %1 rounds, last wait '%2'", m_Gun.m_iBlindShots, m_Gun.m_sWait));
				StopBlind();
				GoIn(time, Math.RandomFloat(800, 1800), "back behind cover");
			}
			return;
		}

		bool shotAt = m_Knowledge.m_fShotAt_ms > m_fStateStart_ms;
		bool close = vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < CLOSE;
		if (m_bOut)
		{
			bool covers = m_Brain.GetSquad() && m_Gun.GetAmmoPart() > 0.4 && m_Brain.GetSquad().HasMovingMate(m_Brain);
			if (contact.m_bVisible)
			{
				m_iEmptyLooks = 0;
				m_sReason = "shoots at somebody he sees";
				m_Gun.Shoot(contact.GetAimPoint());
				if (m_fBurstEnd_ms == 0)
				{
					// The braver he is the longer he stays, but never until the other one has him
					m_fBurstEnd_ms = time + Math.RandomFloat(BURST_MIN_MS, BURST_MAX_MS) + 300 * m_Brain.m_fNerve;
					if (m_bLong)
						m_fBurstEnd_ms += 1200;
				}
			}
			else if (covers && contact.GetAge() < COVER_FIRE_S && !m_Gun.IsSlowEnough(contact) && time - m_fStateStart_ms > 500)
			{
				m_sReason = "covers his mate who moves";
				m_Gun.Shoot(m_Gun.GetSpread(contact));
			}
			else if (contact.GetAge() < PRE_FIRE_S && time - m_fStateStart_ms > 300 && time - m_fStateStart_ms < 2800 && m_iEmptyLooks < 4 && m_Gun.GetAmmoPart() > 0.3)
			{
				m_sReason = "pre-fires where somebody was";
				m_Gun.Shoot(contact.GetAimPoint());
			}
			else if (m_Gun.SlowFire(contact))
			{
				// He stays out until the round is away
				m_sReason = "slow fire at the place they want to take";
				m_fStateEnd_ms = Math.Max(m_fStateEnd_ms, time + 200);
			}
			else
			{
				m_Gun.Watch(contact.GetAimPoint());
			}

			// Within a few steps the first to stop shooting loses
			if (contact.m_bVisible && m_Gun.GetAmmo() > 0 && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < FACE_TO_FACE)
				return;

			if (m_Gun.GetAmmo() == 0)
			{
				GoIn(time, 600, "empty, back in");
			}
			else if (shotAt && time - m_fStateStart_ms > 250)
			{
				if (m_iBurnt != m_iSide)
					m_iBurntHits = 0;

				m_iBurnt = m_iSide;
				m_iBurntHits++;
				GoIn(time, Math.RandomFloat(700, 1700), "was shot at there");
			}
			else if (m_fBurstEnd_ms > 0 && time > m_fBurstEnd_ms)
			{
				GoIn(time, Math.RandomFloat(500, 1300), "a burst and back in");
			}
			else if (m_Knowledge.m_fSuppression > 0.9 && !contact.m_bVisible && !close && time - m_fStateStart_ms > 1200)
			{
				GoIn(time, Math.RandomFloat(1500, 3000), "too much fire");
			}
			else if (time > m_fStateEnd_ms)
			{
				if (!contact.m_bVisible)
				{
					m_iEmptyLooks++;
					GoIn(time, Math.RandomFloat(600, 1800), "saw nobody");
				}
				else if (time - m_fStateStart_ms > 8000)
				{
					GoIn(time, Math.RandomFloat(700, 1500), "changes his spot");
				}
			}
			return;
		}

		// He is being looked at anyway: hiding from somebody a few steps away gets him killed
		if (contact.m_bVisible)
		{
			m_sReason = "somebody is right there";
			m_Gun.Shoot(contact.GetAimPoint());

			// On the way back in he is still seen for a moment. Later than that this place does not hide him.
			if (m_fFound_ms == 0)
				m_fFound_ms = time;

			if (time - m_fFound_ms > 900 && time - m_fStateStart_ms > 900 && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) > FACE_TO_FACE)
			{
				m_fFound_ms = 0;
				m_Brain.LeaveCover("he is seen there, to a better place", true);
				return;
			}

			if (vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < 15 && m_Body.m_eStance == ECharacterStance.PRONE)
				m_Body.m_eStance = ECharacterStance.CROUCH;
			return;
		}

		m_fFound_ms = 0;
		m_Gun.Watch(contact.GetAimPoint());
		if (time < m_fStateEnd_ms && !(time - m_fStateStart_ms > 500 && m_Brain.GetSquad() && m_Brain.GetSquad().HasMovingMate(m_Brain)))
			return;

		bool pinned = m_Knowledge.m_fSuppression > 0.4 || m_Knowledge.IsShotAt(2.5);
		if ((pinned || !cover.HasExit() || contact.GetAge() < 8) && time > m_fNextBlind_ms && TryBlind(time, contact, pinned))
			return;

		float headDown = HEAD_DOWN_MAX_MS;
		if (close)
			headDown = HEAD_DOWN_CLOSE_MS;

		if ((m_Knowledge.IsShotAt(1.2) || m_Knowledge.m_fSuppression > 0.8) && time - m_fStateStart_ms < headDown)
		{
			m_sReason = "keeps his head down";
			m_fStateEnd_ms = time + 700;
			return;
		}

		if (GoOut(time))
			return;

		m_iEmptyLooks++;
		m_fStateEnd_ms = time + 1500;
		m_sReason = "cannot shoot from here";
		if (m_iEmptyLooks > 1)
			m_Brain.LeaveCover("hidden, but no use here", true);
	}

	//------------------------------------------------------------------------------------------------
	protected bool TryBlind(float time, notnull SLB_Contact contact, bool pinned)
	{
		float distance = vector.Distance(contact.m_vPosition, m_Brain.GetPosition());
		m_fNextBlind_ms = time + Math.RandomFloat(3000, 6000);
		if (distance < CLOSE)
			m_fNextBlind_ms = time + Math.RandomFloat(1500, 3000);

		float chance = 0.75;
		if (pinned)
			chance = 0.9;

		if (distance > 130 || (distance > 60 && !pinned) || distance < 3 || contact.GetAge() > PRE_FIRE_S || Math.RandomFloat01() > chance)
			return false;

		SLB_EArmPose pose = m_Brain.FindBlindPose(contact.GetAimPoint());
		if (pose == SLB_EArmPose.NONE)
			return false;

		m_eBlind = pose;
		m_Body.m_ePose = pose;
		m_fStateStart_ms = time;
		m_fStateEnd_ms = time + Math.RandomFloat(2300, 3400);
		m_sReason = "arms out, head in";
		return true;
	}
}

//! Nothing near to hide behind, or face to face
class SLB_FightInOpen : SLB_Decision
{
	override float GetHighest() { return 60; }

	protected float m_fNextStance_ms;

	protected static const float STANCE_HOLD_MS = 4000;	//!< Every change throws the aim off for a second
	protected static const float STANCE_CHECK_MS = 150;
	protected static const float HIDE_REACH = 6;
	protected float m_fStand_ms;		//!< So long he stands his ground
	protected float m_fNextStep_ms;
	protected int m_iStep;
	protected int m_iLean;
	protected vector m_vLastStand;

	protected static const int STEP_STAND = 0;
	protected static const int STEP_BACK = 1;
	protected static const int STEP_HIDDEN = 2;
	protected static const int STEP_OUT = 3;
	protected static const int STEP_ASIDE = 4;

	override string GetName()
	{
		return "FIGHT OPEN";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact)
			return 0;

		// Losing sight of him for a moment is no reason to do something else
		if (!contact.m_bVisible && !(m_Brain.IsInDanger() && contact.GetAge() < 6) && !(active && (contact.GetSeenAge() < 4 || (m_iStep != STEP_STAND && GetDuration() < 30))))
			return 0;

		if (active && m_iStep != STEP_STAND)
			return 60;

		m_sReason = "no cover near";
		if (vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < 9)
			m_sReason = "face to face";

		return 60;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Body.Stop();
		m_Body.m_fLean = 0;
		m_fNextStance_ms = 0;
		m_iStep = STEP_STAND;
		m_iLean = 0;
		m_fNextStep_ms = 0;
		m_fStand_ms = SLB_Utils.GetTime() + 600 + 1400 * m_Brain.m_fNerve;
	}

	//------------------------------------------------------------------------------------------------
	//! A burst, back out of his line with the weapon on the way he could come, and out again from another place.
	//! Nowhere to go: at least never stand still.
	protected void KeepMoving(float time, notnull SLB_Contact contact)
	{
		vector me = m_Brain.GetPosition();
		switch (m_iStep)
		{
			case STEP_BACK:
				if (!m_Brain.HasArrived() && !m_Brain.IsMoveFailing() && time < m_fNextStep_ms)
					return;

				m_Body.Stop();
				m_iStep = STEP_HIDDEN;
				m_sReason = "out of his line, weapon up";
				m_fNextStep_ms = time + Math.RandomFloat(700, 1400) + 600 * (1 - m_Brain.m_fNerve);
				return;

			case STEP_HIDDEN:
				if (time < m_fNextStep_ms || m_Brain.IsReloading())
					return;

				vector view;
				m_iLean = 0;
				if (m_Brain.FindLeanSpot(contact.GetAimPoint(), HIDE_REACH, view, m_iLean))
				{
					m_sReason = "goes to the edge to lean out";
					m_iStep = STEP_OUT;
					m_fNextStep_ms = time + 2500;
					m_Body.MoveTo(view, EMovementType.RUN);
					return;
				}

				m_iLean = 0;
				if (m_Brain.FindView(contact.m_vPosition, HIDE_REACH, m_vLastStand, view))
				{
					m_sReason = "comes out again from another place";
					m_iStep = STEP_OUT;
					m_fNextStep_ms = time + 2500;
					m_Body.MoveTo(view, EMovementType.RUN);
					return;
				}

				// No other place: around the same edge again
				m_sReason = "comes out again";
				m_iStep = STEP_OUT;
				m_fNextStep_ms = time + 2500;
				m_Body.MoveTo(m_vLastStand, EMovementType.RUN);
				return;

			case STEP_OUT:
				if (!contact.m_bVisible && !m_Brain.HasArrived() && !m_Brain.IsMoveFailing() && time < m_fNextStep_ms)
					return;

				m_Body.Stop();
				m_iStep = STEP_STAND;
				m_sReason = "fires a burst";
				m_Body.m_fLean = m_iLean;
				if (m_iLean != 0)
					m_sReason = "leans out and fires";

				m_fStand_ms = time + 600 + 1300 * m_Brain.m_fNerve;
				m_fNextStep_ms = 0;
				return;

			case STEP_ASIDE:
				if (!m_Brain.HasArrived() && !m_Brain.IsMoveFailing() && time < m_fNextStep_ms)
					return;

				m_Body.Stop();
				m_iStep = STEP_STAND;
				m_fStand_ms = time + 600;
				return;
		}

		if (time < m_fStand_ms || time < m_fNextStep_ms || m_Brain.HoldsPosition() || vector.Distance(contact.m_vPosition, me) > 25)
			return;

		vector place;
		m_vLastStand = me;
		m_iLean = 0;
		m_Body.m_fLean = 0;
		if (m_Brain.FindHidden(contact.m_vPosition, HIDE_REACH, place))
		{
			m_sReason = "steps out of his line, shooting";
			m_iStep = STEP_BACK;
			m_fNextStep_ms = time + 2500;
			m_Body.MoveTo(place, EMovementType.RUN);
			return;
		}

		m_fNextStep_ms = time + 1200;
		float side = 1.3;
		if (Math.RandomFloat01() < 0.5)
			side = -1.3;

		vector direction = SLB_Utils.DirectionXZ(me, contact.m_vPosition);
		if (!m_Brain.FindOnNavmesh(me + SLB_Utils.RightOf(direction) * side - direction * 0.4, 0.5, place))
			return;

		m_sReason = "steps aside, shooting";
		m_iStep = STEP_ASIDE;
		m_Body.MoveTo(place, EMovementType.WALK);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact)
			return;

		if (time > m_fNextStance_ms)
		{
			float distance = vector.Distance(contact.m_vPosition, m_Brain.GetPosition());
			ECharacterStance stance = ECharacterStance.CROUCH;
			if (distance < 12 && m_Body.m_eStance != ECharacterStance.PRONE)
				stance = ECharacterStance.STAND;
			else if (distance > 25 && m_Brain.SeesFromHeight(contact.GetAimPoint(), 0.4))
				stance = ECharacterStance.PRONE;

			// The same as before: the look over the ground is not needed in every frame
			m_fNextStance_ms = time + STANCE_CHECK_MS;
			if (stance != m_Body.m_eStance)
				m_fNextStance_ms = time + STANCE_HOLD_MS;

			m_Body.m_eStance = stance;
		}

		KeepMoving(time, contact);

		// Sees him, but a frame or a railing is in the way: fire through it rather than wait for his bullet
		if (contact.m_bVisible && m_Gun.m_sWait.StartsWith("something"))
			m_Gun.Force(700);

		// Out of sight for a second: not the same wall again, but every edge where he could come back
		if (!contact.m_bVisible && contact.GetSeenAge() > 1 && m_Gun.PreFire(contact, 20))
			return;

		if (!contact.m_bVisible && contact.GetSeenAge() > 1.5)
		{
			m_Gun.Watch(m_Brain.GetWatchPoint(contact));
			return;
		}

		m_Gun.Shoot(contact.GetAimPoint());
	}
}

//! Nobody shows himself any more: from cover to cover towards the last known place, then look there
class SLB_MoveUp : SLB_Decision
{
	override float GetHighest() { return 75; }

	protected ref SLB_Cover m_Next;
	protected bool m_bLastSteps;
	protected float m_fNextTry_ms;
	protected float m_fSpotSeen_ms;
	protected float m_fNextSpot_ms;
	protected bool m_bSeesSpot;
	protected float m_fNextGoal_ms;

	protected static const float QUIET_S = 7;
	protected static const float QUIET_INDOORS_S = 3;
	protected static const float PROGRESS = 4;
	protected static const float LAST_STEPS = 14;

	override string GetName()
	{
		if (m_bLastSteps)
			return "SEARCH";

		return "MOVE UP";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact || contact.m_bVisible || m_Brain.HoldsPosition())
			return 0;

		if (active)
		{
			if (m_Knowledge.IsShotAt(1) || GetDuration() > 25)
				return 0;

			if (!m_bLastSteps && m_Brain.HasArrived())
				return 0;

			return 75;
		}

		if (SLB_Utils.GetTime() < m_fNextTry_ms)
			return 0;

		float quiet = QUIET_S;
		if (SLB_Utils.IsIndoors(m_Brain.GetPosition()))
			quiet = QUIET_INDOORS_S;

		float calm = 0.2;
		if (quiet < QUIET_S)
			calm = 0.4 + 0.4 * m_Brain.m_fNerve;

		if (contact.GetQuietTime() < quiet || contact.m_bCanHurt || m_Knowledge.IsShotAt(quiet) || m_Knowledge.m_fSuppression > calm)
			return 0;

		if (quiet == QUIET_S && m_Brain.IsLame())
		{
			m_fNextTry_ms = SLB_Utils.GetTime() + 3000;
			return 0;
		}

		// He looks first, more than once
		if (m_Brain.IsAtCover() && m_Brain.GetFightFromCover().GetEmptyLooks() < 2)
			return 0;

		if (m_Brain.GetSquad() && !m_Brain.GetSquad().MayMoveUp(m_Brain))
		{
			m_fNextTry_ms = SLB_Utils.GetTime() + 700;
			return 0;
		}

		m_fNextTry_ms = SLB_Utils.GetTime() + 3000;
		float distance = vector.Distance(contact.m_vPosition, m_Brain.GetPosition());
		m_bLastSteps = false;
		m_Next = m_Brain.FindCover(contact.m_vPosition, PROGRESS, 0);
		if (m_Next)
		{
			m_sReason = string.Format("saw nobody for %1 s, next cover: %2", Math.Round(contact.GetQuietTime()), m_Next.m_sObject);
			return 75;
		}

		// Into a house only together
		if (m_Brain.GetSquad() && m_Brain.GetSquad().GetSoldiers().Count() > 1 && contact.IsIndoors())
			return 0;

		if (distance > LAST_STEPS && (m_Brain.IsAtCover() || contact.GetQuietTime() < 20))
			return 0;

		m_bLastSteps = true;
		m_sReason = "checks where somebody was";
		return 75;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_fSpotSeen_ms = 0;
		m_fNextSpot_ms = 0;
		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.STAND;
		if (m_bLastSteps)
		{
			m_Brain.LeaveCover("goes to look");
			return;
		}

		m_Brain.TakeCover(m_Next);
		m_Body.MoveTo(m_Next.m_vPosition, EMovementType.RUN);
		m_bOutside = !SLB_Utils.IsIndoors(m_Brain.GetPosition()) && !SLB_Utils.IsIndoors(m_Next.m_vPosition);
	}

	protected bool m_bOutside;
	protected static const float SPRINT_MIN = 2.5;	//!< [m]

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact)
			return;

		// With the weapon up he only walks. Across the open from cover to cover it is legs that keep him alive.
		if (!m_bLastSteps && m_bOutside && !contact.m_bVisible && vector.Distance(m_Next.m_vPosition, m_Brain.GetPosition()) > SPRINT_MIN)
		{
			m_Body.MoveTo(m_Next.m_vPosition, EMovementType.SPRINT);
			m_Gun.Down();
		}
		else if (!m_bLastSteps && !contact.m_bCanHurt && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) > 30 && vector.Distance(m_Next.m_vPosition, m_Brain.GetPosition()) > 5)
			m_Gun.Down();
		else
		{
			if (!m_Gun.PreFire(contact, 15))
				m_Gun.Watch(m_Brain.GetWatchPoint(contact));	// Weapon up, towards where somebody could come from
		}

		if (!m_bLastSteps)
		{
			if (m_Brain.IsMoveFailing())
				m_Brain.LeaveCover("cannot get there");
			return;
		}

		// Every new goal starts the search for a way again
		vector goal;
		if (time >= m_fNextGoal_ms || !m_Body.m_bMove)
		{
			m_fNextGoal_ms = time + 300;
			if (m_Brain.FindOnNavmesh(contact.m_vPosition, 3, goal))
				m_Body.MoveTo(goal, EMovementType.WALK);
		}

		float distance = vector.Distance(contact.m_vPosition, m_Brain.GetPosition());
		if (distance <= 12 && time >= m_fNextSpot_ms)
		{
			m_fNextSpot_ms = time + 100;
			m_bSeesSpot = m_Brain.SeesFromHeight(contact.m_vPosition + "0 0.9 0", SLB_Utils.EYE_HEIGHT_STAND);
		}

		if (distance > 12 || !m_bSeesSpot)
		{
			m_fSpotSeen_ms = 0;
			if (distance > 2 && !m_Brain.IsMoveFailing())
				return;
		}

		if (m_fSpotSeen_ms == 0)
			m_fSpotSeen_ms = time;

		if (time - m_fSpotSeen_ms < 1200)
			return;

		m_Brain.Log("nobody there any more");
		m_Knowledge.Forget(contact);
		m_Body.Stop();
	}
}

//! Nothing to do: watch
class SLB_Hold : SLB_Decision
{
	override float GetHighest() { return 10; }

	protected float m_fNextLook_ms;
	protected vector m_vLook;
	protected bool m_bAside;	//!< On the way out of a doorway
	protected float m_fAside_ms;

	override string GetName()
	{
		return "WATCH";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		m_sReason = "quiet";
		if (m_Brain.GetMain())
			m_sReason = "somebody is near, watches the way he could come";

		return 10;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Body.Stop();
		m_Body.m_fLean = 0;
		m_fNextLook_ms = 0;
		vector place;
		m_bAside = FindPlaceAside(place);
		if (!m_bAside)
			return;

		m_fAside_ms = SLB_Utils.GetTime();
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(place, EMovementType.RUN);
		m_Brain.Log("leaves the doorway");
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody watches from a doorway: beside it, behind the wall
	protected bool FindPlaceAside(out vector place)
	{
		vector me = m_Brain.GetPosition();
		vector center, axis;
		if (!SLB_Utils.FindDoorway(me, m_Brain.GetEntity(), center, axis))
			return false;

		// On the side away from the enemy
		vector right = SLB_Utils.RightOf(axis);
		SLB_Contact contact = m_Brain.GetMain();
		if ((contact && vector.Dot(axis, contact.m_vPosition - center) > 0) || (!contact && vector.Dot(axis, me - center) < 0))
			axis = -axis;

		for (int behind = 0; behind < 2; behind++)
		{
			float best = float.MAX;
			for (float lateral = 1.3; lateral < 3; lateral += 0.5)
			{
				for (int side = -1; side < 2; side += 2)
				{
					vector onNavmesh;
					float shift = side * lateral;
					if (!m_Brain.FindOnNavmesh(center + axis * 0.9 + right * shift, 0.4, onNavmesh) || Math.AbsFloat(onNavmesh[1] - me[1]) > 1.2)
						continue;

					// Nobody on the other side may see him through the door
					if (SLB_Utils.IsLineClear(center - axis * 1.5 + "0 1.2 0", onNavmesh + "0 1.2 0", m_Brain.GetEntity()))
						continue;

					float distance = vector.Distance(me, onNavmesh);
					if (distance >= best)
						continue;

					best = distance;
					place = onNavmesh;
				}
			}

			if (best < float.MAX)
				return true;

			axis = -axis;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (m_bAside && (vector.DistanceXZ(m_Brain.GetPosition(), m_Body.m_vMove) < 0.5 || time - m_fAside_ms > 5000))
		{
			m_bAside = false;
			m_Body.Stop();
		}

		if (!m_bAside)
			m_Body.m_eStance = ECharacterStance.CROUCH;

		if (time > m_fNextLook_ms)
		{
			m_fNextLook_ms = time + Math.RandomFloat(2500, 5000);
			if (contact)
				m_vLook = m_Brain.GetWatchPoint(contact);
			else
				m_vLook = m_Brain.FindOpenView(m_Brain.GetPosition() + SLB_Utils.RotateY(m_Brain.GetFacing(), Math.RandomFloat(-60, 60)) * 20);
		}

		float age = 12;
		if (m_Brain.IsStationary())
			age = 25;

		if (!contact || contact.GetAge() > age || !m_Gun.PreFire(contact, 20))
			m_Gun.Watch(m_vLook);
	}
}
