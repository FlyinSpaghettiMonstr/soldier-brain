//! A door, window or corner through which a suspected enemy can be reached
class SLB_Opening : Managed
{
	vector m_vPosition;		//!< On the floor, in the middle of the opening
	vector m_vOutward;		//!< Away from the enemy
	bool m_bDoor;			//!< People can walk through
	bool m_bOuter;			//!< From outside into the house, the enemy may be in another room
	float m_fScore;
	ref array<vector> m_aStack = {};	//!< Places beside the opening which the enemy cannot see, nearest first
	ref array<int> m_aSides = {};		//!< -1 or 1 for each place, seen from outside
}

enum SLB_ETaskType
{
	NONE,
	STACK,		//!< Stand beside a door and wait
	ASSAULT,	//!< Run into a room
	CLEAR,		//!< Look into a place with the weapon up
	HOLD		//!< Stay in the house and cover where somebody could come from
}

enum SLB_EBreachPhase
{
	NONE,
	SEARCH,		//!< Looking for a way in
	STACK,		//!< Lining up beside it
	FRAG,		//!< Grenade is thrown, everybody waits for the bang
	BLIND_FIRE,	//!< No grenade: the first man fires around the corner
	RUSH,
	SWEEP		//!< The room is clear, go through the rest of the building
}

enum SLB_EStairs
{
	NONE,
	THROW,	//!< One goes to where it flies past the railing
	GATHER,		//!< All of them to the bottom
	FRAG,
	CLIMB,		//!< Slowly, weapons at the top
	LOOK		//!< The first man looks over the edge
}

//! Room clearing of one group: stack up, frag or blind fire, rush in
class SLB_CloseCombat : Managed
{
	protected SLB_Squad m_Group;
	protected SLB_EBreachPhase m_ePhase;
	protected float m_fPhase_ms;
	protected float m_fNext_ms;
	protected vector m_vEnemy;
	protected SLB_Contact m_Contact;
	protected ref SLB_Opening m_Opening;
	protected int m_iDirection;
	protected vector m_vEye;
	protected int m_iDoors;
	protected int m_iRejected;
	protected bool m_bOutside;			//!< The group has to get into the house first
	protected ref array<SLB_Brain> m_aStack = {};
	protected SLB_Brain m_Thrower;
	protected ref array<SLB_Brain> m_aMovers = {};	//!< One right behind the other
	protected bool m_bStairs;
	protected SLB_Brain m_StairThrower;
	protected float m_fStairs_ms;
	protected SLB_EStairs m_eStairs;
	protected vector m_vFoot;
	protected bool m_bLooked;
	protected bool m_bLookFrag;
	protected int m_iStairLosses;
	protected vector m_vStuck;
	protected float m_fStuck_ms;

	protected static const float STAIR_GATHER_MS = 20000;
	protected static const float STAIR_TEAM_REACH = 15;	//!< Nobody waits for a man further away
	protected static const float STAIR_GOAL_MIN = 1.5;	//!< Not right above the foot, he would think that he is there
	protected vector m_vThrowSpot;
	protected ref array<SLB_Brain> m_aFiring = {};	//!< One on each side of the frame
	protected bool m_bFiring;
	protected static const float SPREAD_MAX = 3.3;
	protected static const float TO_FRAME_MS = 2000;
	protected ref array<ref SLB_Opening> m_aKnownDoors = {};	//!< Ways into the house they have used before
	protected int m_iKnownDoor;
	protected int m_iRushLost;		//!< Hit since they started to go in
	protected static const float SECOND_PAIR_MS = 1300;
	protected int m_iThrowTries;
	protected vector m_vPointWas;
	protected float m_fPointWas_ms;
	protected int m_iThrowSide;			//!< He has to go to this side of the door for it
	protected int m_iThrowFunnel;
	protected vector m_vNoThrowDoor;
	protected int m_iNoThrowSide;		//!< From this side of the door there is no arc
	protected float m_fRetarget_ms;
	protected int m_iThrowArcs;
	protected int m_iHeldBack;		//!< How often they waited at this door because somebody covers it
	protected static const int HELD_BACK_MAX = 3;
	protected static const float WATCHED_S = 2.5;
	protected static const float WATCHED_DISTANCE = 15;	//!< Down the whole hallway
	protected static const float FIGHT_INSIDE_MS = 30000;
	protected static const float STAIR_CLIMB_MS = 25000;
	protected static const float STAIR_STUCK_MS = 4000;
	protected static const float STAIR_LOOK_MS = 1300;
	protected static const float STAIR_PAUSE_MS = 7000;		//!< Back together, fill up, and again
	protected SLB_Brain m_Point;		//!< First man of the pair which moves
	protected bool m_bThrown;
	protected float m_fOpened_ms;
	protected float m_fStep_ms;
	protected vector m_vThrowTarget;
	protected vector m_vThrowReturn;
	protected int m_iRushed;
	protected int m_iThrowStep;			//!< Next place to try in the search for a throwing position
	protected bool m_bThrowSpotFound;
	protected SLB_Brain m_Peeker;
	protected bool m_bPeeked;
	protected bool m_bPeekSaw;
	protected float m_fPeek_ms;
	protected float m_fLook_ms;
	protected float m_fBlocked_ms;		//!< Since when an enemy holds the door
	protected vector m_vPeekReturn;
	protected bool m_bThrowRejected;
	protected bool m_bCleared;
	protected ref array<vector> m_aSweep = {};	//!< Places in the building nobody has looked at yet
	protected int m_iSwept;
	protected float m_fNextHold_ms;
	protected float m_fNextSweep_ms;
	protected float m_fNextLook_ms;
	protected float m_fNextStairView_ms;
	protected SLB_PostSet m_House;				//!< The house they are clearing
	protected bool m_bHouseDone;
	protected bool m_bRoom;						//!< This entrance is a door inside the house
	protected vector m_vGoal;
	protected vector m_vEntry;					//!< Just behind the entrance of the house
	protected ref array<vector> m_aSeen = {};
	protected ref array<IEntity> m_aDoors = {};
	protected ref array<IEntity> m_aTriedDoors = {};
	protected int m_iRefused;			//!< How often in a row there were not enough men

	protected static const float START_DISTANCE = 45;
	protected vector m_vWayGoal;
	protected float m_fWayTime_ms;
	protected static const float SUSPECT_AGE_S = 60;
	protected static const float SUSPECT_DISTANCE = 10;
	protected static const float HOLD_INTERVAL_MS = 700;
	protected static const float HOLD_DISTANCE = 4;
	protected static const float HOLD_SPACING = 1.2;
	protected static const int HOLD_CHOICES_MAX = 12;
	protected static const float RESUME_MS = 3500;
	protected static const float CONTACT_AGE_MAX_S = 45;
	protected static const float CONTACT_RADIUS_MAX = 7;
	protected static const float SEEN_S = 1.5;
	protected static const int DIRECTIONS = 16;
	protected static const int SEARCH_TRACES_PER_STEP = 150;
	protected static const float VIEW_HEIGHT = 1.2;
	protected static const float DOOR_DISTANCE = 9;
	protected static const float HOUSE_DISTANCE = 16;
	protected static const float DOOR_HALF_WIDTH = 0.45;
	protected static const float FIRST_ROOM_DEPTH = 2.5;
	protected static const float ROOM_SIZE_MAX = 12;
	protected static const float STEP = 0.15;
	protected static const float HALF_WIDTH_MAX = 0.95;
	protected static const float CEILING_MAX = 6;
	protected static const int STACK_MAX = 4;
	protected static const float STACK_TIME_MS = 30000;
	protected static const float STACK_READY_MS = 1200;
	protected static const float ROOM_STACK_TIME_MS = 3800;
	protected static const float STACK_SPACING = 0.75;
	protected static const float STACK_ARRIVED = 1.3;
	protected static const float THROW_TIME_MS = 9000;
	protected float m_fNextWaitLog_ms;
	protected static const float FUSE_MS = 5000;
	protected static const float FUSE_MIN_MS = 1000;
	protected static const float FUSE_MAX_MS = 7000;
	protected static const int THROW_STEPS = 37;
	protected static const int TEAM_INSIDE = 4;
	protected static const int RUSH_MIN = 2;			//!< Nobody storms a room alone
	protected static const float EMPTY_VIEW_DISTANCE = 8;
	protected static const float EMPTY_SEEN_S = 2;
	protected static const float CLEAR_TIME_MS = 3000;
	protected static const float CLEAR_SEEN_S = 10;
	protected static const float ALL_IN_MS = 7500;
	protected static const float FOLLOW_DISTANCE = 1.8;
	protected static const float CLEAR_COOLDOWN_MS = 2500;
	protected static const float SWEEP_SPACING = 2.5;
	protected static const float SWEEP_VIEW = 9;
	protected static const float SWEEP_ARRIVED = 1.5;
	protected static const float SWEEP_STEP_MS = 8000;
	protected static const float DOOR_TIME_MS = 1000;
	protected static const float BLOCKED_TIME_MS = 12000;
	protected static const float STEP_TIME_MS = 6000;
	protected static const float BLIND_TIME_MS = 3000;
	protected static const float PEEK_STEP_MS = 4500;		//!< To the frame and out
	protected static const float PEEK_LOOK_MS = 1500;
	protected static const float PEEK_FIRE_MS = 2500;
	protected static const float PEEK_LEAN = 0.4;
	protected static const float RUSH_TIME_MS = 9000;
	protected static const float COOLDOWN_MS = 12000;
	protected static const float SEARCH_FAILED_MS = 8000;
	protected static const float DANGER_DISTANCE = 5;

	bool m_bHurry;		//!< A search was cut short, the squad calls again soon and not after the whole interval
	protected ref array<IEntity> m_aOuterDoors = {};
	protected int m_iOuterDoor;
	protected bool m_bOuterDoors;		//!< The doors around the house are collected
	protected ref SLB_Opening m_NearRoom;
	protected static const int OUTER_DOORS_MS = 3;

	//------------------------------------------------------------------------------------------------
	void SLB_CloseCombat(notnull SLB_Squad group)
	{
		m_Group = group;
	}

	//------------------------------------------------------------------------------------------------
	void Update(float time)
	{
		m_bHurry = false;
		if (time > m_fNextHold_ms)
		{
			m_fNextHold_ms = time + HOLD_INTERVAL_MS;
			UpdateHolding(time);
		}

		if (m_ePhase == SLB_EBreachPhase.NONE)
		{
			if (time < m_fRegroupEnd_ms)
				KeepTopBusy(time);

			if (time > m_fNext_ms)
				TryStart(time);

			if (m_ePhase == SLB_EBreachPhase.NONE && time > m_fNextSweep_ms)
				ResumeSweep(time);
			return;
		}

		for (int i = m_aStack.Count() - 1; i >= 0; i--)
		{
			if (m_aStack[i] && SLB_Utils.IsAlive(m_aStack[i].GetEntity()))
				continue;

			m_aStack.RemoveOrdered(i);
			if (m_eStairs != SLB_EStairs.NONE && !m_aStack.IsEmpty())
			{
				if (!OnStairLoss(time))
					return;

				continue;
			}

			CoverCasualty(i);
			if (m_ePhase == SLB_EBreachPhase.RUSH)
				m_iRushLost++;

			// Waiting there costs the next one: go in now
			if (m_ePhase == SLB_EBreachPhase.STACK)
			{
				if (!m_Opening || !m_Opening.m_bDoor || m_aStack.Count() < RUSH_MIN)
				{
					Stop(time, "somebody was hit at the entrance");
					return;
				}

				// No more looks around the frame: a grenade or a burst, and in
				m_Group.Log("somebody was hit at the entrance, a grenade and the others go in");
				if (m_fOpened_ms == 0)
				{
					OpenDoor();
					m_fOpened_ms = time;
				}

				m_bPeeked = true;
				m_bThrowRejected = false;
				m_fPhase_ms = Math.Min(m_fPhase_ms, time - STACK_TIME_MS - 1);
			}

			// The others move up, nobody may be forgotten outside
			if (i < m_iRushed)
				m_iRushed--;
		}

		if (m_ePhase != SLB_EBreachPhase.SEARCH && m_aStack.IsEmpty())
		{
			Stop(time, "nobody left");
			return;
		}

		// Losses at the door: do not send the last man in alone
		if (m_ePhase != SLB_EBreachPhase.SEARCH && m_ePhase != SLB_EBreachPhase.RUSH && m_Opening && m_Opening.m_bDoor && m_aStack.Count() < RUSH_MIN)
		{
			Stop(time, "not enough men left to go in");
			return;
		}

		float elapsed = time - m_fPhase_ms;
		switch (m_ePhase)
		{
			case SLB_EBreachPhase.SEARCH:		Search(time); break;
			case SLB_EBreachPhase.STACK:		UpdateStack(time, elapsed); break;
			case SLB_EBreachPhase.FRAG:			UpdateFrag(time, elapsed); break;
			case SLB_EBreachPhase.BLIND_FIRE:
			{
				if (!m_bFiring)
				{
					bool ready = true;
					foreach (SLB_Brain man : m_aFiring)
					{
						if (man && vector.DistanceXZ(man.GetPosition(), man.GetPostPosition()) > 0.4)
							ready = false;
					}

					if (ready || elapsed > TO_FRAME_MS)
						FireAroundFrame(time);
				}
				else if (elapsed > BLIND_TIME_MS)
					StartRush(time);
				break;
			}
			case SLB_EBreachPhase.RUSH:			UpdateRush(time, elapsed); break;
			case SLB_EBreachPhase.SWEEP:		UpdateSweep(time); break;
		}
	}

	//------------------------------------------------------------------------------------------------
	void Stop(float time, string reason)
	{
		if (m_ePhase == SLB_EBreachPhase.NONE)
			return;

		if (m_ePhase != SLB_EBreachPhase.SEARCH)
			m_Group.Log("room clearing ends: " + reason);

		bool entered;
		foreach (SLB_Brain man : m_aStack)
		{
			if (man && (m_ePhase == SLB_EBreachPhase.RUSH || m_ePhase == SLB_EBreachPhase.SWEEP) && SLB_Utils.IsIndoors(man.GetPosition()))
				entered = true;
		}

		vector firstRoom;
		if (m_Opening)
			firstRoom = m_Opening.m_vPosition - m_Opening.m_vOutward * 1.8;

		foreach (SLB_Brain soldier : m_aStack)
		{
			if (!soldier)
				continue;

			m_Group.Log(string.Format("%1 is %2 m from the enemy position, indoors %3", soldier.GetName(), Math.Round(vector.Distance(soldier.GetPosition(), m_vEnemy)), SLB_Utils.IsIndoors(soldier.GetPosition())));
			soldier.CancelThrow();
			soldier.EndTask();

			// Who is still in the doorway goes to those who are in, and does not walk off to another door
			if (entered && firstRoom != vector.Zero && !SLB_Utils.IsIndoors(soldier.GetPosition()))
				soldier.Hold(firstRoom, m_vEnemy + "0 1.1 0");
		}

		m_aStack.Clear();
		m_aMovers.Clear();
		m_StairThrower = null;
		m_eStairs = SLB_EStairs.NONE;
		m_Opening = null;
		m_Contact = null;
		m_Thrower = null;
		m_ePhase = SLB_EBreachPhase.NONE;
		m_fNext_ms = time + COOLDOWN_MS;

		// Keep going while the enemy is off balance
		if (m_bCleared)
			m_fNext_ms = time + CLEAR_COOLDOWN_MS;

		m_bCleared = false;
		m_iRushed = 0;

		// Whoever is in the house keeps a job
		m_fNextSweep_ms = time + RESUME_MS;
		m_fNextHold_ms = time + HOLD_INTERVAL_MS;
		UpdateHolding(time);
		if (CountHolding() >= RUSH_MIN)
			m_fNext_ms = Math.Min(m_fNext_ms, time + CLEAR_COOLDOWN_MS);
	}

	//------------------------------------------------------------------------------------------------
	protected int CountHolding()
	{
		int count;
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (soldier.IsHolding())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody walks around on his own in a house with enemies: cover a door or the stairs until the group goes on
	protected void UpdateHolding(float time)
	{
		if (m_Group.IsStationary())
			return;

		// Alone there is nobody to wait for
		int fit;
		foreach (SLB_Brain member : m_Group.GetSoldiers())
		{
			if (member.IsFit())
				fit++;
		}

		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (!soldier.IsHolding() && soldier.GetTask() != SLB_ETaskType.NONE)
				continue;

			vector position = soldier.GetPosition();
			bool needed = SLB_Utils.IsAlive(soldier.GetEntity()) && (m_Group.IsEnemyHouse(position) || IsUnfinished(position)) && (soldier.IsHolding() || SLB_Utils.IsIndoors(position));
			// On his way in
			if (soldier.IsHolding() && m_House && !m_bHouseDone && vector.Distance(soldier.GetPostPosition(), m_vEntry) < 1)
				needed = true;

			if (fit < RUSH_MIN)
				needed = false;

			if (soldier.IsHolding() && !needed)
				soldier.EndTask();

			if (soldier.IsHolding() || !needed)
				continue;

			vector place, watch;
			FindHoldPlace(soldier, place, watch);
			soldier.Hold(place, watch);
			m_Group.Log(string.Format("%1 holds in the house at %2, watching %3", soldier.GetName(), place, watch));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Near, not in the line of the known enemies, and not on top of a friend.
	//! He watches the visible place which is nearest to the enemy: that is where somebody would come from.
	protected void FindHoldPlace(notnull SLB_Brain soldier, out vector place, out vector watch)
	{
		place = soldier.GetPosition();
		SLB_Contact nearest;
		float nearestDistance = float.MAX;
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			float distance = vector.Distance(contact.m_vPosition, place);
			if (distance > nearestDistance || IsKnownDead(contact))
				continue;

			nearestDistance = distance;
			nearest = contact;
		}

		vector enemy = m_vEnemy;
		if (nearest)
			enemy = nearest.m_vPosition;

		watch = enemy + "0 1.1 0";
		SLB_PostSet building = m_Group.FindBuildingAt(place);
		if (!building)
			return;

		array<vector> choices = {};
		choices.Insert(place);
		foreach (vector candidate : building.m_aPlaces)
		{
			if (choices.Count() < HOLD_CHOICES_MAX && vector.Distance(candidate, soldier.GetPosition()) < HOLD_DISTANCE && SLB_Utils.IsLineClear(soldier.GetPosition() + "0 1.2 0", candidate + "0 1.2 0", soldier.GetEntity()))
				choices.Insert(candidate);
		}

		float best = float.MAX;
		foreach (vector choice : choices)
		{
			float score = vector.Distance(choice, soldier.GetPosition());
			if (SLB_Utils.IsLineClear(enemy + "0 1.2 0", choice + "0 1.2 0", soldier.GetEntity()))
				score += 3;

			foreach (SLB_Brain other : m_Group.GetSoldiers())
			{
				if (other == soldier)
					continue;

				vector taken = other.GetPosition();
				if (other.IsHolding())
					taken = other.GetPostPosition();

				if (vector.Distance(taken, choice) < HOLD_SPACING)
					score += 4;
			}

			if (score >= best)
				continue;

			best = score;
			place = choice;
		}

		float watchDistance = float.MAX;
		foreach (vector visible : building.m_aPlaces)
		{
			float distance = GetWalkingDistance(visible, enemy);
			if (distance >= watchDistance || vector.Distance(visible, place) < 1.5 || !SLB_Utils.IsLineClear(place + "0 1.5 0", visible + "0 1.1 0", soldier.GetEntity()))
				continue;

			watchDistance = distance;
			watch = visible + "0 1.1 0";
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The house is not done and too few are in there: those outside come in, silence is no reason to stop
	protected void CallInside()
	{
		if (!m_House || m_bHouseDone || m_vEntry == vector.Zero || m_Group.GetSoldiers().Count() < RUSH_MIN)
			return;

		int inside = CountHolding();
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (inside >= TEAM_INSIDE || !soldier.CanJoinStack() || soldier.IsHolding() || vector.Distance(soldier.GetPosition(), m_vEntry) > START_DISTANCE)
				continue;

			soldier.Hold(m_vEntry, m_vEnemy + "0 1.1 0");
			inside++;
			m_Group.Log(soldier.GetName() + " comes in, the house is not done");
		}
	}

	protected static const int SWEEP_MAX = 6;
	protected static const int COVER_OUTSIDE = 1;	//!< So many stay out there and watch the house

	//------------------------------------------------------------------------------------------------
	//! The first ones are in and it goes on: nobody stands below the windows and listens
	protected void Reinforce()
	{
		if (!m_House || m_vEntry == vector.Zero)
			return;

		// Those who have come in since
		foreach (SLB_Brain inside : m_Group.GetSoldiers())
		{
			if (m_aStack.Count() < SWEEP_MAX && !m_aStack.Contains(inside) && inside.IsHolding() && inside.CanJoinStack() && m_Group.FindBuildingAt(inside.GetPosition()) == m_House)
			{
				m_aStack.Insert(inside);
				m_Group.Log(inside.GetName() + " joins those who clear the house");
			}
		}

		int count = m_aStack.Count();
		array<SLB_Brain> outside = {};
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (m_aStack.Contains(soldier) || !soldier.IsFit())
				continue;

			if (soldier.IsHolding())
				count++;
			else if (soldier.CanJoinStack() && !soldier.IsReloading() && vector.Distance(soldier.GetPosition(), m_vEntry) < START_DISTANCE)
				outside.Insert(soldier);
		}

		for (int i = COVER_OUTSIDE; i < outside.Count() && count < SWEEP_MAX; i++)
		{
			outside[i].Hold(m_vEntry, m_vEntry + "0 1.1 0");
			count++;
			m_Group.Log(outside[i].GetName() + " follows them into the house");
		}
	}

	//------------------------------------------------------------------------------------------------
	//! No door to stack up at: go on from room to room with those who are inside
	protected void ResumeSweep(float time)
	{
		m_fNextSweep_ms = time + RESUME_MS;
		if (CountHolding() < TEAM_INSIDE)
			CallInside();

		if (CountHolding() < RUSH_MIN)
			return;

		string left;
		m_aStack.Clear();
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (soldier.IsHolding() && soldier.CanJoinStack() && m_aStack.Count() < STACK_MAX)
				m_aStack.Insert(soldier);
			else if (soldier.IsHolding())
				left += string.Format(" %1 suppression %2 throwing %3", soldier.GetName(), soldier.GetKnowledge().m_fSuppression, soldier.IsThrowing());
		}

		if (m_aStack.IsEmpty())
		{
			LogSweepWaits(time, "nobody can join:" + left);
			return;
		}

		// Whoever stands on the doorstep does not know which house it is
		m_vEnemy = m_aStack[0].GetPosition();
		foreach (SLB_Brain man : m_aStack)
		{
			if (!m_Group.FindBuildingAt(man.GetPosition()))
				continue;

			m_vEnemy = man.GetPosition();
			break;
		}

		if (StartSweep(time))
			return;

		LogSweepWaits(time, string.Format("%1 men, building known %2, places left %3, done %4,", m_aStack.Count(), m_Group.FindBuildingAt(m_vEnemy) != null, m_aSweep.Count(), m_bHouseDone) + left);
		m_aStack.Clear();
	}

	protected float m_fNextIdleLog_ms;

	//------------------------------------------------------------------------------------------------
	protected void LogSweepWaits(float time, string text)
	{
		if (time < m_fNextIdleLog_ms)
			return;

		m_fNextIdleLog_ms = time + 10000;
		m_Group.Log("the sweep does not go on: " + text);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetPhase(SLB_EBreachPhase phase, float time)
	{
		m_ePhase = phase;
		m_fOpened_ms = 0;
		m_iDoorTries = 0;
		if (phase == SLB_EBreachPhase.STACK)
		{
			m_Thrower = null;
			m_iThrowStep = 0;
			if (m_Opening && vector.Distance(m_vNoThrowDoor, m_Opening.m_vPosition) > 0.5)
			{
				m_vNoThrowDoor = m_Opening.m_vPosition;
				m_iNoThrowSide = 0;
			}

			m_iThrowTries = 0;
			m_iThrowSide = 0;
			m_bThrowSpotFound = false;
			m_bThrowRejected = false;
			m_Peeker = null;
			m_bPeeked = false;
			m_bPeekSaw = false;
			m_fLook_ms = 0;
			m_fBlocked_ms = 0;
		}

		m_fPhase_ms = time;
		m_Group.Log("room clearing: " + typename.EnumToString(SLB_EBreachPhase, phase));
	}

	//------------------------------------------------------------------------------------------------
	//! Is somebody hiding in a building near us?
	protected void TryStart(float time)
	{
		m_fNext_ms = time + 1000;
		if (m_Group.IsStationary() || m_Group.IsHolding() || m_Group.GetSoldiers().Count() < 2)
			return;

		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (contact.GetAge() > CONTACT_AGE_MAX_S || contact.m_fRadius > CONTACT_RADIUS_MAX || contact.WasSeenWithin(SEEN_S))
				continue;

			if (!IsNear(contact.m_vPosition) || !contact.IsIndoors())
				continue;

			// Coming over open ground: the house waits until enough of them are there
			if (m_Group.IsAttacking() && !HasEnoughNear(contact.m_vPosition))
				continue;

			// They are in there: room after room, floor after floor, not straight to where he was heard
			if (CountHolding() > 0 && IsUnfinished(contact.m_vPosition))
				continue;

			m_Contact = contact;
			m_bRoom = false;
			m_vEnemy = contact.m_vPosition;
			m_Opening = null;
			m_iDirection = 0;
			m_iRejected = 0;
			m_bOuterDoors = false;

			// One man in the entrance does not make a team in the house
			int inside;
			foreach (SLB_Brain soldier : m_Group.GetSoldiers())
			{
				if (SLB_Utils.IsIndoors(soldier.GetPosition()) && vector.Distance(soldier.GetPosition(), m_vEnemy) < HOUSE_DISTANCE)
					inside++;
			}

			m_bOutside = inside == 0;

			m_ePhase = SLB_EBreachPhase.SEARCH;
			m_fPhase_ms = time;
			return;
		}
	}

	protected float m_fNearSince_ms;
	protected float m_fNearLast_ms;
	protected static const float NEAR_WAIT_MS = 12000;

	//------------------------------------------------------------------------------------------------
	protected bool HasEnoughNear(vector position)
	{
		int near;
		int fit;
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (!soldier.IsFit())
				continue;

			fit++;
			if (vector.Distance(soldier.GetPosition(), position) < START_DISTANCE)
				near++;
		}

		// Two or three are enough when the rest takes its time
		float time = SLB_Utils.GetTime();
		if (near < Math.Min(fit, 2) || time - m_fNearLast_ms > 4000)
			m_fNearSince_ms = time;

		m_fNearLast_ms = time;
		if (near >= Math.Min(fit, 2) && time - m_fNearSince_ms > NEAR_WAIT_MS)
			return true;

		return near >= Math.Min(fit, Math.Max(2, Math.Ceil(0.45 * fit)));
	}

	//------------------------------------------------------------------------------------------------
	//! Under the roof of a porch both sides of a door look like indoors. The street is where one can look further.
	protected int CountOpenSides(vector position)
	{
		int count;
		for (int i = 0; i < 16; i++)
		{
			if (SLB_Utils.GetClearDistance(position, SLB_Utils.RotateY(vector.Forward, 22.5 * i), 9) > 8.5)
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsNear(vector position)
	{
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (vector.Distance(soldier.GetPosition(), position) < START_DISTANCE)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Look from the enemy outwards: where the walls come close on both sides there is a door, a window or a corridor
	protected void Search(float time)
	{
		vector eye = m_vEnemy;
		eye[1] = SLB_Utils.FindSurfaceBelow(m_vEnemy + "0 0.8 0", m_vEnemy[1] - 3) + VIEW_HEIGHT;
		int start = SLB_Utils.GetTraceCount();
		while (m_iDirection < DIRECTIONS && SLB_Utils.GetTraceCount() - start < SEARCH_TRACES_PER_STEP)
		{
			SearchDirection(eye, SLB_Utils.RotateY(vector.Forward, m_iDirection * 360.0 / DIRECTIONS));
			m_iDirection++;
		}

		if (m_iDirection < DIRECTIONS)
			return;

		// Which way leads in on foot takes a few seconds to find out
		SLB_WalkMap walk;
		vector outside;
		if (m_bOutside)
		{
			float nearest = float.MAX;
			SLB_Brain guide;
			foreach (SLB_Brain soldier : m_Group.GetSoldiers())
			{
				float away = vector.Distance(soldier.GetPosition(), m_vEnemy);
				if (away >= nearest || SLB_Utils.IsIndoors(soldier.GetPosition()))
					continue;

				nearest = away;
				guide = soldier;
			}

			if (guide)
			{
				outside = guide.GetPosition();
				walk = SLB_WalkMap.Find(outside, m_vEnemy);
				if (walk && !walk.m_bDone)
					walk.Build(guide.GetPathfinding());

				if ((!walk || !walk.m_bDone) && time - m_fPhase_ms < 8000)
					return;
			}
		}

		// Closed doors look like walls from the inside
		m_vEye = eye;
		m_iDoors = 0;
		if (m_bOutside)
		{
			// The door of the house comes first, whatever room he is in
			if (!RateOuterDoors())
			{
				m_bHurry = true;
				return;
			}

			SLB_Opening nearRoom = m_NearRoom;
			m_NearRoom = null;
			if (!m_Opening && nearRoom && !SLB_Utils.IsIndoors(nearRoom.m_vPosition + nearRoom.m_vOutward * 1.3 + "0 0.1 0"))
				m_Opening = nearRoom;

			// The way on foot beats what only looks like a way in
			vector entrance, outward;
			if (walk && walk.FindEntrance(outside, m_vEnemy, entrance, outward) && !IsStuckDoor(entrance))
			{
				SLB_Opening looked = m_Opening;
				m_Opening = null;
				RateOpening(entrance + Vector(0, VIEW_HEIGHT, 0), outward, true);
				m_Group.Log(string.Format("the way in on foot leads through %1, outwards %2, place to line up %3", entrance, outward, m_Opening != null));
				if (m_Opening)
					m_Opening.m_bOuter = true;
				else
					m_Opening = looked;
			}
			else
			{
				m_Group.Log(string.Format("no way in on foot known to %1 from %2, map %3", m_vEnemy, outside, walk != null));
			}
		}

		if (!m_bOutside)
			GetGame().GetWorld().QueryEntitiesBySphere(m_vEnemy, DOOR_DISTANCE, OnClosedDoorCandidate, null, EQueryEntitiesFlags.ALL);

		// From where he is believed to be no door is in sight: a door they know already, each time the next one
		if (!m_Opening && m_bOutside)
		{
			for (int i = 0; i < m_aKnownDoors.Count(); i++)
			{
				m_iKnownDoor++;
				if (m_iKnownDoor >= m_aKnownDoors.Count())
					m_iKnownDoor = 0;

				if (vector.Distance(m_aKnownDoors[m_iKnownDoor].m_vPosition, m_vEnemy) > HOUSE_DISTANCE)
					continue;

				m_Opening = m_aKnownDoors[m_iKnownDoor];
				m_Group.Log(string.Format("they go back to the door at %1", m_Opening.m_vPosition));
				break;
			}
		}

		if (!m_Opening)
		{
			m_ePhase = SLB_EBreachPhase.NONE;
			m_fNext_ms = time + SEARCH_FAILED_MS;
			m_Group.Log(string.Format("room clearing: no way in found, %1 closed doors, %2 openings without a place to stack up", m_iDoors, m_iRejected));
			return;
		}

		AssignStack(time);
	}

	//------------------------------------------------------------------------------------------------
	protected void SearchDirection(vector eye, vector direction)
	{
		float clear = SLB_Utils.GetClearDistance(eye, direction, ROOM_SIZE_MAX);
		if (clear < 2)
			return;

		vector side = SLB_Utils.RightOf(direction);
		bool wasNarrow;
		for (float distance = 1; distance < clear - 0.7; distance += STEP)
		{
			vector point = eye + direction * distance;
			bool narrow = SLB_Utils.GetClearDistance(point, side, HALF_WIDTH_MAX) < HALF_WIDTH_MAX && SLB_Utils.GetClearDistance(point, -side, HALF_WIDTH_MAX) < HALF_WIDTH_MAX;
			if (narrow)
			{
				wasNarrow = true;
				continue;
			}

			// The first wide place behind a narrow one is where the others can line up
			if (!wasNarrow)
				continue;

			wasNarrow = false;
			AddOpening(point - direction * STEP, direction);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnClosedDoorCandidate(IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		if (!door || door.IsOpen())
			return true;

		vector min, max;
		entity.GetWorldBounds(min, max);
		vector size = max - min;
		if (size[1] < 1.6 || size[1] > 3 || Math.AbsFloat(min[1] - m_vEnemy[1]) > 1.5)
			return true;

		m_iDoors++;
		vector center = (min + max) * 0.5;
		center[1] = min[1] + VIEW_HEIGHT;
		vector outward = door.GetDoorNormal();
		outward[1] = 0;
		if (outward.LengthSq() < 0.01)
			return true;

		outward.Normalize();
		if (vector.Dot(center - m_vEye, outward) < 0)
			outward = -outward;

		RateOpening(center, outward, true);
		return true;
	}

	protected static const float DOOR_HEIGHT = 4;

	//------------------------------------------------------------------------------------------------
	//! A block of flats has dozens of doors, and each of them takes up to a hundred traces: some in each call
	//! \return true when all of them are rated
	protected bool RateOuterDoors()
	{
		if (!m_bOuterDoors)
		{
			m_bOuterDoors = true;
			m_iOuterDoor = 0;
			m_aOuterDoors.Clear();
			m_NearRoom = m_Opening;
			m_Opening = null;
			GetGame().GetWorld().QueryEntitiesBySphere(m_vEnemy, HOUSE_DISTANCE, OnOuterDoorFound, null, EQueryEntitiesFlags.ALL);
		}

		int since = System.GetTickCount();
		while (m_iOuterDoor < m_aOuterDoors.Count())
		{
			if (System.GetTickCount(since) >= OUTER_DOORS_MS)
				return false;

			IEntity entity = m_aOuterDoors[m_iOuterDoor];
			m_iOuterDoor++;
			if (entity)
				OnOuterDoorCandidate(entity);
		}

		m_bOuterDoors = false;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnOuterDoorFound(IEntity entity)
	{
		if (entity.FindComponent(BaseDoorComponent))
			m_aOuterDoors.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A door with the house on one side and the street on the other, open or closed
	protected bool OnOuterDoorCandidate(IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		if (!door)
			return true;

		vector min, max;
		entity.GetWorldBounds(min, max);
		vector size = max - min;
		if (size[1] < 1.6 || size[1] > 3)
			return true;

		// Balconies floors above everybody: no way in from here, and there are dozens of them
		bool near;
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (Math.AbsFloat(soldier.GetPosition()[1] - min[1]) < DOOR_HEIGHT)
				near = true;
		}

		if (!near)
			return true;

		vector normal = door.GetDoorNormal();
		normal[1] = 0;
		if (normal.LengthSq() < 0.01)
			return true;

		normal.Normalize();
		vector center = (min + max) * 0.5;
		center[1] = min[1] + VIEW_HEIGHT;
		if (door.IsOpen())
		{
			// The leaf has swung away: the opening is beside the hinges
			vector hinge = door.GetDoorPivotPointWS();
			hinge[1] = center[1];
			vector along = SLB_Utils.RightOf(normal) * DOOR_HALF_WIDTH;
			center = hinge + along;
			if (!SLB_Utils.IsLineClear(center - normal * 0.8, center + normal * 0.8))
				center = hinge - along;
		}

		vector floor = center - Vector(0, VIEW_HEIGHT - 0.1, 0);
		bool front = SLB_Utils.IsIndoors(floor + normal * 1.3);
		bool back = SLB_Utils.IsIndoors(floor - normal * 1.3);
		if (front == back)
		{
			int openFront = CountOpenSides(center + normal * 1.3);
			int openBack = CountOpenSides(center - normal * 1.3);
			if (Math.AbsInt(openFront - openBack) < 4)
				return true;

			front = openFront < openBack;
			m_Group.Log(string.Format("door under a roof at %1, open sides %2 and %3", center, openFront, openBack));
		}

		vector outward = normal;
		if (front)
			outward = -normal;

		// A door between two rooms, and what looks like the street is seen through a window
		if (!IsWalkable(center - Vector(0, VIEW_HEIGHT, 0), outward))
			return true;

		m_Group.Log(string.Format("door of the house at %1, outwards %2", center, outward));

		SLB_Opening before = m_Opening;
		RateOpening(center, outward, true);
		if (m_Opening && m_Opening != before)
			m_Opening.m_bOuter = true;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void AddOpening(vector position, vector outward)
	{
		vector side = SLB_Utils.RightOf(outward);
		position = position + side * 0.5 * (SLB_Utils.GetClearDistance(position, side, HALF_WIDTH_MAX) - SLB_Utils.GetClearDistance(position, -side, HALF_WIDTH_MAX));

		vector low = position - Vector(0, VIEW_HEIGHT - 0.45, 0);
		RateOpening(position, outward, SLB_Utils.IsLineClear(low - outward * 0.6, low + outward * 0.6) && IsWalkable(position - Vector(0, VIEW_HEIGHT, 0), outward));
	}

	//------------------------------------------------------------------------------------------------
	//! Free down to the feet, and the ground outside is not a floor deeper
	protected bool IsWalkable(vector floor, vector outward)
	{
		vector low = floor + "0 0.35 0";
		if (!SLB_Utils.IsLineClear(low - outward * 0.3, low + outward * 1.2))
			return false;

		return !SLB_Utils.IsLineClear(low + outward * 1.1, low + outward * 1.1 - "0 1.3 0");
	}

	//------------------------------------------------------------------------------------------------
	protected void RateOpening(vector position, vector outward, bool isDoor)
	{
		SLB_Opening opening = new SLB_Opening();
		opening.m_bDoor = isDoor;
		opening.m_vPosition = position - Vector(0, VIEW_HEIGHT, 0);
		opening.m_vOutward = outward;

		// Not where a friend was hit a moment ago
		vector danger;
		if (m_Group.GetDanger(danger) && vector.Distance(danger, opening.m_vPosition) < DANGER_DISTANCE)
		{
			m_iRejected++;
			return;
		}

		float distance = float.MAX;
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			// Whoever is on the inner side would have to run past the enemy first
			vector offset = soldier.GetPosition() - opening.m_vPosition;
			float soldierDistance = offset.Length();
			if (vector.Dot(offset, outward) < 0)
				soldierDistance += 25;

			distance = Math.Min(distance, soldierDistance);
		}

		opening.m_fScore = -distance;
		if (!opening.m_bDoor)
			opening.m_fScore -= 30;

		if (IsStuckDoor(opening.m_vPosition))
			opening.m_fScore -= 200;

		if (m_Opening && m_Opening.m_fScore >= opening.m_fScore)
			return;

		FindStackPoints(opening, opening.m_vPosition - outward * 2 + Vector(0, VIEW_HEIGHT, 0));
		if (opening.m_aStack.IsEmpty())
		{
			m_iRejected++;
			return;
		}

		m_Opening = opening;
	}

	//------------------------------------------------------------------------------------------------
	protected void FindStackPoints(notnull SLB_Opening opening, vector eye)
	{
		AIPathfindingComponent pathfinding = m_Group.GetSoldiers()[0].GetPathfinding();
		vector side = SLB_Utils.RightOf(-opening.m_vOutward);

		// First the places which no window overlooks. Only when those are too few the others as well.
		FindWindowsAbove(opening);
		FillStackPoints(opening, eye, pathfinding, side);
		if (!m_aWindowEyes.IsEmpty() && opening.m_aStack.Count() < 3)
		{
			m_aWindowEyes.Clear();
			FillStackPoints(opening, eye, pathfinding, side);
		}

		m_aWindowEyes.Clear();
	}

	protected ref array<vector> m_aWindowEyes = {};		//!< Whoever leans out there looks down on them
	protected static const int WINDOWS_MAX = 6;
	protected static const float WINDOW_NEAR = 12;

	//------------------------------------------------------------------------------------------------
	protected void FindWindowsAbove(notnull SLB_Opening opening)
	{
		m_aWindowEyes.Clear();
		if (!opening.m_bDoor || !m_bOutside)
			return;

		SLB_PostSet house = m_Group.FindBuildingAt(opening.m_vPosition - opening.m_vOutward * 2);
		if (!house)
			return;

		foreach (SLB_Post post : house.m_aPosts)
		{
			// Only those on this side, and nobody shoots straight down along his own wall
			if (!post.m_bHasParapet || vector.Dot(post.m_vDirection, opening.m_vOutward) < 0.3 || vector.Distance(post.m_vPosition, opening.m_vPosition) > WINDOW_NEAR)
				continue;

			m_aWindowEyes.Insert(post.m_vPosition + post.m_vDirection * 0.5 + Vector(0, VIEW_HEIGHT, 0));
			if (m_aWindowEyes.Count() >= WINDOWS_MAX)
				return;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsOverlooked(vector head)
	{
		foreach (vector window : m_aWindowEyes)
		{
			if (SLB_Utils.IsLineClear(window, head))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void FillStackPoints(notnull SLB_Opening opening, vector eye, AIPathfindingComponent pathfinding, vector side)
	{
		for (int line = 0; line < 3; line++)
		{
			for (int row = 0; row < 3; row++)
			{
				for (int sign = -1; sign <= 1; sign += 2)
				{
					if (opening.m_aStack.Count() < STACK_MAX)
						AddStackPoint(opening, eye, pathfinding, side, sign, 1.0 + 0.9 * row, 0.7 + line);
				}
			}
		}

		// A high foundation: they wait on the ground beside the steps
		if (!opening.m_bDoor || opening.m_aStack.Count() > 1)
			return;

		for (int away = 0; away < 4; away++)
		{
			for (int beside = 0; beside < 5; beside++)
			{
				for (int hand = -1; hand <= 1; hand += 2)
				{
					if (opening.m_aStack.Count() < STACK_MAX)
						AddStackPoint(opening, eye, pathfinding, side, hand, 1.2 + 0.9 * beside, 0.8 + 1.1 * away, true);
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Can he be seen through the doorway from the middle of the room or the hallway behind it?
	protected static bool IsInFunnel(notnull SLB_Opening opening, vector point)
	{
		if (!opening.m_bDoor)
			return false;

		vector offset = point - opening.m_vPosition;
		float back = vector.Dot(offset, opening.m_vOutward);
		float lateral = Math.AbsFloat(vector.Dot(offset, SLB_Utils.RightOf(opening.m_vOutward)));
		return lateral < FUNNEL_HALF * (1 + Math.Max(0, back) / FUNNEL_DEPTH) + FUNNEL_BODY;
	}

	protected static const float FUNNEL_HALF = 0.5;
	protected static const float FUNNEL_DEPTH = 3;
	protected static const float FUNNEL_BODY = 0.15;

	//------------------------------------------------------------------------------------------------
	//! Beside the frame, where only the arms with the weapon reach into the opening
	protected bool FindFireSpot(notnull SLB_Brain soldier, int side, out vector spot, out vector target)
	{
		vector right = SLB_Utils.RightOf(-m_Opening.m_vOutward);
		vector middle = m_Opening.m_vPosition - m_Opening.m_vOutward * 1.5 + "0 1.1 0";
		array<vector> targets = {};
		targets.Insert(GetBlindTarget(side));
		targets.Insert(middle - right * (side * 1.6));
		targets.Insert(middle - right * (side * 0.8));
		int off, blocked, funnel;
		AIPathfindingComponent pathfinding = soldier.GetPathfinding();
		for (float lateral = 0.75; lateral < 1.9; lateral += 0.12)
		{
			for (float back = 0.4; back < 1; back += 0.15)
			{
				vector point = m_Opening.m_vPosition + m_Opening.m_vOutward * back + right * (side * lateral);
				vector onNavmesh = point;
				if (pathfinding && !pathfinding.GetClosestPositionOnNavmesh(point, "0.35 1.6 0.35", onNavmesh))
				{
					off++;
					continue;
				}

				if (Math.AbsFloat(onNavmesh[1] - m_Opening.m_vPosition[1]) > 1.4 || IsInFunnel(m_Opening, onNavmesh))
				{
					funnel++;
					continue;
				}

				bool open;
				foreach (vector place : targets)
				{
					if (!open && SLB_Utils.IsLineClear(onNavmesh + "0 1.45 0" - right * (side * ARM_REACH), place, soldier.GetEntity()))
					{
						target = place;
						open = true;
					}
				}

				if (!open)
				{
					blocked++;
					continue;
				}

				spot = onNavmesh;
				return true;
			}
		}

		m_Group.Log(string.Format("beside the frame, side %1: %2 places nobody can stand, %3 in the opening or too low, %4 with the frame in the way", side, off, funnel, blocked));
		return false;
	}

	protected static const float ARM_REACH = 0.55;

	//------------------------------------------------------------------------------------------------
	protected void AddStackPoint(notnull SLB_Opening opening, vector eye, AIPathfindingComponent pathfinding, vector side, int sign, float lateral, float back, bool below = false)
	{
		vector point = opening.m_vPosition + opening.m_vOutward * back + side * (sign * lateral);
		vector onNavmesh = point;
		if (pathfinding && !pathfinding.GetClosestPositionOnNavmesh(point, "0.4 2.4 0.4", onNavmesh))
			return;

		// Below the porch he would have to walk around it first
		// but against the wall beside the steps is better than on them in the doorway
		float height = Math.AbsFloat(onNavmesh[1] - opening.m_vPosition[1]);
		if (!below && opening.m_bDoor && height > 0.3 + 0.4 * back && (lateral < 1.2 || height > 1.6))
			return;

		if (IsInFunnel(opening, onNavmesh))
			return;

		foreach (vector other : opening.m_aStack)
		{
			if (vector.Distance(other, onNavmesh) < STACK_SPACING)
				return;
		}

		// Protected by the wall and in reach of the friends
		vector head = onNavmesh + Vector(0, VIEW_HEIGHT, 0);
		if (SLB_Utils.IsLineClear(eye, head) || IsSeenByOthers(head) || IsOverlooked(head))
			return;

		// Beside the steps on the ground, not on the other side of a wall
		if (below)
		{
			vector outside = opening.m_vPosition + opening.m_vOutward * 0.8 + Vector(0, VIEW_HEIGHT, 0);
			vector above = Vector(head[0], Math.Max(outside[1], head[1]), head[2]);
			if (!SLB_Utils.IsLineClear(outside, above) || !SLB_Utils.IsLineClear(above, head))
				return;
		}

		if (!below && !SLB_Utils.IsLineClear(opening.m_vPosition + opening.m_vOutward * 0.7 + Vector(0, VIEW_HEIGHT, 0), head))
			return;

		opening.m_aStack.Insert(onNavmesh);
		opening.m_aSides.Insert(sign);
	}

	//------------------------------------------------------------------------------------------------
	//! Beside the door, where the splinters do not come through it
	//! \return false when there is no such place, or he is already there
	bool FindFragShelter(notnull SLB_Brain soldier, vector grenade, out vector place)
	{
		if (!m_Opening || !IsNearBlast(soldier.GetPosition(), grenade))
			return false;

		float sign = GetSide(soldier);
		vector side = SLB_Utils.RightOf(-m_Opening.m_vOutward) * sign;
		for (float lateral = 1; lateral < 5; lateral += 0.35)
		{
			for (float back = 0.5; back < 2; back += 0.5)
			{
				vector point = m_Opening.m_vPosition + m_Opening.m_vOutward * back + side * lateral;
				vector onNavmesh;
				if (!soldier.GetPathfinding() || !soldier.GetPathfinding().GetClosestPositionOnNavmesh(point, "0.3 0.8 0.3", onNavmesh) || IsNearBlast(onNavmesh, grenade))
					continue;

				bool free = true;
				foreach (SLB_Brain other : m_aStack)
				{
					if (other && other != soldier && vector.Distance(other.GetPosition(), onNavmesh) < 0.7)
						free = false;
				}

				if (!free)
					continue;

				place = onNavmesh;
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	bool IsInBlast(vector position, vector grenade)
	{
		return SLB_GrenadeWatch.IsOpenTo(grenade, position);
	}

	//------------------------------------------------------------------------------------------------
	//! It never lies exactly where it was aimed at
	protected bool IsNearBlast(vector position, vector grenade)
	{
		if (IsInBlast(position, grenade))
			return true;

		vector right = SLB_Utils.RightOf(m_Opening.m_vOutward);
		return IsInBlast(position, grenade + right * 1.2) || IsInBlast(position, grenade - right * 1.2);
	}

	//------------------------------------------------------------------------------------------------
	//! The wall protects from the man in the room, but his friends next door may look at the same place
	protected bool IsSeenByOthers(vector head)
	{
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (contact == m_Contact || contact.GetAge() > CONTACT_AGE_MAX_S || contact.m_fRadius > CONTACT_RADIUS_MAX || IsKnownDead(contact))
				continue;

			if (SLB_Utils.IsLineClear(contact.m_vPosition + Vector(0, VIEW_HEIGHT, 0), head))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! How many enemies are believed to be in or around that room
	protected int CountEnemies()
	{
		int count;
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (vector.Distance(contact.m_vPosition, m_vEnemy) < ROOM_SIZE_MAX && !IsKnownDead(contact))
				count++;
		}

		return Math.Max(1, count);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody was noticed there not long ago, he may stand in the corner which cannot be seen from the door
	protected bool IsSuspectedInRoom()
	{
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (contact.GetAge() < SUSPECT_AGE_S && !IsKnownDead(contact) && Math.AbsFloat(contact.m_vPosition[1] - m_Opening.m_vPosition[1]) < 1.8 && vector.Distance(contact.m_vPosition, m_Opening.m_vPosition) < SUSPECT_DISTANCE)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Near this place somebody goes in or out
	bool IsInStack(SLB_Brain soldier)
	{
		return m_aStack.Contains(soldier);
	}

	//------------------------------------------------------------------------------------------------
	//! Dead, and somebody saw it
	protected bool IsKnownDead(notnull SLB_Contact contact)
	{
		return contact.WasSeenWithin(CLEAR_SEEN_S) && !SLB_Utils.IsAlive(contact.m_Enemy);
	}

	//------------------------------------------------------------------------------------------------
	//! Follow what the group learned since the search for a way in
	protected void UpdateEnemyPosition()
	{
		// Not through a wall into the next room
		if (m_Opening && m_Opening.m_bOuter && m_Contact && !SLB_Utils.IsLineClear(m_Opening.m_vPosition + Vector(0, VIEW_HEIGHT, 0), m_Contact.m_vPosition + "0 0.9 0", m_Contact.m_Enemy))
			return;

		if (m_Contact && !IsKnownDead(m_Contact) && vector.Distance(m_Contact.m_vPosition, m_vEnemy) < 0.5 * ROOM_SIZE_MAX)
			m_vEnemy = m_Contact.m_vPosition;
	}

	//------------------------------------------------------------------------------------------------
	//! They stand in the room and look at the place where he should be
	protected void ForgetEmptyPlaces()
	{
		array<ref SLB_Contact> contacts = m_Group.GetContacts();
		for (int i = contacts.Count() - 1; i >= 0; i--)
		{
			SLB_Contact contact = contacts[i];
			if (contact.WasSeenWithin(EMPTY_SEEN_S) || contact.GetAge() < EMPTY_SEEN_S || vector.Distance(contact.m_vPosition, m_vEnemy) > ROOM_SIZE_MAX)
				continue;

			foreach (SLB_Brain soldier : m_aStack)
			{
				vector eye = soldier.GetPosition() + "0 1.5 0";
				if (vector.Distance(eye, contact.m_vPosition) > EMPTY_VIEW_DISTANCE || !SLB_Utils.IsLineClear(eye, contact.m_vPosition + "0 0.9 0", soldier.GetEntity()))
					continue;

				m_Group.Log(string.Format("%1 sees that nobody is at %2", soldier.GetName(), contact.m_vPosition));
				m_Group.ForgetContact(contact);
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AssignStack(float time)
	{
		array<SLB_Brain> candidates = {};
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (soldier.CanJoinStack() && vector.Distance(soldier.GetPosition(), m_Opening.m_vPosition) < START_DISTANCE)
				candidates.Insert(soldier);
		}

		// Somebody has to keep the building under fire
		int count = Math.Min(Math.Min(STACK_MAX, m_Opening.m_aStack.Count()), candidates.Count());
		if (candidates.Count() > 3)
			count = Math.Min(count, candidates.Count() - 1);

		// Without a grenade it takes as many men as there are enemies. Waiting outside under fire is worse, so they ask for less each time.
		int needed = 1;
		if (m_Opening.m_bDoor)
		{
			needed = RUSH_MIN;
			bool hasGrenade;
			foreach (SLB_Brain candidate : candidates)
			{
				if (candidate.HasGrenade())
					hasGrenade = true;
			}

			if (!hasGrenade)
				needed = Math.Min(STACK_MAX, Math.Max(RUSH_MIN, CountEnemies() - m_iRefused));
		}

		if (count < needed)
		{
			m_iRefused++;
			m_Group.Log(string.Format("room clearing: %1 men are not enough, %2 needed", count, needed));
			m_ePhase = SLB_EBreachPhase.NONE;
			m_fNext_ms = time + SEARCH_FAILED_MS;
			return;
		}

		m_iRefused = 0;
		m_iHeldBack = 0;
		if (m_Opening.m_bDoor && m_Opening.m_bOuter && m_bOutside)
		{
			bool known;
			foreach (SLB_Opening door : m_aKnownDoors)
			{
				if (vector.Distance(door.m_vPosition, m_Opening.m_vPosition) < 1)
					known = true;
			}

			if (!known)
				m_aKnownDoors.Insert(m_Opening);
		}

		if (m_Opening.m_bOuter)
			m_vEnemy = m_Opening.m_vPosition - m_Opening.m_vOutward * FIRST_ROOM_DEPTH;

		m_aStack.Clear();
		for (int i = 0; i < count; i++)
		{
			SLB_Brain best;
			float bestScore = float.MAX;
			foreach (SLB_Brain soldier : candidates)
			{
				float score = vector.Distance(soldier.GetPosition(), m_Opening.m_aStack[i]);

				// The man at the door needs a grenade
				if (i == 0 && !soldier.HasGrenade())
					score += 30;

				// Those who are in the house already
				if (!m_bOutside && !soldier.IsHolding())
					score += 15;

				if (score < bestScore)
				{
					best = soldier;
					bestScore = score;
				}
			}

			candidates.RemoveItem(best);
			m_aStack.Insert(best);
			best.StartTask(SLB_ETaskType.STACK, m_Opening.m_aStack[i], m_Opening.m_vPosition);
		}

		m_aStack[0].Call(ECommunicationType.REPORT_MOVING);
		SetPhase(SLB_EBreachPhase.STACK, time);
		m_Group.Log(string.Format("%1 men stack up at %2, door %3, outer %4, enemy believed at %5", count, m_Opening.m_vPosition, m_Opening.m_bDoor, m_Opening.m_bOuter, m_vEnemy));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStack(float time, float elapsed)
	{
		// For the door of the house it does not matter in which room he is
		if (m_Contact && m_Contact.WasSeenWithin(1) && vector.Distance(m_Contact.m_vPosition, m_vEnemy) > HOUSE_DISTANCE && !(m_Opening.m_bOuter && m_Contact.IsIndoors()))
		{
			Stop(time, "the enemy is somewhere else");
			return;
		}

		// He looks at the place where they want to line up
		bool blocked;
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (m_fOpened_ms == 0 && contact.WasSeenWithin(SEEN_S) && !IsKnownDead(contact) && vector.Distance(contact.m_vPosition, m_Opening.m_vPosition) < DANGER_DISTANCE
				&& SLB_Utils.IsLineClear(contact.m_vPosition + Vector(0, VIEW_HEIGHT, 0), m_Opening.m_aStack[0] + Vector(0, VIEW_HEIGHT, 0), contact.m_Enemy))
			{
				// They see him as well and shoot. Only when that takes too long this is the wrong door.
				if (m_fBlocked_ms == 0)
					m_fBlocked_ms = time;

				if (time - m_fBlocked_ms > BLOCKED_TIME_MS)
				{
					Stop(time, "an enemy holds the entrance");
					return;
				}

				blocked = true;
			}
		}

		if (blocked)
		{
			m_fPhase_ms = Math.Max(m_fPhase_ms, time - STACK_TIME_MS * 0.5);
			return;
		}

		int arrived;
		foreach (SLB_Brain soldier : m_aStack)
		{
			if (vector.DistanceXZ(soldier.GetPosition(), soldier.GetPostPosition()) < STACK_ARRIVED)
				arrived++;
		}

		bool late = elapsed > STACK_TIME_MS;

		// In a narrow hallway not everybody finds a place beside the door
		if (m_bRoom && arrived > 0 && elapsed > ROOM_STACK_TIME_MS)
			late = true;

		if (late && arrived == 0)
		{
			Stop(time, "the stack did not get to the door");
			return;
		}

		if (elapsed < STACK_READY_MS || (arrived < m_aStack.Count() && !late))
			return;

		if (m_fOpened_ms == 0)
		{
			foreach (SLB_Brain member : m_aStack)
			{
				if (!late && member.IsReloading())
					return;
			}

			OpenDoor();
			m_fOpened_ms = time;
			return;
		}

		// The door has to swing out of the way first
		if (time - m_fOpened_ms < DOOR_TIME_MS)
			return;

		// Ajar is not open: nobody gets through, and a grenade comes back
		if (m_Opening && m_Opening.m_bDoor && !IsDoorFree())
		{
			if (m_iDoorTries < DOOR_TRIES)
			{
				m_iDoorTries++;
				PushDoor();
				m_fOpened_ms = time;
				return;
			}

			// Another way in, if there is one. If not, they come back to this one.
			if (m_Opening.m_bOuter && !IsStuckDoor(m_Opening.m_vPosition))
			{
				m_aStuckDoors.Insert(m_Opening.m_vPosition);
				Stop(time, "the door is jammed, they look for another way in");
				m_fNext_ms = time + 300;
				return;
			}

			if (!m_bThrowRejected)
				m_Group.Log("the door does not open far enough, no grenade through it");

			m_bThrowRejected = true;
		}

		// The last one from here missed: not again
		foreach (vector missed : m_aMissed)
		{
			if (m_Opening && vector.Distance(missed, m_Opening.m_vPosition) < 1)
				m_bThrowRejected = true;
		}

		// They know that he is right behind it: the grenade goes first, not a head
		if (!m_bPeeked && !m_Peeker && IsKnownBehindDoor())
		{
			m_Group.Log("somebody is known to be in there, the grenade goes first");
			m_bPeeked = true;
		}

		if (!m_bPeeked && !UpdatePeek(time))
			return;

		// Not one for every empty room
		if (m_bRoom && !m_bPeekSaw && !IsSuspectedInRoom())
			m_bThrowRejected = true;

		if (!m_Thrower && !m_bThrowRejected)
			m_Thrower = FindThrower();

		if (m_Thrower && !m_bThrowSpotFound)
		{
			vector spot;
			if (!SearchThrowSpot(m_Thrower, spot))
			{
				// Goes on in the next step
				if (m_iThrowStep < THROW_STEPS && SLB_Utils.IsAlive(m_Thrower.GetEntity()))
				{
					m_bHurry = true;
					return;
				}

				m_Group.Log(string.Format("no grenade: %1 places in the opening, %2 with an arc but own men in its reach, rest without an arc or a place to stand", m_iThrowFunnel, m_iThrowArcs));
				m_iThrowFunnel = 0;
				m_iThrowArcs = 0;

				// Somebody on the other side of the door may have a free arc
				int side = GetSide(m_Thrower);
				m_Thrower = null;
				if (m_iNoThrowSide == 0)
				{
					m_iNoThrowSide = side;
					m_iThrowStep = 0;
					m_Thrower = FindThrower();
					if (!m_Thrower)
					{
						// Nobody over there has one: he runs across himself, low chance to be hit in half a second
						m_iNoThrowSide = 0;
						m_Thrower = FindThrower();
						m_iNoThrowSide = side;
						m_iThrowSide = -side;
						m_iThrowStep = 1;
					}

					if (m_Thrower)
					{
						m_Group.Log(string.Format("no throw from side %1, %2 tries it from the other side", side, m_Thrower.GetName()));
						return;
					}
				}

				m_bThrowRejected = true;
			}
			else
			{
				m_bThrowSpotFound = true;
				m_vThrowReturn = m_Thrower.GetPostPosition();
				m_vThrowSpot = spot;
				m_fStep_ms = time;
				if (vector.DistanceXZ(spot, m_Thrower.GetPosition()) > 0.1)
				{
					foreach (SLB_Brain mate : m_aStack)
					{
						if (mate != m_Thrower && vector.DistanceXZ(mate.GetPosition(), spot) < 0.9)
							mate.StartTask(SLB_ETaskType.STACK, m_vThrowReturn, m_vEnemy);
					}

					m_Thrower.StartTask(SLB_ETaskType.STACK, spot, m_vEnemy);
				}

				m_iThrowFunnel = 0;
				m_iThrowArcs = 0;
				m_Group.Log(string.Format("%1 throws from %2 m beside the middle, %3 m lower", m_Thrower.GetName(), vector.DistanceXZ(spot, m_Opening.m_vPosition), m_Opening.m_vPosition[1] - spot[1]));
			}
		}

		if (m_Thrower)
		{
			SLB_EArmPose pose = GetPose(GetSide(m_Thrower));
			// The way was checked from that spot: a throw on the way there loses it again
			bool atSpot = vector.DistanceXZ(m_Thrower.GetPosition(), m_vThrowSpot) < 0.35 || (m_Thrower.HasArrived() && !IsInFunnel(m_Opening, m_Thrower.GetPosition()));
			// Somebody else was quicker: that one is enough
			if (m_Group.CountGrenades(m_vThrowTarget, 8, m_Thrower) > 0)
				return;

			if (m_Group.HadBangNear(m_vThrowTarget, 7, 3))
			{
				m_Group.Log("a grenade went off in there already, no second one");
				StartRush(time, true);
				return;
			}

			if (atSpot && m_Thrower.CanThrow(m_vThrowTarget, pose))
			{
				m_bThrown = false;
				m_Thrower.ThrowGrenade(m_vThrowTarget, pose);
				m_Group.Log(string.Format("%1 frags the room at %2", m_Thrower.GetName(), m_vThrowTarget));
				SetPhase(SLB_EBreachPhase.FRAG, time);
				return;
			}

			// He never stands exactly on his spot: another place to aim at, from where he really is
			if (atSpot && time - m_fRetarget_ms > 500)
			{
				m_fRetarget_ms = time;
				vector place;
				array<SLB_Brain> himself = {};
				himself.Insert(m_Thrower);
				vector stands = m_Thrower.GetPosition();
				if (!IsInFunnel(m_Opening, stands) && FindThrowTarget(m_Thrower, stands, GetSide(m_Thrower), place) && m_Group.IsGrenadeSafe(place, himself)
					&& (vector.Distance(stands, place) > 9 || !SLB_Utils.IsLineClear(stands + "0 1 0", place + "0 0.3 0", m_Thrower.GetEntity())))
				{
					m_Group.Log(string.Format("%1 aims at %2 instead, from where he stands", m_Thrower.GetName(), place));
					m_vThrowTarget = place;
				}
			}

			// From there it does not work: the next place, not the end of it
			if (atSpot && time - m_fStep_ms > 2200 && m_iThrowStep < THROW_STEPS && m_iThrowTries < 3)
			{
				m_iThrowTries++;
				m_bThrowSpotFound = false;
				m_iThrowStep = Math.Max(m_iThrowStep, 1);
				m_Group.Log(string.Format("%1 has no clear throw there, looks for the next place", m_Thrower.GetName()));
				return;
			}

			if (time - m_fStep_ms < STEP_TIME_MS)
				return;

			m_Group.Log(string.Format("no grenade: %1 is %2 m from his place, height %3 m, arc free %4, arc free without the others %5", m_Thrower.GetName(), vector.DistanceXZ(m_Thrower.GetPosition(), m_vThrowSpot), m_Thrower.GetPosition()[1] - m_vThrowSpot[1], m_Thrower.CanThrow(m_vThrowTarget, pose), m_Thrower.CanThrowFrom(m_Thrower.GetPosition(), m_vThrowTarget, pose, true)));
			m_Thrower.StartTask(SLB_ETaskType.STACK, m_vThrowReturn, m_vEnemy);
			m_Thrower = null;
		}

		// He has looked: no need to shoot at walls first
		if (m_Peeker && !m_bPeekSaw && !IsSuspectedInRoom())
			StartRush(time);
		else
			StartBlindFire(time);
	}

	//------------------------------------------------------------------------------------------------
	//! The first man leans around the frame with the weapon up, before anybody goes in
	//! \return true when it is done
	protected bool IsKnownBehindDoor()
	{
		bool grenade;
		foreach (SLB_Brain man : m_aStack)
		{
			if (man.HasGrenade())
				grenade = true;
		}

		if (!grenade)
			return false;

		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (!IsKnownDead(contact) && contact.GetAge() < 60 && contact.m_fRadius < 6 && vector.Distance(contact.m_vPosition, m_Opening.m_vPosition) < 9 && Math.AbsFloat(contact.m_vPosition[1] - m_Opening.m_vPosition[1]) < 1.5
				&& vector.Dot(contact.m_vPosition - m_Opening.m_vPosition, m_Opening.m_vOutward) < 0)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool UpdatePeek(float time)
	{
		if (!m_Peeker)
		{
			// Whoever is nearest, the others may still be on their way
			foreach (int number, SLB_Brain man : m_aStack)
			{
				if (vector.Distance(man.GetPosition(), m_Opening.m_vPosition) < vector.Distance(m_aStack[0].GetPosition(), m_Opening.m_vPosition))
					m_aStack.SwapItems(0, number);
			}

			SLB_Brain first = m_aStack[0];
			vector spot, target;
			int side = GetSide(first);
			if (!FindPeekSpot(first, side, spot, target))
			{
				m_Group.Log("nobody can look into the room from the frame");
				m_bPeeked = true;
				return true;
			}

			m_Peeker = first;
			m_vPeekReturn = first.GetPostPosition();
			m_fPeek_ms = time;
			first.LookIntoRoom(spot, -side, target);
			m_Group.Log(string.Format("%1 steps to the door frame, %2 m", first.GetName(), vector.DistanceXZ(first.GetPosition(), spot)));
			return false;
		}

		if (m_fLook_ms == 0)
		{
			if (m_Peeker.IsLeaningOut() || time - m_fPeek_ms > PEEK_STEP_MS)
			{
				m_fLook_ms = time;
				m_Group.Log(string.Format("%1 looks into the room, leaning %2", m_Peeker.GetName(), m_Peeker.IsLeaningOut()));
			}

			return false;
		}

		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (!contact.WasSeenWithin(0.7) || IsKnownDead(contact) || vector.Distance(contact.m_vPosition, m_vEnemy) > ROOM_SIZE_MAX)
				continue;

			if (!m_bPeekSaw)
				m_Group.Log(m_Peeker.GetName() + " sees somebody in the room");

			m_bPeekSaw = true;
			m_vEnemy = contact.m_vPosition;
		}

		float duration = PEEK_LOOK_MS;
		if (m_bPeekSaw)
			duration = PEEK_FIRE_MS;

		if (time - m_fLook_ms < duration)
			return false;

		if (!m_bPeekSaw)
			m_Group.Log(m_Peeker.GetName() + " sees nobody from the door");

		m_Peeker.StartTask(SLB_ETaskType.STACK, m_vPeekReturn, m_vEnemy);
		m_bPeeked = true;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Hidden behind the wall while he stands straight, and a free view when he leans
	protected bool FindPeekSpot(notnull SLB_Brain soldier, int side, out vector spot, out vector target)
	{
		vector inward = -m_Opening.m_vOutward;
		vector right = SLB_Utils.RightOf(inward);
		array<vector> targets = {};
		targets.Insert(m_vEnemy + "0 1.2 0");
		targets.Insert(m_Opening.m_vPosition + inward * 3.5 - right * (side * 1.2) + "0 1.2 0");
		targets.Insert(m_Opening.m_vPosition + inward * 3 + "0 1.2 0");
		foreach (vector place : targets)
		{
			for (float back = 0.4; back < 1; back += 0.2)
			{
				for (float lateral = 0.4; lateral < 1.25; lateral += 0.1)
				{
					vector point = m_Opening.m_vPosition + m_Opening.m_vOutward * back + right * (side * lateral);
					vector eye = point + "0 1.55 0";
					if (IsInFunnel(m_Opening, point))
						continue;

					if (SLB_Utils.IsLineClear(eye, place, soldier.GetEntity()) || !SLB_Utils.IsLineClear(eye - right * (side * PEEK_LEAN), place, soldier.GetEntity()))
						continue;

					spot = point;
					target = place;
					return true;
				}
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void OnGrenadeTooClose()
	{
		// It is the grenade of this breach: they get out of its way, come back and go in after the bang
		if (m_ePhase == SLB_EBreachPhase.FRAG || m_eStairs == SLB_EStairs.FRAG)
			return;

		if (m_ePhase != SLB_EBreachPhase.NONE)
			Stop(SLB_Utils.GetTime(), "everybody runs from the grenade");
	}

	//------------------------------------------------------------------------------------------------
	protected void StartBlindFire(float time)
	{
		// The nearest one on each side steps up to the frame, the others come back to the door
		m_aFiring.Clear();
		m_bFiring = false;
		for (int side = -1; side <= 1; side += 2)
		{
			SLB_Brain best;
			foreach (SLB_Brain man : m_aStack)
			{
				if (GetSide(man) != side || man.IsReloading())
					continue;

				// The machine gun keeps the hallway down, else whoever is nearest
				bool nearer = !best || vector.Distance(man.GetPosition(), m_Opening.m_vPosition) < vector.Distance(best.GetPosition(), m_Opening.m_vPosition);
				if (!best || (man.GetGun().IsMachineGun() && !best.GetGun().IsMachineGun()) || (nearer && man.GetGun().IsMachineGun() == best.GetGun().IsMachineGun()))
					best = man;
			}

			vector spot, target;
			if (!best || !FindFireSpot(best, side, spot, target))
			{
				m_Group.Log(string.Format("no place beside the frame to fire from, side %1, man %2", side, best != null));
				continue;
			}

			m_Group.Log(string.Format("%1 fires from beside the frame, %2 m from the middle", best.GetName(), vector.DistanceXZ(spot, m_Opening.m_vPosition)));
			best.StartTask(SLB_ETaskType.STACK, spot, target);
			m_aFiring.Insert(best);
		}

		foreach (int i, SLB_Brain other : m_aStack)
		{
			if (!m_aFiring.Contains(other) && i < m_Opening.m_aStack.Count() && vector.Distance(other.GetPosition(), m_Opening.m_vPosition) > SPREAD_MAX)
				other.StartTask(SLB_ETaskType.STACK, m_Opening.m_aStack[i], m_vEnemy);
		}

		SetPhase(SLB_EBreachPhase.BLIND_FIRE, time);
	}

	//------------------------------------------------------------------------------------------------
	protected void FireAroundFrame(float time)
	{
		m_bFiring = true;
		m_fPhase_ms = time;
		foreach (SLB_Brain man : m_aFiring)
		{
			if (man && m_aStack.Contains(man) && !IsInFunnel(m_Opening, man.GetPosition()))
				man.BlindFire(GetPose(GetSide(man)), man.GetTaskWatch(), BLIND_TIME_MS);
		}

		m_Group.Log(string.Format("%1 men fire around the frame", m_aFiring.Count()));
	}

	//------------------------------------------------------------------------------------------------
	//! Seen from the soldier who faces the opening
	protected int GetSide(notnull SLB_Brain soldier)
	{
		vector side = SLB_Utils.RightOf(-m_Opening.m_vOutward);
		if (vector.Dot(soldier.GetPosition() - m_Opening.m_vPosition, side) > 0)
			return 1;

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	//! Whoever stands on the right side of the door reaches around the corner to the left
	protected SLB_EArmPose GetPose(int side)
	{
		if (side > 0)
			return SLB_EArmPose.LEFT;

		return SLB_EArmPose.RIGHT;
	}

	//------------------------------------------------------------------------------------------------
	protected SLB_Brain FindThrower()
	{
		SLB_Brain best;
		foreach (SLB_Brain soldier : m_aStack)
		{
			float distance = vector.Distance(soldier.GetPosition(), m_Opening.m_vPosition);
			if (GetSide(soldier) == m_iNoThrowSide)
				continue;

			if (soldier.HasGrenade() && distance < 4.5 && (!best || distance < vector.Distance(best.GetPosition(), m_Opening.m_vPosition)))
				best = soldier;
		}

		if (!best)
			m_Group.Log("nobody with a grenade is near the door");

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Where he stands, or a small step closer to the edge. Looks at a few places and goes on in the next call.
	//! \return true when a place was found. False with m_iThrowStep at THROW_STEPS means that there is none.
	protected bool SearchThrowSpot(notnull SLB_Brain soldier, out vector spot)
	{
		int side = GetSide(soldier);
		if (m_iThrowSide != 0)
			side = m_iThrowSide;

		vector right = SLB_Utils.RightOf(-m_Opening.m_vOutward);
		int since = System.GetTickCount();
		while (m_iThrowStep < THROW_STEPS && System.GetTickCount(since) < THROW_SEARCH_MS)
		{
			spot = soldier.GetPosition();
			vector inside = m_Opening.m_vPosition - m_Opening.m_vOutward * 6 + Vector(0, VIEW_HEIGHT, 0);
			if (m_iThrowStep > 0)
			{
				int index = m_iThrowStep - 1;
				int row = index / 6;
				// The first ones worked at a door with narrow steps
				array<float> laterals = {1.33, 1.1, 1.55, 1.8, 0.9, 2.05};
				array<float> backs = {1.1, 0.8, 1.4, 1.7, 0.5, 2};
				float lateral = laterals[row];
				float back = backs[index - 6 * row];
				spot = m_Opening.m_vPosition + m_Opening.m_vOutward * back + right * (side * lateral);

				// Where he really will stand: on the steps or on the ground beside them
				AIPathfindingComponent pathfinding = soldier.GetPathfinding();
				vector onNavmesh;
				if (pathfinding && !pathfinding.GetClosestPositionOnNavmesh(spot, "0.3 1.6 0.3", onNavmesh))
				{
					m_iThrowStep++;
					continue;
				}

				if (pathfinding)
					spot = onNavmesh;
			}

			m_iThrowStep++;
			if (IsInFunnel(m_Opening, spot))
			{
				m_iThrowFunnel++;
				continue;
			}

			// Beside the frame with only the arm out, never in the doorway
			if (SLB_Utils.IsLineClear(inside, spot + Vector(0, VIEW_HEIGHT, 0)))
				continue;

			if (!FindThrowTarget(soldier, spot, side, m_vThrowTarget))
			{
				if (m_vThrowCutAt == vector.Zero)
					continue;

				m_iThrowStep--;
				return false;
			}

			// A wall between it and everybody who waits there, not only the squad outside
			array<SLB_Brain> himself = {};
			himself.Insert(soldier);
			if (!HasThrowRoom(soldier, spot, side))
				continue;

			if (m_Group.IsGrenadeSafe(m_vThrowTarget, himself) && (vector.Distance(spot, m_vThrowTarget) > 9 || !SLB_Utils.IsLineClear(spot + "0 1 0", m_vThrowTarget + "0 0.3 0", soldier.GetEntity())))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody stands exactly where he should, so it has to work from a foot beside it as well
	protected bool HasThrowRoom(notnull SLB_Brain soldier, vector spot, int side)
	{
		int good;
		vector right = SLB_Utils.RightOf(m_Opening.m_vOutward) * 0.25;
		vector back = m_Opening.m_vOutward * 0.25;
		array<vector> around = {spot + right, spot - right, spot + back, spot - back};
		foreach (vector place : around)
		{
			if (soldier.CanThrowFrom(place, m_vThrowTarget, GetPose(side), true))
				good++;
		}

		return good >= 2;
	}

	//------------------------------------------------------------------------------------------------
	//! Through the opening, as close to the enemy as the hand can reach
	protected bool FindThrowTarget(notnull SLB_Brain soldier, vector spot, int side, out vector target)
	{
		vector inward = -m_Opening.m_vOutward;
		vector right = SLB_Utils.RightOf(inward);
		SLB_EArmPose pose = GetPose(side);
		UpdateThrowCandidates();

		// Goes on where it stopped: one place can cost more than a whole frame may
		int first;
		if (vector.Distance(spot, m_vThrowCutAt) < 0.05)
			first = m_iThrowCandidate;

		m_vThrowCutAt = vector.Zero;
		int since = System.GetTickCount();
		for (int index = first; index < m_aThrowCandidates.Count(); index++)
		{
			vector place = m_aThrowCandidates[index];
			if (index > first && System.GetTickCount(since) >= THROW_SEARCH_MS)
			{
				m_iThrowCandidate = index;
				m_vThrowCutAt = spot;
				return false;
			}

			// Past the frame it only hits the wall, that needs no arc to know
			vector from = soldier.GetThrowOrigin(spot, place, pose) - m_Opening.m_vPosition;
			vector to = place - m_Opening.m_vPosition;
			float before = vector.Dot(from, inward);
			float behind = vector.Dot(to, inward);
			if (before < 0 && Math.AbsFloat(Math.Lerp(vector.Dot(from, right), vector.Dot(to, right), before / (before - behind))) > OPENING_HALF)
				continue;

			// Who stands in the way there changes places with him
			if (!soldier.CanThrowFrom(spot, place, pose, true))
				continue;

			m_iThrowArcs++;
			target = place;
			return true;
		}

		return false;
	}

	protected static const float OPENING_HALF = 0.8;		//!< Half the width, and a hand's breadth to spare
	protected static const int THROW_SEARCH_MS = 3;
	protected int m_iThrowCandidate;	//!< Where the search was cut short, at that spot
	protected vector m_vThrowCutAt;
	protected ref array<vector> m_aThrowCandidates = {};
	protected vector m_vCandidatesDoor;
	protected vector m_vCandidatesEnemy;

	//------------------------------------------------------------------------------------------------
	//! Where it could land in there, the same for every place to throw from
	protected void UpdateThrowCandidates()
	{
		if (!m_aThrowCandidates.IsEmpty() && vector.Distance(m_vCandidatesDoor, m_Opening.m_vPosition) < 0.1 && vector.Distance(m_vCandidatesEnemy, m_vEnemy) < 0.7)
			return;

		m_vCandidatesDoor = m_Opening.m_vPosition;
		m_vCandidatesEnemy = m_vEnemy;
		m_aThrowCandidates.Clear();
		m_vThrowCutAt = vector.Zero;
		vector inward = -m_Opening.m_vOutward;
		vector right = SLB_Utils.RightOf(inward);

		// Nearest to the enemy first, so that the first one which works is the best one
		array<float> distances = {};
		for (float depth = 2.25; depth <= 10.5; depth += 0.75)
		{
			for (float lateral = -3; lateral <= 3; lateral += 0.75)
			{
				vector candidate = m_Opening.m_vPosition + inward * depth + right * lateral + "0 0.3 0";

				// Behind the back wall is the garden again
				if (!SLB_Utils.IsIndoors(candidate))
					continue;

				float distance = vector.Distance(candidate, m_vEnemy);
				int index = 0;
				while (index < distances.Count() && distances[index] <= distance)
				{
					index++;
				}

				m_aThrowCandidates.InsertAt(candidate, index);
				distances.InsertAt(distance, index);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Diagonally through the opening
	protected vector GetBlindTarget(int side)
	{
		vector inward = -m_Opening.m_vOutward;
		return m_Opening.m_vPosition + inward * 2.5 - SLB_Utils.RightOf(inward) * (side * 1.2) + "0 1 0";
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnDoorCandidate(IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		if (door && !door.IsOpen() && Math.AbsFloat(door.GetControlValue()) < 0.5)
			door.SetControlValue(1, RplId.Invalid());

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static const float CHEST = 1.35;

	//------------------------------------------------------------------------------------------------
	//! While they wait: the first ones have the doorway at chest height, the last one looks after their backs
	vector GetStackWatch(notnull SLB_Brain soldier, vector otherwise)
	{
		if (!m_Opening)
			return otherwise;

		int index = m_aStack.Find(soldier);
		if (index >= 2 && index == m_aStack.Count() - 1 && !soldier.GetBody().m_bMove)
		{
			vector back = soldier.GetPosition() + SLB_Utils.DirectionXZ(m_Opening.m_vPosition, soldier.GetPosition()) * 6 + m_Opening.m_vOutward * 4 + Vector(0, CHEST, 0);
			if (SLB_Utils.IsLineClear(soldier.GetPosition() + Vector(0, CHEST, 0), back, soldier.GetEntity()))
				return back;
		}

		return m_Opening.m_vPosition + Vector(0, CHEST, 0);
	}

	protected ref array<vector> m_aStuckDoors = {};

	//------------------------------------------------------------------------------------------------
	protected bool IsStuckDoor(vector position)
	{
		foreach (vector stuck : m_aStuckDoors)
		{
			if (vector.Distance(stuck, position) < 1.5)
				return true;
		}

		return false;
	}

	protected static const int DOOR_TRIES = 2;
	protected static const float MAN_WIDTH = 0.6;
	protected int m_iDoorTries;
	protected bool m_bDoorFree;
	protected bool m_bDoorPush;
	protected ref array<vector> m_aMissed = {};

	//------------------------------------------------------------------------------------------------
	void OnThrowMissed(vector target, vector where)
	{
		if (m_eStairs != SLB_EStairs.NONE)
		{
			m_aMissedUp.Insert(target);
			m_Group.Log(string.Format("the grenade for %1 came back to %2, not there again", target, where));
			return;
		}

		if (!m_Opening)
			return;

		m_aMissed.Insert(m_Opening.m_vPosition);
		m_Group.Log(string.Format("the grenade for %1 ended outside at %2, no other one through this door", target, where));
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnDoorState(IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		if (!door)
			return true;

		if (door.CanCharacterPass(MAN_WIDTH))
			return true;

		m_bDoorFree = false;
		if (!m_bDoorPush)
			return true;

		// Something is behind it: to the other side
		float control = 1;
		if (door.GetControlValue() > 0.5)
			control = -1;

		m_Group.Log(string.Format("the door at %1 is not free: control %2, state %3, normalized %4, opening %5, now %6", entity.GetOrigin(), door.GetControlValue(), door.GetDoorState(), door.GetNormalizedDoorState(), door.IsOpening(), control));
		door.SetControlValue(control, RplId.Invalid());
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsDoorFree()
	{
		m_bDoorFree = true;
		m_bDoorPush = false;
		GetGame().GetWorld().QueryEntitiesBySphere(m_Opening.m_vPosition + "0 1 0", 1.4, OnDoorState, null, EQueryEntitiesFlags.ALL);
		return m_bDoorFree;
	}

	//------------------------------------------------------------------------------------------------
	protected void PushDoor()
	{
		m_bDoorPush = true;
		GetGame().GetWorld().QueryEntitiesBySphere(m_Opening.m_vPosition + "0 1 0", 1.4, OnDoorState, null, EQueryEntitiesFlags.ALL);
		m_bDoorPush = false;
	}

	//------------------------------------------------------------------------------------------------
	protected void OpenDoor()
	{
		GetGame().GetWorld().QueryEntitiesBySphere(m_Opening.m_vPosition + "0 1 0", 1.4, OnDoorCandidate, null, EQueryEntitiesFlags.ALL);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateFrag(float time, float elapsed)
	{
		if (!m_bThrown)
		{
			if (m_Thrower && m_Thrower.HasThrown())
			{
				m_bThrown = true;
				m_fPhase_ms = time;

				// Back behind the wall
				foreach (SLB_Brain soldier : m_aStack)
				{
					vector shelter;
					if (FindFragShelter(soldier, m_vThrowTarget, shelter))
						soldier.StartTask(SLB_ETaskType.STACK, shelter, m_vEnemy);
					else if (soldier == m_Thrower)
						m_Thrower.StartTask(SLB_ETaskType.STACK, m_vThrowReturn, m_vEnemy);
				}

				m_Group.Log("grenade is out");
				return;
			}

			if (m_Thrower && elapsed < THROW_TIME_MS && (m_Thrower.IsThrowing() || elapsed < 1000))
				return;

			// Never throw when the others are already inside
			if (m_Thrower)
				m_Thrower.CancelThrow();

			m_Group.Log("no grenade was thrown");
			StartBlindFire(time);
			return;
		}

		// Go in right behind the bang, before anybody inside gets his head up again
		bool exploded = m_Thrower && m_Thrower.HasGrenadeExploded();
		bool tracked = m_Thrower && m_Thrower.IsGrenadeTracked();
		if ((exploded && elapsed > FUSE_MIN_MS) || (!tracked && elapsed > FUSE_MS) || elapsed > FUSE_MAX_MS)
			StartRush(time, exploded);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody was active a moment ago and can shoot at whoever steps into the doorway
	protected bool IsDoorWatched()
	{
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (IsKnownDead(contact) || contact.GetAge() > WATCHED_S || vector.Distance(contact.m_vPosition, m_Opening.m_vPosition) > WATCHED_DISTANCE)
				continue;

			// Where he is exactly is only a guess, so no trace: behind that door on this floor is enough
			if (Math.AbsFloat(contact.m_vPosition[1] - m_Opening.m_vPosition[1]) < 1.5 && vector.Dot(contact.m_vPosition - m_Opening.m_vPosition, m_Opening.m_vOutward) < 0)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whoever took shelter further away has to be back at the door first
	protected bool IsStackSpread()
	{
		foreach (SLB_Brain man : m_aStack)
		{
			if (vector.Distance(man.GetPosition(), m_Opening.m_vPosition) > SPREAD_MAX)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \param bang the grenade just went off in there, so whoever is ready goes now
	protected void StartRush(float time, bool bang = false)
	{
		// Every own grenade in there has to be gone first, not only the one from the door
		if (m_Opening && m_Group.CountGrenades(m_Opening.m_vPosition - m_Opening.m_vOutward * 2, 10) > 0)
		{
			if (time > m_fNextWaitLog_ms)
			{
				m_fNextWaitLog_ms = time + 2000;
				m_Group.Log("another own grenade is still live in there, nobody goes in yet");
			}

			return;
		}

		if (bang)
		{
			m_Group.Log("bang, they go in now");
			int ready;
			for (int n = 0; n < m_aStack.Count(); n++)
			{
				if (m_aStack[n].IsReloading() || vector.Distance(m_aStack[n].GetPosition(), m_Opening.m_vPosition) > SPREAD_MAX)
					continue;

				m_aStack.SwapItems(ready, n);
				ready++;
			}
		}

		if (!bang && m_Opening.m_bDoor && m_iHeldBack < HELD_BACK_MAX && (IsDoorWatched() || (m_iHeldBack == 0 && IsStackSpread())))
		{
			m_iHeldBack++;
			m_Group.Log(string.Format("nobody goes in yet (%1), entrance covered %2, stack spread out %3", m_iHeldBack, IsDoorWatched(), IsStackSpread()));

			// Another grenade, and in between fire from both sides of the frame
			if (m_iHeldBack == 2 && IsKnownBehindDoor())
			{
				// They are at the door already, nobody waits half a minute for a late one
				SetPhase(SLB_EBreachPhase.STACK, time);
				m_fPhase_ms = time - STACK_TIME_MS + 5000;
			}
			else
				StartBlindFire(time);

			return;
		}

		m_iRushed = 0;
		m_iRushLost = 0;
		if (!m_bRoom)
		{
			m_vEntry = m_Opening.m_vPosition - m_Opening.m_vOutward * 1.8;
			EnterHouse(m_Group.FindBuildingAt(m_vEntry));
		}

		UpdateEnemyPosition();
		SetPhase(SLB_EBreachPhase.RUSH, time);
		if (!m_Opening.m_bDoor)
			Stop(time, "windows are only for grenades");
		else
			SendNext();
	}

	//------------------------------------------------------------------------------------------------
	//! One after the other, each to another part of the room
	protected void SendNext()
	{
		if (m_iRushed >= m_aStack.Count())
			return;

		// Two go in, the next two when there is room, and not on top of those who are down
		if (m_iRushed == 2)
		{
			float now = SLB_Utils.GetTime();
			if (now - m_fPhase_ms < SECOND_PAIR_MS)
				return;

			if (m_iRushLost > 0 && IsDoorWatched())
			{
				m_Group.Log("somebody is down in the entrance, the others fire first and then go in");
				for (int k = m_aStack.Count() - 1; k >= 0; k--)
				{
					if (!SLB_Utils.IsIndoors(m_aStack[k].GetPosition()))
						continue;

					// Who is in there fights on by himself
					m_aStack[k].EndTask();
					m_aStack.RemoveOrdered(k);
				}

				if (m_aStack.IsEmpty())
					return;

				bool grenades;
				foreach (SLB_Brain left : m_aStack)
				{
					if (left.HasGrenade())
						grenades = true;
				}

				// They saw it happen: a grenade first, unless one of their own still lives in there
				if (grenades && !m_Group.IsWoundedNear(m_vEntry + "0 0.3 0"))
				{
					SetPhase(SLB_EBreachPhase.STACK, now);
					m_fPhase_ms = now - STACK_TIME_MS + 1500;
				}
				else
					StartBlindFire(now);

				return;
			}
		}

		// Whoever has an empty weapon goes in last
		for (int i = m_iRushed; i < m_aStack.Count(); i++)
		{
			if (m_aStack[i].IsReloading())
				continue;

			m_aStack.SwapItems(m_iRushed, i);
			break;
		}

		SLB_Brain soldier = m_aStack[m_iRushed];
		vector inward = -m_Opening.m_vOutward;
		vector right = SLB_Utils.RightOf(inward);
		vector goal = m_vEnemy;
		vector watch = m_vEnemy + "0 1 0";

		// To both sides out of the line, nobody runs straight at him. The later ones look into the corners.
		int across = -GetSide(m_aStack[0]);
		if (m_iRushed == 1 || m_iRushed == 3)
			across = -across;

		goal = m_Opening.m_vPosition + inward * (1.2 + 0.6 * m_iRushed) + right * (across * 1.6);
		if (m_iRushed > 1)
		{
			watch = m_Opening.m_vPosition + inward * 4 + right * (across * 3.5) + "0 1.1 0";
		}

		vector onNavmesh;
		if (soldier.GetPathfinding() && soldier.GetPathfinding().GetClosestPositionOnNavmesh(goal, "1.5 1.5 1.5", onNavmesh))
			goal = onNavmesh;

		soldier.StartTask(SLB_ETaskType.ASSAULT, goal, watch, m_iRushed == 0);
		m_iRushed++;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateRush(float time, float elapsed)
	{
		UpdateEnemyPosition();
		SendNext();
		if (m_ePhase != SLB_EBreachPhase.RUSH)
			return;

		// Whoever has somebody in front of him fights first, the next room can wait
		if (elapsed > RUSH_TIME_MS && (!IsFighting() || elapsed > FIGHT_INSIDE_MS))
		{
			// Somebody they do not see is in another room or upstairs, the sweep gets to him
			// and with somebody they do see it goes straight at him
			foreach (SLB_Brain inside : m_aStack)
			{
				if (SLB_Utils.IsIndoors(inside.GetPosition()))
					m_vEnemy = inside.GetPosition();
			}

			if (StartSweep(time))
				return;

			Stop(time, "done, but the room is not clear");
			return;
		}

		if (elapsed < CLEAR_TIME_MS || m_iRushed < m_aStack.Count())
			return;

		// Nobody goes on before everybody is in
		if (elapsed < ALL_IN_MS)
		{
			foreach (SLB_Brain man : m_aStack)
			{
				if (!SLB_Utils.IsIndoors(man.GetPosition()))
					return;
			}
		}

		ForgetEmptyPlaces();
		if (!IsRoomClear())
			return;

		if (StartSweep(time))
			return;

		m_bCleared = true;
		Stop(time, "the room is clear");
	}

	//------------------------------------------------------------------------------------------------
	//! The windows and doors which were found earlier are spread over all rooms, so they tell where to look
	protected bool StartSweep(float time)
	{
		if (m_aStack.Count() < RUSH_MIN)
			return false;

		SLB_PostSet building = m_Group.FindBuildingAt(m_vEnemy);
		if (!building)
			return false;

		EnterHouse(building);
		LookAround();
		FillSweep();
		if (m_aSweep.IsEmpty())
		{
			OnHouseClear();
			return false;
		}

		int inside;
		for (int i = 0; i < m_aStack.Count(); i++)
		{
			if (!SLB_Utils.IsIndoors(m_aStack[i].GetPosition()))
				continue;

			m_aStack.SwapItems(inside, i);
			inside++;
		}

		m_iSwept = 0;
		SetPhase(SLB_EBreachPhase.SWEEP, time);
		NextSweep(time);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! From now on this house is their job until every room of it is done
	protected void EnterHouse(SLB_PostSet building)
	{
		if (!building || building == m_House)
			return;

		m_House = building;
		m_aWalkable.Clear();
		m_bHouseDone = false;
		m_iStairLosses = 0;
		m_aSeen.Clear();
		m_aTriedDoors.Clear();
		m_aDoors.Clear();
		vector min, max;
		building.m_Entity.GetWorldBounds(min, max);
		GetGame().GetWorld().QueryEntitiesBySphere((min + max) * 0.5, vector.Distance(min, max) * 0.5, OnHouseDoor, null, EQueryEntitiesFlags.ALL);
		m_Group.Log(string.Format("the house has %1 places to look at and %2 doors", building.m_aPlaces.Count(), m_aDoors.Count()));
	}

	//------------------------------------------------------------------------------------------------
	void BeginOnFloor(notnull SLB_PostSet building, float height)
	{
		EnterHouse(building);
		foreach (vector place : building.m_aPlaces)
		{
			if (Math.AbsFloat(place[1] - height) < 0.7)
				m_aSeen.Insert(place);
		}

		m_vEntry = m_Group.GetSoldiers()[0].GetPosition();
		m_fNextSweep_ms = SLB_Utils.GetTime() + 2000;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFighting()
	{
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (contact.WasSeenWithin(2) && !IsKnownDead(contact) && vector.Distance(contact.m_vPosition, m_vEntry) < 2 * ROOM_SIZE_MAX)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnHouseDoor(IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		if (!door)
			return true;

		vector min, max;
		entity.GetWorldBounds(min, max);
		vector size = max - min;
		if (size[1] > 1.6 && size[1] < 3 && m_House.Contains(Vector(0.5 * (min[0] + max[0]), min[1] + 0.3, 0.5 * (min[2] + max[2]))) && !m_aDoors.Contains(entity))
			m_aDoors.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsShut(IEntity entity)
	{
		if (!entity)
			return false;

		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		return door && !door.IsOpen();
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetDoorCenter(notnull IEntity door)
	{
		vector min, max;
		door.GetWorldBounds(min, max);
		return Vector(0.5 * (min[0] + max[0]), min[1] + VIEW_HEIGHT, 0.5 * (min[2] + max[2]));
	}

	//------------------------------------------------------------------------------------------------
	//! Every place somebody of the group has really looked at is done. A shut door keeps a room on the list.
	protected void LookAround(bool all = false)
	{
		if (!m_House || m_House.m_aPlaces.IsEmpty())
			return;

		if (all)
			m_iLookPlace = 0;

		int count = m_House.m_aPlaces.Count();
		int since = System.GetTickCount();
		while (m_iLookPlace < count)
		{
			// The rest in the next frame
			if (!all && System.GetTickCount(since) >= LOOK_BUDGET_MS)
			{
				m_fNextLook_ms = 0;
				return;
			}

			vector place = m_House.m_aPlaces[m_iLookPlace];
			m_iLookPlace++;
			if (m_aSeen.Contains(place))
				continue;

			foreach (SLB_Brain soldier : m_Group.GetSoldiers())
			{
				if (!soldier)
					continue;

				// Through the floor nobody sees anything
				vector me = soldier.GetPosition();
				if (Math.AbsFloat(me[1] - place[1]) > 3.2)
					continue;

				float distance = vector.Distance(me, place);
				if (distance > SWEEP_VIEW || (distance > 1.5 && vector.Dot(SLB_Utils.DirectionXZ(me, place), SLB_Utils.DirectionXZ(vector.Zero, soldier.GetEntity().VectorToParent(vector.Forward))) < 0.3))
					continue;

				if (!SLB_Utils.IsLineClear(me + "0 1.5 0", place + "0 1 0", soldier.GetEntity()))
					continue;

				m_aSeen.Insert(place);
				break;
			}
		}

		m_iLookPlace = 0;
	}

	protected int m_iLookPlace;
	protected int m_iStairView;
	protected int m_iReaim;
	protected int m_iThrowRetries;
	protected int m_iHandOvers;
	protected float m_fNextHandOver_ms;
	protected static const int LOOK_BUDGET_MS = 4;

	//------------------------------------------------------------------------------------------------
	//! What is left to look at, one place for each corner of a room
	protected void FillSweep()
	{
		m_aSweep.Clear();

		// The floors they are on first. The rest of a big house costs time and can wait.
		FillSweepWith(1.2);
		if (m_aSweep.IsEmpty())
			FillSweepWith(4.2);

		if (m_aSweep.IsEmpty())
			FillSweepWith(1000);

		if (m_aSweep.IsEmpty())
			AddShutDoors();
	}

	protected ref array<bool> m_aWalkable = {};	//!< Places of this house which have been checked

	//------------------------------------------------------------------------------------------------
	protected bool IsOnTheirFloor(vector room, float reach)
	{
		foreach (SLB_Brain man : m_aStack)
		{
			if (man && Math.AbsFloat(man.GetPosition()[1] - room[1]) < reach)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void FillSweepWith(float reach)
	{
		if (m_aWalkable.Count() != m_House.m_aPlaces.Count())
		{
			m_aWalkable.Clear();
			for (int i = 0; i < m_House.m_aPlaces.Count(); i++)
				m_aWalkable.Insert(false);
		}

		foreach (int index, vector room : m_House.m_aPlaces)
		{
			if (!IsOnTheirFloor(room, reach) || m_aSeen.Contains(room))
				continue;

			// Not the crawl space below the floor either
			if (!m_aWalkable[index] && (!SLB_Utils.IsLineClear(room + "0 0.3 0", room + "0 1.8 0") || !CanWalkTo(room)))
			{
				m_aSeen.Insert(room);
				m_Group.Log(string.Format("nobody can walk to %1, not a place to clear", room));
				continue;
			}

			m_aWalkable[index] = true;

			bool known = false;
			foreach (vector place : m_aSweep)
			{
				if (vector.Distance(place, room) < SWEEP_SPACING && SLB_Utils.IsLineClear(place + "0 1.2 0", room + "0 1.2 0"))
				{
					known = true;
					break;
				}
			}

			if (!known)
				m_aSweep.Insert(room);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected SLB_WalkMap GetWalkMap(vector goal, bool goalToo = true)
	{
		if (m_aStack.IsEmpty() || !m_aStack[0])
			return null;

		SLB_WalkMap walk = SLB_WalkMap.Find(m_aStack[0].GetPosition(), goal, goalToo);
		if (!walk || !walk.m_bDone)
			return null;

		return walk;
	}

	//------------------------------------------------------------------------------------------------
	//! Without a map nobody knows, then they try it
	protected bool CanWalkTo(vector place)
	{
		SLB_WalkMap walk = GetWalkMap(place);
		vector ground;
		if (walk)
			return walk.Snap(place, ground);

		// His own map is ready and the place is not on it, although it would have to be
		walk = GetWalkMap(place, false);
		if (walk && m_House && m_House.m_Entity && walk.KnowsHouse(m_House.m_Entity))
			return false;

		return !walk || !walk.IsWide(place);
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody has looked behind a door which is still shut, so the house is not done
	protected void AddShutDoors()
	{
		if (m_aStack.IsEmpty())
			return;

		foreach (IEntity door : m_aDoors)
		{
			if (m_aTriedDoors.Contains(door) || !IsShut(door))
				continue;

			vector center = GetDoorCenter(door);
			vector normal = BaseDoorComponent.Cast(door.FindComponent(BaseDoorComponent)).GetDoorNormal();
			normal[1] = 0;
			if (normal.LengthSq() < 0.01)
				continue;

			normal.Normalize();
			for (int side = -1; side < 2; side += 2)
			{
				float shift = 1.3 * side;
				vector place = center + normal * shift;
				place[1] = center[1] - VIEW_HEIGHT;
				vector onNavmesh;
				if (!m_aStack[0].FindOnNavmesh(place, 0.5, onNavmesh) || Math.AbsFloat(onNavmesh[1] - place[1]) > 0.8 || !SLB_Utils.IsIndoors(onNavmesh) || m_aSeen.Contains(onNavmesh))
					continue;

				bool known;
				foreach (vector seen : m_House.m_aPlaces)
				{
					if (vector.Distance(seen, onNavmesh) < ROOM_SIZE_MAX && SLB_Utils.IsLineClear(seen + "0 1.2 0", onNavmesh + "0 1.2 0"))
					{
						known = true;
						break;
					}
				}

				if (known)
					continue;

				m_aSweep.Insert(onNavmesh);
				m_Group.Log(string.Format("nobody has looked behind the shut door at %1 yet", center));
				break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void OnHouseClear()
	{
		if (m_bHouseDone)
			return;

		m_bHouseDone = true;
		foreach (SLB_Contact gone : m_Group.GetContacts())
		{
			if (m_House && !gone.WasSeenWithin(10) && m_House.Contains(gone.m_vPosition))
				gone.m_vChecked = gone.m_vPosition;
		}
		int shut;
		foreach (IEntity door : m_aDoors)
		{
			if (IsShut(door))
				shut++;
		}

		m_Group.Log(string.Format("the house is clear: %1 of %2 places seen, %3 doors still shut", m_aSeen.Count(), m_House.m_aPlaces.Count(), shut));
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when the group has begun with this house and is not done
	bool IsUnfinished(vector position)
	{
		return m_House && !m_bHouseDone && m_House.Contains(position);
	}

	//------------------------------------------------------------------------------------------------
	//! The shut door between him and the place where he wants to look
	protected IEntity FindShutDoor(vector from, vector goal, out vector outward)
	{
		foreach (IEntity entity : m_aDoors)
		{
			if (m_aTriedDoors.Contains(entity) || !IsShut(entity))
				continue;

			vector center = GetDoorCenter(entity);
			if (vector.Distance(center, goal) > ROOM_SIZE_MAX || Math.AbsFloat(center[1] - VIEW_HEIGHT - goal[1]) > 1)
				continue;

			vector normal = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent)).GetDoorNormal();
			normal[1] = 0;
			if (normal.LengthSq() < 0.01)
				continue;

			normal.Normalize();
			if (vector.Dot(goal - center, normal) > 0)
				normal = -normal;

			// They stand on the same side of it as the place: it is another room's door
			if (vector.Dot(from - center, normal) < 0.2)
				continue;

			// The place lies right behind it, and he is not in there already
			if (!SLB_Utils.IsLineClear(center - normal * 0.45, goal + "0 1.2 0") || SLB_Utils.IsLineClear(from + "0 1.5 0", goal + "0 1.2 0"))
				continue;

			outward = normal;
			return entity;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! A shut door is the entrance of a room: line up beside it, look, and go in together
	protected bool StartRoom(float time, notnull IEntity door, vector outward, vector goal)
	{
		m_aTriedDoors.Insert(door);
		m_Opening = null;
		m_Contact = null;
		vector before = m_vEnemy;
		m_vEnemy = goal;
		RateOpening(GetDoorCenter(door), outward, true);
		if (!m_Opening)
		{
			m_vEnemy = before;
			m_Group.Log("no room to line up at a shut door, they open it on the way");
			return false;
		}

		foreach (SLB_Brain soldier : m_aStack)
			soldier.EndTask();

		m_Group.Log(string.Format("a shut door at %1, the room behind it is next", m_Opening.m_vPosition));
		m_bRoom = true;
		AssignStack(time);
		if (m_ePhase == SLB_EBreachPhase.STACK)
			return true;

		m_ePhase = SLB_EBreachPhase.SWEEP;
		m_Opening = null;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody has looked into the room behind him yet, so somebody watches its door
	protected bool FindDoorToWatch(notnull SLB_Brain guard, vector place, out vector watch)
	{
		float best = SWEEP_VIEW;
		bool found;
		foreach (IEntity door : m_aDoors)
		{
			if (!IsShut(door))
				continue;

			vector center = GetDoorCenter(door);
			float distance = vector.Distance(center, place);
			if (distance > best || !SLB_Utils.IsLineClear(place + "0 1.5 0", vector.Lerp(place + "0 1.5 0", center, 0.85), guard.GetEntity()))
				continue;

			best = distance;
			watch = center;
			found = true;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! The first man goes in, the others follow him closely
	protected void NextSweep(float time)
	{
		if (m_aSweep.IsEmpty())
		{
			OnHouseClear();
			m_aStack[0].Call(ECommunicationType.REPORT_CLEAR);
			m_bCleared = true;
			Stop(time, "the building is clear");
			return;
		}

		Reinforce();

		// Two go, the others cover them, then the other way round. Whoever is still at the door does not go first.
		int pair = 0;
		if (m_aStack.Count() > 3)
			pair = 2 * (m_iSwept % 2);

		array<SLB_Brain> movers = {};
		if (pair >= m_aStack.Count())
			pair = 0;

		// The one who is up there already goes on, not a man who is still on the steps below
		if (!HasRoomOnFloor(m_aStack[pair]))
		{
			for (int up = 0; up < m_aStack.Count(); up++)
			{
				if (!HasRoomOnFloor(m_aStack[up]))
					continue;

				m_aStack.SwapItems(pair, up);
				break;
			}
		}

		vector from = m_aStack[pair].GetPosition();

		// Still outside, below a high floor: the steps in front of the door are no staircase
		if (!SLB_Utils.IsIndoors(from))
		{
			float least = float.MAX;
			foreach (vector room : m_House.m_aPlaces)
			{
				float away = Math.AbsFloat(room[1] - from[1]) * 6 + vector.DistanceXZ(room, m_aStack[pair].GetPosition());
				if (Math.AbsFloat(room[1] - m_aStack[pair].GetPosition()[1]) > 2.3 || away >= least)
					continue;

				least = away;
				from = room;
			}
		}

		bool sameFloor;
		foreach (vector place : m_aSweep)
		{
			if (Math.AbsFloat(place[1] - from[1]) < 1.2)
				sameFloor = true;
		}

		// Nobody goes up a staircase in two and two
		m_bStairs = !sameFloor;
		for (int i = 0; i < m_aStack.Count(); i++)
		{
			if (m_bStairs || m_aStack.Count() < 4 || (i >= pair && i < pair + 2))
				movers.Insert(m_aStack[i]);
		}

		m_Point = movers[0];
		m_aMovers.Copy(movers);
		vector start = m_Point.GetPosition();
		int nearest = 0;
		float nearestOrder = float.MAX;
		foreach (int i, vector place : m_aSweep)
		{
			// This floor first, then the stairs
			float placeOrder = GetSweepOrder(start, place);
			if (placeOrder >= nearestOrder)
				continue;

			nearestOrder = placeOrder;
			nearest = i;
		}

		vector goal = m_aSweep[nearest];
		if (m_bStairs)
		{
			m_vGoal = FindFloorBehind(start, goal);
			GatherAtStairs(time);
			return;
		}

		vector outward;
		IEntity door = FindShutDoor(start, goal, outward);
		if (door && StartRoom(time, door, outward, goal))
			return;

		m_vGoal = goal;
		m_iSwept++;
		m_fStep_ms = time;
		m_fRoom_ms = time;
		m_vPointWas = start;
		m_fPointWas_ms = time;
		SLB_WalkMap walk = GetWalkMap(goal);
		vector ground;
		if (walk && walk.Snap(goal, ground))
			goal = ground;

		// The other two have a part of the floor for themselves instead of waiting behind the first ones
		vector second;
		bool other;
		float bestOrder = 18;
		foreach (vector place : m_aSweep)
		{
			if (place == m_vGoal || vector.Distance(place, goal) < 4 || Math.AbsFloat(place[1] - start[1]) > 1.2)
				continue;

			float order = GetSweepOrder(start, place);
			vector unused;
			if (order >= bestOrder || FindShutDoor(start, place, unused))
				continue;

			bestOrder = order;
			second = place;
			other = true;
		}

		m_vSecond = second;
		if (other && walk && walk.Snap(second, ground))
			second = ground;

		int guards;
		m_aSecond.Clear();
		m_fSecond_ms = time;
		vector back = SLB_Utils.DirectionXZ(goal, start);
		foreach (SLB_Brain guard : m_aStack)
		{
			if (movers.Contains(guard))
				continue;

			guards++;
			if (other)
			{
				vector behind = second + SLB_Utils.DirectionXZ(second, guard.GetPosition()) * (1.4 * (guards - 1));
				vector there;
				if (guards > 1 && guard.FindOnNavmesh(behind, 1, there))
					behind = there;

				if (guards == 1)
					m_Group.Log(string.Format("%1 goes to %2, %3 takes %4", m_Point.GetName(), goal, guard.GetName(), second));

				guard.StartTask(SLB_ETaskType.CLEAR, behind, second + "0 1.1 0");
				m_aSecond.Insert(guard);
				continue;
			}

			vector place, watch;
			FindHoldPlace(guard, place, watch);
			vector shut;
			if (FindDoorToWatch(guard, place, shut))
				watch = shut;

			guard.StartTask(SLB_ETaskType.CLEAR, place, watch);
		}

		foreach (int number, SLB_Brain soldier : movers)
		{
			vector position = goal + back * (1.4 * number);
			vector onNavmesh;
			if (number > 0 && soldier.GetPathfinding() && soldier.GetPathfinding().GetClosestPositionOnNavmesh(position, "1.5 1 1.5", onNavmesh))
				position = onNavmesh;

			// There is a wall in between: go to where the man in front stands now
			if (number > 0 && !SLB_Utils.IsLineClear(goal + "0 1.2 0", position + "0 1.2 0"))
				position = movers[number - 1].GetPosition();

			soldier.StartTask(SLB_ETaskType.CLEAR, position, goal + "0 1.1 0");
		}
	}

	//------------------------------------------------------------------------------------------------
	protected float GetWalkingDistance(vector from, vector to)
	{
		return vector.DistanceXZ(from, to) + 4 * Math.AbsFloat(from[1] - to[1]);
	}

	//------------------------------------------------------------------------------------------------
	protected float GetSweepOrder(vector from, vector place)
	{
		float order = GetWalkingDistance(from, place);

		// Around the corner it may be further than it looks
		SLB_WalkMap walk = GetWalkMap(place);
		if (walk)
		{
			float way = walk.GetWay(place, from);
			if (way >= 0)
				order = way;
		}

		if (Math.AbsFloat(from[1] - place[1]) > 1.2)
			order += 100;

		return order;
	}

	//------------------------------------------------------------------------------------------------
	//! The place on another floor which he can see from here and where an enemy most likely stands
	protected bool FindStairView(notnull SLB_Brain soldier, out vector view)
	{
		vector eye = soldier.GetPosition() + "0 1.5 0";
		SLB_Contact enemy = FindOnOtherFloor(soldier.GetPosition());
		vector me = soldier.GetPosition();
		array<vector> places = {};
		array<float> distances = {};
		foreach (vector place : m_House.m_aPlaces)
		{
			float height = Math.AbsFloat(place[1] - me[1]);
			// The floor above the next one cannot be seen from here
			if (height < 0.8 || height > 4.2)
				continue;

			float away = vector.Distance(place, me);
			if (away < 1.5 || away > STAIR_VIEW_MAX)
				continue;

			float distance = GetWalkingDistance(place, m_vGoal);
			if (enemy)
				distance = vector.Distance(place, enemy.m_vPosition);

			places.Insert(place);
			distances.Insert(distance);
		}

		// The best one first, so that the first one he can see is the answer
		for (int look = 0; look < STAIR_LOOKS && !places.IsEmpty(); look++)
		{
			int best = 0;
			for (int i = 1; i < distances.Count(); i++)
			{
				if (distances[i] < distances[best])
					best = i;
			}

			vector target = places[best] + "0 1.2 0";
			if (SLB_Utils.IsLineClear(eye, target, soldier.GetEntity()))
			{
				view = target;
				return true;
			}

			places.Remove(best);
			distances.Remove(best);
		}

		return false;
	}

	protected static const float STAIR_VIEW_MAX = 14;	//!< Through a stairwell nobody sees further
	protected static const int STAIR_LOOKS = 40;

	//------------------------------------------------------------------------------------------------
	protected SLB_Contact FindOnOtherFloor(vector position)
	{
		SLB_Contact best;
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (IsKnownDead(contact) || Math.AbsFloat(contact.m_vPosition[1] - position[1]) < 1.2 || !m_House.Contains(contact.m_vPosition))
				continue;

			if (!best || contact.GetAge() < best.GetAge())
				best = contact;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! Places at the bottom and on the first steps, and places on the landing which are open to them:
	//! over the railing, through the gap in the middle or straight up the steps
	protected void PrepareStairThrow()
	{
		m_aThrowSpots.Clear();
		m_aLandings.Clear();
		m_aLandingDistances.Clear();
		m_fPrepareX = 100;
		m_iStairPair = 0;
		m_iStairOpen = 0;
		m_iStairArcs = 0;
		m_bStairToldNone = false;
		m_bStairThrowFound = false;
		m_bKnownTried = false;
		SLB_Contact enemy = FindOnOtherFloor(m_vFoot);
		AIPathfindingComponent pathfinding = m_Point.GetPathfinding();
		if (!pathfinding)
			return;

		// Nobody known up there does not mean that nobody is: the top of the stairs then
		vector around = m_vGoal;
		if (enemy)
			around = enemy.m_vPosition;
		else if (m_bHouseDone || m_vGoal[1] < m_vFoot[1])
			return;

		m_vThrowAround = around;
		m_fPrepareX = -THROW_FIELD;
	}

	protected vector m_vThrowAround;
	protected float m_fPrepareX = 100;		//!< Up to here the places are known
	protected ref array<float> m_aLandingDistances = {};
	protected static const float THROW_FIELD = 6;
	protected static const float THROW_GRID = 0.9;
	protected static const int PREPARE_MS = 3;

	//------------------------------------------------------------------------------------------------
	//! Strip by strip, all at once would be felt
	//! \return true when all places are known
	protected bool PrepareThrowPlaces()
	{
		if (m_fPrepareX > THROW_FIELD)
			return true;

		AIPathfindingComponent pathfinding = m_Point.GetPathfinding();
		if (!pathfinding)
			return false;

		float floor = m_vGoal[1];
		int since = System.GetTickCount();
		while (m_fPrepareX <= THROW_FIELD && System.GetTickCount(since) < PREPARE_MS)
		{
			for (float z = -THROW_FIELD; z <= THROW_FIELD; z += THROW_GRID)
			{
				vector onNavmesh;
				vector offset = Vector(m_fPrepareX, 0, z);
				if (offset.Length() < 3.8 && pathfinding.GetClosestPositionOnNavmesh(m_vFoot + offset + "0 0.6 0", "0.3 1.2 0.3", onNavmesh) && Math.AbsFloat(onNavmesh[1] - m_vFoot[1]) < 1.9 && SLB_Utils.IsIndoors(onNavmesh))
					m_aThrowSpots.Insert(onNavmesh);

				vector above = Vector(m_vFoot[0] + m_fPrepareX, floor, m_vFoot[2] + z);
				if (!pathfinding.GetClosestPositionOnNavmesh(above, "0.3 0.5 0.3", onNavmesh) || Math.AbsFloat(onNavmesh[1] - floor) > 0.3 || RollsBack(pathfinding, onNavmesh))
					continue;

				// Nearest to him first
				float distance = vector.Distance(onNavmesh, m_vThrowAround);
				int index = 0;
				while (index < m_aLandingDistances.Count() && m_aLandingDistances[index] <= distance)
				{
					index++;
				}

				m_aLandings.InsertAt(onNavmesh + "0 0.25 0", index);
				m_aLandingDistances.InsertAt(distance, index);
			}

			m_fPrepareX += THROW_GRID;
		}

		if (m_fPrepareX <= THROW_FIELD)
			return false;

		// At the bottom first: whoever goes far up for it stands in front of their weapons
		for (int i = 1; i < m_aThrowSpots.Count(); i++)
		{
			for (int k = i; k > 0 && GetSpotScore(m_aThrowSpots[k]) < GetSpotScore(m_aThrowSpots[k - 1]); k--)
				m_aThrowSpots.SwapItems(k, k - 1);
		}

		for (int last = m_aThrowSpots.Count() - 1; last >= THROW_SPOTS; last--)
			m_aThrowSpots.Remove(last);

		for (int far = m_aLandings.Count() - 1; far >= THROW_LANDINGS; far--)
			m_aLandings.Remove(far);

		m_Group.Log(string.Format("grenade up the stairs: %1 places to throw from, %2 to throw at", m_aThrowSpots.Count(), m_aLandings.Count()));
		return true;
	}

	protected static const int THROW_SPOTS = 14;
	protected static const int THROW_LANDINGS = 45;

	protected ref array<vector> m_aMissedUp = {};

	//------------------------------------------------------------------------------------------------
	//! Right at the steps it would roll back down to them, and where one came back the next one does too
	protected bool RollsBack(AIPathfindingComponent pathfinding, vector landing)
	{
		foreach (vector missed : m_aMissedUp)
		{
			if (vector.Distance(missed, landing) < 1.5)
				return true;
		}

		vector step;
		return pathfinding.GetClosestPositionOnNavmesh(landing - "0 0.95 0", "1.1 0.6 1.1", step) && step[1] < landing[1] - 0.35 && step[1] > landing[1] - 1.6;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetSpotScore(vector spot)
	{
		return vector.DistanceXZ(spot, m_vFoot) + 2 * Math.AbsFloat(spot[1] - m_vFoot[1]);
	}

	protected bool m_bKnownTried;

	//------------------------------------------------------------------------------------------------
	//! At these stairs somebody has worked it out before: ten seconds less at the foot of them
	protected bool FindKnownThrow()
	{
		if (m_fPrepareX >= 100)
			return false;

		for (int i = m_House.m_aThrowFrom.Count() - 1; i >= 0; i--)
		{
			vector spot = m_House.m_aThrowFrom[i];
			vector target = m_House.m_aThrowTo[i];
			if (vector.Distance(spot, m_vFoot) > KNOWN_THROW_REACH || Math.AbsFloat(target[1] - m_vGoal[1]) > 1)
				continue;

			bool missed;
			foreach (vector other : m_aMissedUp)
			{
				if (vector.Distance(other, target) < 1.5)
					missed = true;
			}

			if (missed)
				continue;

			SLB_Brain thrower;
			foreach (SLB_Brain man : m_aStack)
			{
				if (man.HasGrenade() && !man.IsReloading() && (!thrower || vector.Distance(man.GetPosition(), spot) < vector.Distance(thrower.GetPosition(), spot)))
					thrower = man;
			}

			if (!thrower || !thrower.CanThrowFrom(spot, target, SLB_EArmPose.NONE, true) || !m_Group.IsGrenadeSafe(target, m_aStack))
				continue;

			m_bStairThrowFound = true;
			m_vStairSpot = spot;
			m_vStairTarget = target;
			m_StairThrower = thrower;
			m_Group.Log(string.Format("the throw from %1 to %2 is known from before", spot, target));
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A part of it on each call, it takes many traces
	//! \return true when the search is over
	protected bool SearchStairThrow()
	{
		if (!m_bStairThrowFound && !m_bKnownTried)
		{
			m_bKnownTried = true;
			if (FindKnownThrow())
				return true;
		}

		if (!PrepareThrowPlaces())
			return false;

		int count = m_aThrowSpots.Count() * m_aLandings.Count();
		int start = SLB_Utils.GetTraceCount();
		SLB_Brain thrower;
		foreach (SLB_Brain man : m_aStack)
		{
			if (!thrower && man.HasGrenade() && !man.IsReloading())
				thrower = man;
		}

		if (m_bStairThrowFound || !thrower)
			return true;

		int since = System.GetTickCount();
		while (m_iStairPair < count && SLB_Utils.GetTraceCount() - start < STAIR_TRACES && System.GetTickCount(since) < PREPARE_MS)
		{
			int landing = m_iStairPair / m_aThrowSpots.Count();
			vector spot = m_aThrowSpots[m_iStairPair - landing * m_aThrowSpots.Count()];
			vector target = m_aLandings[landing];
			m_iStairPair++;
			if (vector.Distance(spot, target) < 3 || vector.DistanceXZ(spot, target) < 1.1)
				continue;

			// The way over the edge: up to above the railing, and down behind it
			vector top = Vector(target[0], target[1] + 1.3, target[2]);
			if (!SLB_Utils.IsLineClear(spot + "0 1.7 0", top))
				continue;

			m_iStairOpen++;
			if (!thrower.CanThrowFrom(spot, target, SLB_EArmPose.NONE, true))
				continue;

			// Those at the stairs go out of its reach before he throws
			m_iStairArcs++;
			if (!m_Group.IsGrenadeSafe(target, m_aStack))
				continue;

			m_bStairThrowFound = true;
			m_vStairSpot = spot;
			m_vStairTarget = target;
			m_House.m_aThrowFrom.Insert(spot);
			m_House.m_aThrowTo.Insert(target);

			// The one who is there first
			foreach (SLB_Brain near : m_aStack)
			{
				if (near.HasGrenade() && !near.IsReloading() && vector.Distance(near.GetPosition(), spot) < vector.Distance(thrower.GetPosition(), spot))
					thrower = near;
			}

			m_StairThrower = thrower;
			return true;
		}

		if (m_iStairPair < count)
			return false;

		if (count > 0 && !m_bStairToldNone)
		{
			m_bStairToldNone = true;
			m_Group.Log(string.Format("no throw up the stairs, %1 of %2 ways looked open, %3 had an arc", m_iStairOpen, count, m_iStairArcs));
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Out of the way of what may roll down the steps
	protected void ClearStairs(SLB_Brain thrower)
	{
		array<vector> taken = {};
		foreach (SLB_Brain man : m_aStack)
		{
			if (thrower && man != thrower)
				continue;

			vector best = man.GetPosition();
			float bestScore = float.MAX;
			foreach (vector place : m_House.m_aPlaces)
			{
				float score = vector.Distance(place, man.GetPosition());
				if (score > 10 || score >= bestScore || Math.AbsFloat(place[1] - m_vFoot[1]) > 0.5 || vector.Distance(place, m_vFoot) < 2.5)
					continue;

				if (SLB_Utils.IsLineClear(place + "0 0.6 0", m_vFoot + "0 0.4 0") || SLB_Utils.IsLineClear(place + "0 1.4 0", m_vStairTarget + "0 0.3 0"))
					continue;

				bool free = true;
				foreach (vector other : taken)
				{
					if (vector.Distance(other, place) < 1)
						free = false;
				}

				if (!free)
					continue;

				best = place;
				bestScore = score;
			}

			taken.Insert(best);
			man.StartTask(SLB_ETaskType.CLEAR, best, m_vFoot + "0 1.2 0");
		}
	}

	protected ref array<vector> m_aThrowSpots = {};
	protected ref array<vector> m_aLandings = {};
	protected int m_iStairPair;
	protected int m_iStairOpen;
	protected bool m_bStairThrowFound;
	protected bool m_bStairThrowOut;
	protected vector m_vStairSpot;
	protected vector m_vStairTarget;
	protected static const int STAIR_TRACES = 600;
	protected static const float KNOWN_THROW_REACH = 5;
	protected static const float STAIR_SHORT_MS = 5000;
	protected static const float STAIR_THROW_MS = 6500;		//!< Whoever is not at his place by then does not throw

	//------------------------------------------------------------------------------------------------
	//! Somebody waits at the top of the stairs: a grenade goes up before they do
	protected bool FragUpstairs(vector goal)
	{
		SLB_Contact enemy = FindOnOtherFloor(m_aStack[0].GetPosition());
		if (!enemy)
			return false;

		array<vector> targets = {};
		array<float> distances = {};
		foreach (vector place : m_House.m_aPlaces)
		{
			float distance = vector.Distance(place, enemy.m_vPosition);
			if (distance > 9 || Math.AbsFloat(place[1] - enemy.m_vPosition[1]) > 1)
				continue;

			int index;
			while (index < distances.Count() && distances[index] <= distance)
				index++;

			targets.InsertAt(place + "0 0.25 0", index);
			distances.InsertAt(distance, index);
		}

		array<SLB_Brain> nobody = {};
		int tries, unsafe, close;
		foreach (vector target : targets)
		{
			if (tries > 40)
				break;

			if (!m_Group.IsGrenadeSafe(target, nobody))
			{
				unsafe++;
				continue;
			}

			foreach (SLB_Brain soldier : m_aStack)
			{
				if (!soldier.HasGrenade() || soldier.IsReloading())
					continue;

				// Nobody sees the place from here, so the floor is in between
				if (vector.Distance(soldier.GetPosition(), target) < 3.5)
				{
					close++;
					continue;
				}

				tries++;
				if (!soldier.CanThrow(target, SLB_EArmPose.NONE))
					continue;

				foreach (SLB_Brain other : m_aStack)
					other.StartTask(SLB_ETaskType.CLEAR, other.GetPosition(), target);

				m_StairThrower = soldier;
				soldier.ThrowGrenade(target, SLB_EArmPose.NONE);
				m_Group.Log(string.Format("%1 throws a grenade to the other floor at %2", soldier.GetName(), target));
				return true;
			}
		}

		m_Group.Log(string.Format("no throw to the other floor from here: %1 places, %2 would hurt own men, %3 too near, %4 without a free arc", targets.Count(), unsafe, close, tries));
		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected vector m_vLeadGoal;
	protected int m_iLeads;
	protected float m_fLead_ms;
	protected static const float LEAD_STANDS_MS = 1200;
	protected static const int LEADS_MAX = 4;

	//------------------------------------------------------------------------------------------------
	//! He wants to go back through a door in which the others stand: whoever is first on that way leads now
	protected void HandOverLead(float time)
	{
		if (m_vLeadGoal != m_vGoal)
		{
			m_vLeadGoal = m_vGoal;
			m_iLeads = 0;
		}

		if (!m_Point || m_iLeads >= LEADS_MAX || time - m_fPointWas_ms < LEAD_STANDS_MS || time - m_fLead_ms < LEAD_STANDS_MS || !m_Point.IsAtTask())
			return;

		m_fLead_ms = time;
		vector from = m_Point.GetPosition();
		if (vector.Distance(from, m_vGoal) < SWEEP_ARRIVED)
			return;

		SLB_WalkMap walk = GetWalkMap(m_vGoal);
		if (!walk)
			return;

		float best = walk.GetWay(from, m_vGoal) - 0.4;
		SLB_Brain leader;
		foreach (SLB_Brain man : m_aStack)
		{
			if (man == m_Point || !man.IsAtTask() || !m_aMovers.Contains(man) || man.IsBlindTask() || vector.Distance(man.GetPosition(), from) > 2.5)
				continue;

			float way = walk.GetWay(man.GetPosition(), m_vGoal);
			if (way < 0 || way >= best)
				continue;

			best = way;
			leader = man;
		}

		if (!leader)
			return;

		m_iLeads++;
		m_Group.Log(string.Format("%1 stands behind %2, who goes on instead", m_Point.GetName(), leader.GetName()));
		vector watch = m_Point.GetTaskWatch();
		m_Point.StartTask(SLB_ETaskType.CLEAR, from, watch);
		leader.StartTask(SLB_ETaskType.CLEAR, m_vGoal, watch);
		m_aMovers.RemoveItemOrdered(leader);
		m_aMovers.InsertAt(leader, 0);
		m_Point = leader;
		m_vPointWas = leader.GetPosition();
		m_fPointWas_ms = time;
	}

	//------------------------------------------------------------------------------------------------
	protected static const float FOLLOW_CHANGE = 0.6;

	//------------------------------------------------------------------------------------------------
	//! One right behind the other
	protected void FollowPoint()
	{
		float follow = FOLLOW_DISTANCE;
		if (m_bPush)
			follow = 1.4;

		for (int m = 1; m < m_aMovers.Count(); m++)
		{
			SLB_Brain front = m_aMovers[m - 1];
			SLB_Brain behind = m_aMovers[m];
			if (!m_aStack.Contains(front) || !m_aStack.Contains(behind) || behind.IsBlindTask() || vector.Distance(front.GetPosition(), behind.GetPosition()) < follow)
				continue;

			vector place = front.GetPosition() + SLB_Utils.DirectionXZ(front.GetPosition(), behind.GetPosition()) * 1.2;
			vector onNavmesh;
			if (!behind.GetPathfinding() || !behind.GetPathfinding().GetClosestPositionOnNavmesh(place, "0.6 1 0.6", onNavmesh) || Math.AbsFloat(onNavmesh[1] - front.GetPosition()[1]) > 0.9)
				onNavmesh = front.GetPosition();

			// He is on his way to about that place: a new one each time would start the search for a way each time
			if (behind.GetTask() == SLB_ETaskType.CLEAR && vector.Distance(behind.GetPostPosition(), onNavmesh) < FOLLOW_CHANGE)
				continue;

			behind.StartTask(SLB_ETaskType.CLEAR, onNavmesh, behind.GetTaskWatch());
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Where one can look up (or down) the stairs without standing on them
	//! For somebody who is still outside the way up begins inside, on the floor next to his own height
	protected vector FindGroundFloor(vector from, vector goal)
	{
		vector found = from;
		float best = float.MAX;
		foreach (vector place : m_House.m_aPlaces)
		{
			float score = Math.AbsFloat(place[1] - from[1]) * 10 + vector.DistanceXZ(place, goal);
			if (score >= best || Math.AbsFloat(place[1] - goal[1]) < 1)
				continue;

			best = score;
			found = place;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected static const int STAIR_FOOT_MS = 10;
	protected static const int FLOOR_PLACES = 4;

	//------------------------------------------------------------------------------------------------
	//! In the middle of a flight there are only a few places on one height
	protected bool IsOnFloor(vector place)
	{
		int count;
		foreach (vector other : m_House.m_aPlaces)
		{
			if (Math.AbsFloat(other[1] - place[1]) < 0.15)
				count++;
		}

		return count >= FLOOR_PLACES;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody clears a step of the stairs: on to the floor behind it, seen from where they are
	protected vector FindFloorBehind(vector from, vector goal)
	{
		if (!m_House || IsOnFloor(goal))
			return goal;

		vector found = goal;
		float best = float.MAX;
		foreach (vector place : m_House.m_aPlaces)
		{
			float beyond = place[1] - goal[1];
			if (goal[1] < from[1])
				beyond = -beyond;

			if (beyond < 0.3 || beyond > 4 || m_aSeen.Contains(place))
				continue;

			float distance = vector.DistanceXZ(place, goal) + 10 * beyond;
			if (distance >= best || !IsOnFloor(place))
				continue;

			best = distance;
			found = place;
		}

		if (found != goal && !m_aSeen.Contains(goal))
			m_aSeen.Insert(goal);

		return found;
	}

	//------------------------------------------------------------------------------------------------
	protected vector FindStairFoot(vector from, vector goal)
	{
		// The nearest ones first: the first one from where he sees something up there is the one
		array<vector> places = {};
		array<float> distances = {};
		array<vector> others = {};
		foreach (vector place : m_House.m_aPlaces)
		{
			if ((place[1] - from[1]) * (goal[1] - from[1]) > 0 && Math.AbsFloat(place[1] - from[1]) > 0.8)
				others.Insert(place);

			if (Math.AbsFloat(place[1] - from[1]) > 0.5)
				continue;

			float distance = vector.Distance(place, goal) + 0.5 * vector.Distance(place, from);
			int index;
			while (index < distances.Count() && distances[index] <= distance)
			{
				index++;
			}

			places.InsertAt(place, index);
			distances.InsertAt(distance, index);
		}

		int since = System.GetTickCount();
		foreach (vector foot : places)
		{
			foreach (vector other : others)
			{
				if (SLB_Utils.IsLineClear(foot + "0 1.5 0", other + "0 1.2 0"))
					return foot;
			}

			if (System.GetTickCount(since) > STAIR_FOOT_MS)
				break;
		}

		return from;
	}

	//------------------------------------------------------------------------------------------------
	//! Who is near goes, also those who hold in the house. Who is still outside follows later.
	protected void PickStairTeam()
	{
		array<SLB_Brain> team = {};
		array<SLB_Brain> far = {};
		foreach (SLB_Brain man : m_aStack)
		{
			if (vector.Distance(man.GetPosition(), m_vFoot) < STAIR_TEAM_REACH)
				team.Insert(man);
			else
				far.Insert(man);
		}

		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (!soldier || team.Contains(soldier) || !soldier.IsHolding() || !SLB_Utils.IsAlive(soldier.GetEntity()))
				continue;

			if (vector.Distance(soldier.GetPosition(), m_vFoot) < STAIR_TEAM_REACH && Math.AbsFloat(soldier.GetPosition()[1] - m_vFoot[1]) < 1.5)
			{
				team.Insert(soldier);
				m_Group.Log(soldier.GetName() + " joins the team for the stairs");
			}
		}

		// Alone nobody goes up: then he does wait for the others
		if (team.Count() < 2)
			return;

		foreach (SLB_Brain late : far)
		{
			late.Hold(m_vFoot, m_vGoal + "0 1.2 0");
			m_Group.Log(late.GetName() + " is too far from the stairs, they go without him");
		}

		m_aStack.Copy(team);
	}

	//------------------------------------------------------------------------------------------------
	//! Another place on that floor, the nearest one which is not right above them
	protected vector FindStairGoal(vector goal)
	{
		vector found = goal;
		float best = float.MAX;
		foreach (vector place : m_House.m_aPlaces)
		{
			float distance = vector.DistanceXZ(place, m_vFoot);
			if (Math.AbsFloat(place[1] - goal[1]) > 0.5 || distance < STAIR_GOAL_MIN || distance >= best)
				continue;

			best = distance;
			found = place;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! The places of the house only say from which room it goes up. The steps are where one can walk between the floors.
	protected vector FindStepsFoot(vector foot, vector goal)
	{
		AIPathfindingComponent pathfinding = m_Point.GetPathfinding();
		float up = goal[1] - foot[1];
		if (!pathfinding || up < 1.5)
			return foot;

		float best = float.MAX;
		vector step;
		for (float x = -10.8; x <= 10.9; x += 1.2)
		{
			for (float z = -10.8; z <= 10.9; z += 1.2)
			{
				for (float height = 0.5; height < up - 0.4; height += 0.5)
				{
					vector onNavmesh;
					if (!pathfinding.GetClosestPositionOnNavmesh(foot + Vector(x, height, z), "0.6 0.25 0.6", onNavmesh))
						continue;

					float above = onNavmesh[1] - foot[1];
					float score = above + 0.05 * vector.DistanceXZ(onNavmesh, foot);
					if (above < 0.25 || above > up - 0.3 || score >= best || !m_House.Contains(onNavmesh))
						continue;

					best = score;
					step = onNavmesh;
				}
			}
		}

		vector found;
		if (best == float.MAX)
		{
			m_Group.Log(string.Format("no steps found around %1, up %2", foot, up));
			return foot;
		}

		// No floor right beside the lowest step: then they line up on that step
		if (!pathfinding.GetClosestPositionOnNavmesh(Vector(step[0], foot[1], step[2]), "1.8 0.25 1.8", found))
			found = step;

		m_Group.Log(string.Format("the steps begin at %1, %2 m from where the room is", found, vector.DistanceXZ(found, foot)));
		return found;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody starts up the stairs before all are at the bottom of them
	protected void GatherAtStairs(float time)
	{
		vector from = m_Point.GetPosition();
		if (!m_House.Contains(from))
			from = FindGroundFloor(from, m_vGoal);

		// The map of the house knows its flights, the search is for houses without one
		if (!FindKnownFlight(from, m_vGoal, m_vFoot))
			m_vFoot = FindStepsFoot(FindStairFoot(from, m_vGoal), m_vGoal);
		PickStairTeam();
		if (vector.DistanceXZ(m_vGoal, m_vFoot) < STAIR_GOAL_MIN)
			m_vGoal = FindStairGoal(m_vGoal);

		// Whoever is nearest leads
		for (int i = 1; i < m_aStack.Count(); i++)
		{
			for (int k = i; k > 0 && vector.Distance(m_aStack[k].GetPosition(), m_vFoot) < vector.Distance(m_aStack[k - 1].GetPosition(), m_vFoot); k--)
				m_aStack.SwapItems(k, k - 1);
		}

		m_Point = m_aStack[0];
		m_aMovers.Copy(m_aStack);
		m_bLooked = false;
		m_iHandOvers = 0;
		m_StairThrower = null;
		PrepareStairThrow();
		SetStairs(SLB_EStairs.GATHER, time);

		// Two at the steps, the others spread out behind them, out of sight from above, and look after the ways in there
		array<vector> queue = {};
		SLB_WalkMap walk = GetWalkMap(m_vFoot);
		if (walk && m_aStack.Count() > 1)
			walk.FindQueue(m_vFoot, m_vGoal + "0 1.4 0", m_aStack.Count() - 1, QUEUE_SPACING, QUEUE_REACH, queue);

		foreach (int number, SLB_Brain man : m_aStack)
		{
			vector place = m_vFoot;
			if (number > 0 && number <= queue.Count())
				place = queue[number - 1];

			man.StartTask(SLB_ETaskType.CLEAR, place, m_vGoal + "0 1.2 0");
			man.m_bStairs = number < 2 || queue.Count() < number;
		}

		m_bLookFrag = false;
		m_bPush = false;
		m_iStairStart = m_aStack.Count();
		m_iStairLosses = 0;
		m_Group.Log(string.Format("%1 men gather at the stairs %2, they lead to %3", m_aStack.Count(), m_vFoot, m_vGoal));
	}

	protected static const float QUEUE_SPACING = 1.3;
	protected static const float QUEUE_REACH = 7;
	protected float m_fSwapped_ms;

	//------------------------------------------------------------------------------------------------
	//! Two of them meet in a doorway: they trade places to clear instead of pushing against each other
	bool SwapGoals(notnull SLB_Brain one, notnull SLB_Brain two)
	{
		float time = SLB_Utils.GetTime();
		if (m_ePhase != SLB_EBreachPhase.SWEEP || m_eStairs != SLB_EStairs.NONE || (time - m_fSwapped_ms < 3000 && time >= m_fSwapped_ms) || !m_aStack.Contains(one) || !m_aStack.Contains(two)
			|| one.GetTask() != SLB_ETaskType.CLEAR || two.GetTask() != SLB_ETaskType.CLEAR)
			return false;

		m_fSwapped_ms = time;
		vector goal = one.GetPostPosition();
		vector watch = one.GetTaskWatch();
		one.StartTask(SLB_ETaskType.CLEAR, two.GetPostPosition(), two.GetTaskWatch());
		two.StartTask(SLB_ETaskType.CLEAR, goal, watch);
		int first = m_aMovers.Find(one);
		int second = m_aMovers.Find(two);
		if (first >= 0)
			m_aMovers[first] = two;

		if (second >= 0)
			m_aMovers[second] = one;

		if (m_Point == one)
			m_Point = two;
		else if (m_Point == two)
			m_Point = one;

		m_vPointWas = m_Point.GetPosition();
		m_fPointWas_ms = time;
		m_Group.Log(string.Format("%1 and %2 meet in the doorway and trade places to clear", one.GetName(), two.GetName()));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Where the flight begins on their floor which leads towards the goal
	protected bool FindKnownFlight(vector from, vector goal, out vector foot)
	{
		float best = float.MAX;
		foreach (SLB_Stair stair : m_House.m_aStairs)
		{
			vector near = stair.m_vFoot;
			vector end = stair.m_vTop;
			if (goal[1] < from[1])
			{
				near = stair.m_vTop;
				end = stair.m_vFoot;
			}

			// Not the few steps in front of the door
			if (Math.AbsFloat(near[1] - from[1]) > 0.8 || Math.AbsFloat(end[1] - near[1]) < 1.5 || Math.AbsFloat(end[1] - goal[1]) > Math.AbsFloat(near[1] - goal[1]))
				continue;

			float score = vector.DistanceXZ(end, goal) + 0.5 * vector.DistanceXZ(near, from);
			if (score >= best)
				continue;

			best = score;
			foot = near;
		}

		if (best == float.MAX)
			return false;

		m_Group.Log(string.Format("the flight up begins at %1", foot));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStairs(SLB_EStairs step, float time)
	{
		m_eStairs = step;
		m_fStairs_ms = time;
	}

	//------------------------------------------------------------------------------------------------
	protected void PushUp(float time)
	{
		if (!m_bPush)
		{
			m_bPush = true;
			m_Group.Log("contact on the stairs, they push up");
			if (m_aStack.Count() > 1)
				m_aStack[1].Suppress(FindShotOrigin(m_aStack[1]), SUPPRESS_MS);
		}

		foreach (SLB_Brain man : m_aStack)
			man.m_bPush = true;

		m_aMovers.Copy(m_aStack);
		m_vStuck = m_Point.GetPosition();
		m_fStuck_ms = time;

		// Not into the own grenade
		if (m_eStairs != SLB_EStairs.FRAG && m_eStairs != SLB_EStairs.THROW)
			Climb(time);
	}

	//------------------------------------------------------------------------------------------------
	//! The last man holds his rifle up over his head and keeps those at the top busy
	protected void BlindFireUp(float time)
	{
		if (time < m_fNextBlindUp_ms || m_aStack.Count() < 2 || (m_eStairs != SLB_EStairs.GATHER && m_eStairs != SLB_EStairs.LOOK && m_eStairs != SLB_EStairs.CLIMB))
			return;

		SLB_Brain last = m_aStack[m_aStack.Count() - 1];
		vector view;
		if (last == m_Point || last.IsReloading() || last.IsThrowing() || vector.Distance(last.GetPosition(), m_vFoot) > 5 || !IsTopContested() || !FindStairView(last, view))
			return;

		m_fNextBlindUp_ms = time + BLIND_UP_MS + Math.RandomFloat(1500, 3000);
		last.m_bStairs = true;
		last.BlindFire(SLB_EArmPose.OVERHEAD, view, BLIND_UP_MS);
		m_Group.Log(last.GetName() + " fires blind up the stairs");
	}

	//------------------------------------------------------------------------------------------------
	//! Only with a reason: somebody up there at the stairs right now, or his mates are on the steps below one they know of
	protected bool IsTopContested()
	{
		bool climbing;
		foreach (SLB_Brain man : m_aStack)
		{
			if (m_eStairs == SLB_EStairs.CLIMB && Math.AbsFloat(man.GetPosition()[1] - m_vFoot[1]) > 0.4)
				climbing = true;
		}

		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (Math.AbsFloat(contact.m_vPosition[1] - m_vFoot[1]) < 1 || vector.DistanceXZ(contact.m_vPosition, m_vGoal) > TOP_DISTANCE)
				continue;

			if (contact.GetAge() < 3 || (climbing && contact.GetAge() < 12))
				return true;
		}

		return false;
	}

	protected static const float TOP_DISTANCE = 7;
	protected int m_iStairArcs;
	protected bool m_bStairToldNone;
	protected static const float BLIND_UP_MS = 2600;
	protected float m_fNextBlindUp_ms;

	//------------------------------------------------------------------------------------------------
	//! Everybody has his own part on the way up
	protected void SetStairRoles()
	{
		foreach (int i, SLB_Brain man : m_aStack)
		{
			string role = "follows close behind";
			if (man == m_Point)
				role = "point man, leads up the stairs";
			else if (man.IsBlindTask())
				role = "fires blind up the stairs";
			else if (man.IsSuppressing())
				role = "fires at the top while the others move";
			else if (i == 1)
				role = "second man, covers over the point man";
			else if (i == m_aStack.Count() - 1)
				role = "last man, follows and covers";

			if (m_eStairs == SLB_EStairs.GATHER && !man.IsBlindTask())
				role = "gathers below the stairs";
			else if (m_eStairs == SLB_EStairs.THROW && man == m_StairThrower)
				role = "throws a grenade up the stairs";
			else if (m_eStairs == SLB_EStairs.THROW || m_eStairs == SLB_EStairs.FRAG)
				role = "waits for the bang upstairs";

			man.m_sRole = role;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Climb(float time)
	{
		// Whoever is at the steps leads, not whoever was nearest when they began to gather
		for (int i = 0; i < m_aStack.Count() - 1; i++)
		{
			int next = i;
			for (int other = i + 1; other < m_aStack.Count(); other++)
			{
				if (GetClimbScore(m_aStack[other]) < GetClimbScore(m_aStack[next]) - 0.3)
					next = other;
			}

			m_aStack.SwapItems(i, next);
		}

		// Each follows the one before him in this order, and nobody is before the first one
		m_Point = m_aStack[0];
		m_aMovers.Copy(m_aStack);
		m_vStuck = m_Point.GetPosition();
		m_fStuck_ms = time;
		SetStairs(SLB_EStairs.CLIMB, time);
		foreach (SLB_Brain climber : m_aStack)
			climber.m_bStairs = true;

		m_Point.StartTask(SLB_ETaskType.CLEAR, m_vGoal, m_Point.GetTaskWatch());
		m_Group.Log(m_Point.GetName() + " goes first on the stairs");
	}

	//------------------------------------------------------------------------------------------------
	//! Is there something left to clear on the floor he is on?
	protected bool HasRoomOnFloor(notnull SLB_Brain man)
	{
		float height = man.GetPosition()[1];
		foreach (vector place : m_aSweep)
		{
			if (Math.AbsFloat(place[1] - height) < 0.8)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whoever is on the steps already would only be in the way of another one
	protected float GetClimbScore(notnull SLB_Brain man)
	{
		// Has something else to do first
		if (man.IsReloading() || man.IsThrowing() || man.IsEscapingGrenade())
			return 60 + vector.Distance(man.GetPosition(), m_vFoot);

		float up = man.GetPosition()[1] - m_vFoot[1];
		if (m_vGoal[1] < m_vFoot[1])
			up = -up;

		if (up > 0.4)
			return -5 * up;

		// Whoever has the shortest way, not whoever is nearest on the other side of the banister
		SLB_WalkMap walk = SLB_WalkMap.FindReady(man.GetPosition(), m_vGoal);
		if (walk)
		{
			float way = walk.GetWay(man.GetPosition(), m_vGoal);
			if (way >= 0)
				return way;
		}

		return vector.Distance(man.GetPosition(), m_vFoot);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody was hit on the stairs: the next one takes the lead behind his own fire.
	//! \return false when it is not worth it any more
	protected bool OnStairLoss(float time)
	{
		m_iStairLosses++;
		if (m_iStairLosses * 2 >= m_iStairStart)
		{
			m_iStairTries++;
			Stop(time, string.Format("push %1 on the stairs failed, they regroup below and go again", m_iStairTries));
			m_iStairLosses = 0;
			m_fRegroupEnd_ms = time + REGROUP_FIRE_MS;
			m_fNextRegroup_ms = time + 1000;
			m_fNextSweep_ms = time + STAIR_PAUSE_MS;
			m_fNext_ms = time + STAIR_PAUSE_MS;
			return false;
		}

		m_Point = m_aStack[0];
		m_Group.Log(string.Format("somebody was hit on the stairs, %1 takes the lead and they keep going", m_Point.GetName()));
		CoverCasualty(0);
		PushUp(time);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! After a failed push: one after the other fires at the landing while the rest fill up
	protected void KeepTopBusy(float time)
	{
		if (time < m_fNextRegroup_ms || !m_House)
			return;

		m_fNextRegroup_ms = time + Math.RandomFloat(1800, 3000);
		SLB_Contact enemy;
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (!IsKnownDead(contact) && Math.AbsFloat(contact.m_vPosition[1] - m_vFoot[1]) > 1 && contact.GetAge() < 12 && vector.DistanceXZ(contact.m_vPosition, m_vGoal) < TOP_DISTANCE)
				enemy = contact;
		}

		if (!enemy)
			return;

		array<SLB_Brain> soldiers = m_Group.GetSoldiers();
		for (int i = 0; i < soldiers.Count(); i++)
		{
			m_iRegroupMan++;
			if (m_iRegroupMan >= soldiers.Count())
				m_iRegroupMan = 0;

			SLB_Brain man = soldiers[m_iRegroupMan];
			vector view;
			if (!man || !man.IsHolding() || man.IsReloading() || !man.HasAmmoToSpare() || !FindStairView(man, view))
				continue;

			if (man.GetGun().IsMachineGun())
				man.Suppress(view, 3000);
			else
				man.Suppress(view, 1300);

			m_Group.Log(man.GetName() + " keeps the landing under fire");
			return;
		}
	}

	protected static const float REGROUP_FIRE_MS = 12000;
	protected float m_fRegroupEnd_ms;
	protected float m_fNextRegroup_ms;
	protected int m_iRegroupMan;
	protected int m_iStairTries;

	//------------------------------------------------------------------------------------------------
	//! His eyes have come over the edge of the next floor
	protected bool SeesNextFloor(notnull SLB_Brain soldier)
	{
		vector eye = soldier.GetPosition() + "0 1.5 0";
		foreach (vector place : m_House.m_aPlaces)
		{
			if (Math.AbsFloat(place[1] - m_vGoal[1]) < 0.6 && vector.Distance(place, eye) < SWEEP_VIEW && SLB_Utils.IsLineClear(eye, place + "0 0.5 0", soldier.GetEntity()))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateStairs(float time)
	{
		float elapsed = time - m_fStairs_ms;
		bool fighting;
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (contact.WasSeenWithin(2) && !IsKnownDead(contact) && vector.Distance(contact.m_vPosition, m_Point.GetPosition()) < ROOM_SIZE_MAX)
				fighting = true;
		}

		if (time > m_fNextLook_ms)
		{
			m_fNextLook_ms = time + 500;
			LookAround();
		}

		// Weapons up to where somebody could look down, each man from where he is
		if (time > m_fNextStairView_ms)
		{
			// One man after the other, each of them every 400 ms
			int climbers = m_aStack.Count();
			m_fNextStairView_ms = time + 400 / climbers;
			m_iStairView = (m_iStairView + 1) % climbers;
			SLB_Brain climber = m_aStack[m_iStairView];
			vector view;
			if (climber.m_bStairs && FindStairView(climber, view))
				climber.SetTaskWatch(view);

			SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_Point.GetEntity().FindComponent(SCR_CharacterControllerComponent));
			if (m_eStairs == SLB_EStairs.CLIMB && controller)
				m_Group.Log(string.Format("%1 on the stairs at height %2, weapon raised %3, blocked by a wall %4", m_Point.GetName(), m_Point.GetPosition()[1], controller.IsWeaponRaised(), controller.GetObstructionAlpha()));
		}

		// From the first shot on nobody waits for anybody
		BlindFireUp(time);
		SetStairRoles();
		if (fighting && !m_bPush)
			PushUp(time);

		switch (m_eStairs)
		{
			case SLB_EStairs.GATHER:
			{
				int near;
				foreach (SLB_Brain man : m_aStack)
				{
					if (vector.Distance(man.GetPosition(), m_vFoot) < 3.5 || vector.Distance(man.GetPosition(), man.GetPostPosition()) < 1)
						near++;
				}

				bool searched = SearchStairThrow();
				if (!searched)
					m_bHurry = true;

				// Most of them are enough after a few seconds, the last ones follow
				bool enough = near >= m_aStack.Count() || (elapsed > STAIR_SHORT_MS && near >= 2 && near * 2 >= m_aStack.Count());
				if ((!enough && elapsed < STAIR_GATHER_MS) || elapsed < 1500 || (!searched && elapsed < STAIR_GATHER_MS))
					return;

				if (m_bStairThrowFound)
				{
					m_iThrowRetries = 0;
					m_bStairThrowOut = false;
					ClearStairs(null);
					m_StairThrower.StartTask(SLB_ETaskType.CLEAR, m_vStairSpot, m_vStairTarget);
					m_Group.Log(string.Format("%1 goes to %2 for a grenade up the stairs at %3", m_StairThrower.GetName(), m_vStairSpot, m_vStairTarget));
					SetStairs(SLB_EStairs.THROW, time);
					return;
				}

				if (FragUpstairs(m_vGoal))
				{
					SetStairs(SLB_EStairs.FRAG, time);
					return;
				}

				Climb(time);
				return;
			}

			case SLB_EStairs.THROW:
			{
				// Other places in case it does not work from where he stands
				if (!m_bStairThrowOut)
					PrepareThrowPlaces();

				bool lost = !m_StairThrower || !m_aStack.Contains(m_StairThrower);
				array<SLB_Brain> himself = {};
				himself.Insert(m_StairThrower);
				if (!lost && !m_bStairThrowOut && vector.Distance(m_StairThrower.GetPosition(), m_vStairSpot) < 0.4 && m_Group.IsGrenadeSafe(m_vStairTarget, himself) && m_StairThrower.CanThrow(m_vStairTarget, SLB_EArmPose.NONE))
				{
					m_StairThrower.ThrowGrenade(m_vStairTarget, SLB_EArmPose.NONE);
					m_Group.Log(m_StairThrower.GetName() + " throws it up the stairs");
					m_bStairThrowOut = true;
					m_fStairs_ms = time;
					return;
				}

				// He never stands exactly where it was worked out: another place up there which works from here
				if (!lost && !m_bStairThrowOut && !m_aLandings.IsEmpty() && (vector.Distance(m_StairThrower.GetPosition(), m_vStairSpot) < 0.6 || (elapsed > 2500 && vector.Distance(m_StairThrower.GetPosition(), m_vStairSpot) < 2.5)))
				{
					for (int attempt = 0; attempt < 3; attempt++)
					{
						m_iReaim = (m_iReaim + 1) % m_aLandings.Count();
						vector other = m_aLandings[m_iReaim];
						if (vector.Distance(other, m_StairThrower.GetPosition()) < 3.5 || !m_Group.IsGrenadeSafe(other, himself) || !m_StairThrower.CanThrow(other, SLB_EArmPose.NONE))
							continue;

						m_vStairTarget = other;
						m_vStairSpot = m_StairThrower.GetPosition();
						break;
					}
				}

				if (!lost && m_bStairThrowOut && m_StairThrower.HasThrown())
				{
					ClearStairs(m_StairThrower);
					SetStairs(SLB_EStairs.FRAG, time);
					return;
				}

				if (!lost && elapsed < STAIR_THROW_MS && (!m_bStairThrowOut || elapsed < 1000 || m_StairThrower.IsThrowing()))
					return;

				// Something came in the way while he drew his arm back: again from here, at another place
				if (!lost && m_bStairThrowOut && m_iThrowRetries < 2)
				{
					m_iThrowRetries++;
					m_bStairThrowOut = false;
					m_vStairSpot = m_StairThrower.GetPosition();
					m_fStairs_ms = time - STAIR_THROW_MS + 3500;
					return;
				}

				m_Group.Log("no grenade went up the stairs");
				if (!lost)
					m_StairThrower.CancelThrow();

				Climb(time);
				return;
			}

			case SLB_EStairs.FRAG:
			{
				bool gone = !m_StairThrower || !m_aStack.Contains(m_StairThrower) || m_StairThrower.HasGrenadeExploded() || (!m_StairThrower.IsThrowing() && !m_StairThrower.IsGrenadeTracked());
				if (elapsed < 1000 || (!gone && elapsed < 12000))
					return;

				Climb(time);
				return;
			}

			case SLB_EStairs.LOOK:
			{
				if (elapsed < 700)
					return;

				// From here it goes over the edge, and the floor protects all who are below it
				if (!m_bLookFrag)
				{
					m_bLookFrag = true;
					if (FragUpstairs(m_vGoal))
					{
						SetStairs(SLB_EStairs.FRAG, time);
						return;
					}
				}

				if (elapsed < STAIR_LOOK_MS)
					return;

				Climb(time);
				return;
			}
		}

		FollowPoint();

		if (Math.AbsFloat(m_Point.GetPosition()[1] - m_vGoal[1]) < 0.4)
		{
			m_Group.Log(m_Point.GetName() + " is up, they clear this floor now");
			EndStairs();
			LookAround();
			FillSweep();
			NextSweep(time);
			return;
		}

		if (!m_bLooked && !m_bPush && Math.AbsFloat(m_Point.GetPosition()[1] - m_vFoot[1]) > 0.3 && SeesNextFloor(m_Point))
		{
			m_bLooked = true;
			SetStairs(SLB_EStairs.LOOK, time);
			m_Point.StartTask(SLB_ETaskType.CLEAR, m_Point.GetPosition(), m_Point.GetTaskWatch());
			m_Group.Log(m_Point.GetName() + " stops below the edge and looks over it");
			return;
		}

		// Somebody is further up than the one who leads and stands in his way: then he leads
		if (m_iHandOvers < 5 && time - m_fStuck_ms > 800 && time > m_fNextHandOver_ms)
		{
			m_fNextHandOver_ms = time + 800;
			float mine = GetClimbScore(m_Point);
			foreach (SLB_Brain man : m_aStack)
			{
				if (man == m_Point || GetClimbScore(man) > mine - 0.5)
					continue;

				m_iHandOvers++;
				Climb(time);
				return;
			}
		}

		// Stuck: another place on that floor may be reachable
		if (vector.Distance(m_Point.GetPosition(), m_vStuck) > 0.4)
		{
			m_vStuck = m_Point.GetPosition();
			m_fStuck_ms = time;
		}

		if (elapsed > STAIR_CLIMB_MS || (elapsed > STAIR_STUCK_MS && time - m_fStuck_ms > STAIR_STUCK_MS))
		{
			m_Group.Log(string.Format("nobody got up to %1, %2 stood at %3", m_vGoal, m_Point.GetName(), m_Point.GetPosition()));
			SLB_WalkMap walk = SLB_WalkMap.FindReady(m_Point.GetPosition(), m_vGoal);
			if (walk && SLB_Perf.s_bLog)
				Print("[SLB CROSS] his way was " + walk.DescribeWay(m_Point.GetPosition(), m_vGoal));

			EndStairs();
			m_aSeen.Insert(m_vGoal);
			FillSweep();
			NextSweep(time);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void EndStairs()
	{
		m_eStairs = SLB_EStairs.NONE;
		m_bStairs = false;
		m_bPush = false;
		m_iSwept = 0;
		foreach (SLB_Brain man : m_aStack)
		{
			man.m_bStairs = false;
			man.m_bPush = false;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Where the shots came from, as far as anybody knows
	protected vector FindShotOrigin(notnull SLB_Brain soldier)
	{
		SLB_Contact best;
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (!IsKnownDead(contact) && contact.GetAge() < 8 && vector.Distance(contact.m_vPosition, soldier.GetPosition()) < 2 * ROOM_SIZE_MAX && (!best || contact.GetAge() < best.GetAge()))
				best = contact;
		}

		vector eye = soldier.GetPosition() + "0 1.5 0";
		if (best && SLB_Utils.IsLineClear(eye, best.m_vPosition + "0 1.2 0", soldier.GetEntity()))
			return best.m_vPosition + "0 1.2 0";

		vector view;
		if (m_eStairs != SLB_EStairs.NONE && FindStairView(soldier, view))
			return view;

		if (best)
			return soldier.FindOpenView(best.m_vPosition + "0 1.2 0");

		return soldier.GetTaskWatch();
	}

	//------------------------------------------------------------------------------------------------
	//! The man behind the one who fell fires at once
	protected void CoverCasualty(int index)
	{
		// Two can go down in the same moment: whoever is next in line and still there
		SLB_Brain next;
		for (int i = 0; i < m_aStack.Count(); i++)
		{
			SLB_Brain man = m_aStack[(index + i) % m_aStack.Count()];
			if (man && SLB_Utils.IsAlive(man.GetEntity()))
			{
				next = man;
				break;
			}
		}

		if (!next)
			return;

		next.Suppress(FindShotOrigin(next), SUPPRESS_MS);
		m_Group.Log(next.GetName() + " fires for the one who was hit");
	}

	protected static const float SUPPRESS_MS = 2200;
	protected static const float ENGAGE_MS = 1500;
	protected float m_fNextEngage_ms;
	protected bool m_bPush;
	protected int m_iStairStart;

	//------------------------------------------------------------------------------------------------
	//! Somebody is on this floor: all go at him, each from another side, and the sweep goes on afterwards
	protected void Engage(float time, notnull SLB_Contact contact)
	{
		m_fStep_ms = time;
		if (time < m_fNextEngage_ms)
			return;

		m_fNextEngage_ms = time + ENGAGE_MS;
		m_Point = m_aStack[0];
		foreach (SLB_Brain man : m_aStack)
		{
			if (vector.Distance(man.GetPosition(), contact.m_vPosition) < vector.Distance(m_Point.GetPosition(), contact.m_vPosition))
				m_Point = man;
		}

		m_vGoal = contact.m_vPosition;
		m_aMovers.Clear();
		m_aMovers.Insert(m_Point);
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(m_Point.GetPosition(), contact.m_vPosition));
		int side = 1;
		foreach (SLB_Brain soldier : m_aStack)
		{
			vector place = contact.m_vPosition;
			string role = "goes at him";
			if (soldier != m_Point)
			{
				vector onNavmesh;
				float shift = 1.6 * side;
				side = -side;
				if (soldier.FindOnNavmesh(m_Point.GetPosition() + right * shift, 0.6, onNavmesh))
					place = onNavmesh;

				role = "fires beside the point man";
			}

			soldier.StartTask(SLB_ETaskType.CLEAR, place, contact.m_vPosition + "0 1.2 0");
			soldier.m_sRole = role;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected vector m_vPausedGoal;
	protected float m_fPaused_ms;
	protected float m_fSweepWas_ms;
	protected static const float PAUSE_MAX_MS = 8000;
	protected int m_iOutside;
	protected ref array<SLB_Brain> m_aSecond = {};	//!< The other pair, with a room of its own
	protected vector m_vSecond;
	protected float m_fSecond_ms;
	protected float m_fNextSecond_ms;
	protected static const float SECOND_MS = 12000;
	protected static const float SECOND_APART = 3;

	//------------------------------------------------------------------------------------------------
	//! The other pair does not wait in its room until the first one is through: it goes on to the next one
	protected void UpdateSecond(float time)
	{
		if (m_aSecond.IsEmpty() || time < m_fNextSecond_ms)
			return;

		m_fNextSecond_ms = time + 400;
		for (int i = m_aSecond.Count() - 1; i >= 0; i--)
		{
			SLB_Brain man = m_aSecond[i];
			if (!man || !m_aStack.Contains(man) || man == m_Point || !man.IsFit() || man.GetTask() != SLB_ETaskType.CLEAR)
				m_aSecond.RemoveOrdered(i);
		}

		if (m_aSecond.IsEmpty())
			return;

		SLB_Brain lead = m_aSecond[0];
		if (!lead.IsAtTask())
			return;

		vector me = lead.GetPosition();
		bool there = vector.Distance(me, m_vSecond) < SWEEP_ARRIVED || IsSeenFromNear(lead, m_vSecond);
		if (!there && time - m_fSecond_ms < SECOND_MS)
			return;

		// A look around in there before they go on
		if (there && time - m_fSecond_ms < 1500)
			return;

		if (!m_aSeen.Contains(m_vSecond))
			m_aSeen.Insert(m_vSecond);

		vector next;
		float best = 18;
		foreach (vector place : m_aSweep)
		{
			if (m_aSeen.Contains(place) || vector.Distance(place, m_vGoal) < SECOND_APART || Math.AbsFloat(place[1] - me[1]) > 1.2)
				continue;

			vector unused;
			float order = GetSweepOrder(me, place);
			if (order >= best || FindShutDoor(me, place, unused))
				continue;

			best = order;
			next = place;
		}

		if (best >= 18)
		{
			// Nothing left for them on this floor: one covers, the others with him
			m_aSecond.Clear();
			return;
		}

		m_vSecond = next;
		m_fSecond_ms = time;
		vector ground;
		SLB_WalkMap walk = GetWalkMap(next);
		if (walk && walk.Snap(next, ground))
			next = ground;

		foreach (int number, SLB_Brain other : m_aSecond)
		{
			vector position = next;
			vector behind;
			if (number > 0 && other.FindOnNavmesh(next + SLB_Utils.DirectionXZ(next, me) * (1.4 * number), 1, behind) && SLB_Utils.IsLineClear(next + "0 1.2 0", behind + "0 1.2 0"))
				position = behind;

			other.StartTask(SLB_ETaskType.CLEAR, position, next + "0 1.1 0");
		}

		m_Group.Log(string.Format("%1 has seen that room and goes on to %2", lead.GetName(), next));
	}

	//------------------------------------------------------------------------------------------------
	//! From the doorway he sees all the way to it: that counts as having been there
	protected bool IsSeenFromNear(notnull SLB_Brain man, vector place)
	{
		return m_aSeen.Contains(place) && vector.Distance(man.GetPosition(), place) < SEEN_NEAR && SLB_Utils.IsLineClear(man.GetPosition() + "0 1.5 0", place + "0 0.6 0", man.GetEntity());
	}

	protected static const float SEEN_NEAR = 2.8;

	//------------------------------------------------------------------------------------------------
	protected void UpdateSweep(float time)
	{
		if (m_eStairs != SLB_EStairs.NONE)
		{
			UpdateStairs(time);
			return;
		}

		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (!contact.WasSeenWithin(2) || IsKnownDead(contact) || vector.Distance(contact.m_vPosition, m_aStack[0].GetPosition()) > ROOM_SIZE_MAX)
				continue;

			// Somebody upstairs is for the stairs
			if (Math.AbsFloat(contact.m_vPosition[1] - m_aStack[0].GetPosition()[1]) > 1.5)
				continue;

			Engage(time, contact);
			return;
		}

		// What comes next is a lot of looking at the house: one part of it in a frame
		if (m_iChoosing == 1)
		{
			m_iChoosing = 2;
			FillSweep();
			return;
		}

		if (m_iChoosing == 2)
		{
			m_iChoosing = 0;
			NextSweep(time);
			return;
		}

		if (time > m_fNextLook_ms)
		{
			m_fNextLook_ms = time + 500;
			LookAround();
		}

		HandOverLead(time);
		FollowPoint();
		UpdateSecond(time);

		// Whoever fights or reloads on his way does not lose the room for it, up to a limit
		if (m_vPausedGoal != m_vGoal)
		{
			m_vPausedGoal = m_vGoal;
			m_fPaused_ms = 0;
		}

		if (m_Point && !m_Point.IsAtTask() && m_fPaused_ms < PAUSE_MAX_MS)
		{
			float pause = Math.Clamp(time - m_fSweepWas_ms, 0, 500);
			m_fPaused_ms += pause;
			m_fStep_ms = Math.Min(m_fStep_ms + pause, time);
			m_fPointWas_ms = time;
		}

		m_fSweepWas_ms = time;
		if (m_Point && (vector.Distance(m_Point.GetPosition(), m_vPointWas) > 0.35 || time - m_fStep_ms < 200))
		{
			m_vPointWas = m_Point.GetPosition();
			m_fPointWas_ms = time;
		}

		// Whoever stands for two seconds is stuck: something else, not the whole wait
		// Whoever comes from outside has the whole way around the house before him
		bool outside = m_Point && !SLB_Utils.IsIndoors(m_Point.GetPosition());
		// The way may lead around half the floor, and a gap in the walking data takes him a moment
		float patience = 3500;
		float stepTime = SWEEP_STEP_MS;
		if (m_vWayGoal != m_vGoal && m_Point)
		{
			m_vWayGoal = m_vGoal;
			m_fWayTime_ms = 0;
			SLB_WalkMap walk = GetWalkMap(m_vGoal);
			if (walk)
				m_fWayTime_ms = 4000 + 900 * Math.Max(0, walk.GetWay(m_Point.GetPosition(), m_vGoal));
		}

		// Whoever gets on is not hurried: he may have had to let somebody through a door
		stepTime = Math.Clamp(1.5 * m_fWayTime_ms, 1.6 * SWEEP_STEP_MS, 25000);
		if (outside)
		{
			patience = 5000;
			stepTime = 25000;
		}

		// Another one of them went ahead of him: the room is seen to all the same
		bool other;
		foreach (SLB_Brain man : m_aStack)
		{
			if (man != m_Point && vector.Distance(man.GetPosition(), m_vGoal) < SWEEP_ARRIVED && time - m_fStep_ms > 1000)
				other = true;
		}

		// A room which he looks into from the doorway needs no walk to its middle
		if (m_Point && time - m_fStep_ms > 1000 && IsSeenFromNear(m_Point, m_vGoal))
			other = true;

		bool stuck = !other && time - m_fPointWas_ms > patience;
		if (!other && !stuck && m_Point && m_aStack.Contains(m_Point) && vector.Distance(m_Point.GetPosition(), m_Point.GetPostPosition()) > SWEEP_ARRIVED && time - m_fStep_ms < stepTime)
			return;

		// He was there or cannot get there. Either way it is done, or they would try for ever.
		// Only a room somebody was in front of counts, not one he never came near.
		if (outside)
			m_iOutside++;

		if (!m_aSeen.Contains(m_vGoal) && (!outside || m_iOutside > 4))
			m_aSeen.Insert(m_vGoal);

		if (!other && (time - m_fStep_ms >= stepTime || (stuck && m_Point && vector.Distance(m_Point.GetPosition(), m_Point.GetPostPosition()) > SWEEP_ARRIVED)))
		{
			m_Group.Log(string.Format("nobody got to %1, stuck %2, stood at %3", m_vGoal, stuck, m_vPointWas));
			SLB_WalkMap way = GetWalkMap(m_vGoal);
			if (way && SLB_Perf.s_bLog)
				Print("[SLB CROSS] his way was " + way.DescribeWay(m_vPointWas, m_vGoal));
		}

		if (m_Point && SLB_Perf.s_bLog)
			m_Group.Log(string.Format("room %1 took %2 s, %3 s of it %4 was busy, other %5, stuck %6, still to see %7", m_vGoal, (time - m_fRoom_ms) / 1000, m_fPaused_ms / 1000, m_Point.GetName(), other, stuck, m_aSweep.Count()) + ", now " + m_Point.GetReport());

		LookAround();
		m_iChoosing = 1;
	}

	protected float m_fRoom_ms;	//!< When they set out for this room

	protected int m_iChoosing;	//!< Steps on the way to the next room, 0: has one

	//------------------------------------------------------------------------------------------------
	//! Nobody left whom the group believes to be alive in there
	protected bool IsRoomClear()
	{
		foreach (SLB_Contact contact : m_Group.GetContacts())
		{
			if (vector.Distance(contact.m_vPosition, m_vEnemy) < ROOM_SIZE_MAX && Math.AbsFloat(contact.m_vPosition[1] - m_vEnemy[1]) < 2 && !IsKnownDead(contact))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	SLB_EBreachPhase GetPhase()
	{
		return m_ePhase;
	}
}
