//! His part in clearing a house. The squad gives it, staying alive still comes first.
class SLB_DoTask : SLB_Decision
{
	override float GetHighest() { return 88; }

	protected int m_iBlind;
	protected bool m_bIndoors;
	protected float m_fNextIndoors_ms;
	protected float m_fSlow_ms;
	protected float m_fHurry_ms;

	protected static const float DOOR_FIGHT_DISTANCE = 12;

	override string GetName()
	{
		return typename.EnumToString(SLB_ETaskType, m_Brain.GetTask());
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Contact contact = m_Brain.GetMain();
		bool visible = contact && contact.m_bVisible;
		switch (m_Brain.GetTask())
		{
			case SLB_ETaskType.STACK:
			{
				// Somebody comes out at them: fight him first
				if (visible && !m_Brain.IsDoorLean() && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < DOOR_FIGHT_DISTANCE)
					return 50;

				m_sReason = "waits beside the entrance";
				if (m_Brain.IsDoorLean())
					m_sReason = "leans around the frame and looks in";
				else if (m_Brain.IsBlindTask())
					m_sReason = "fires around the frame";
				return 84;
			}
			case SLB_ETaskType.ASSAULT:
				m_sReason = "goes in";
				if (m_Brain.FightsForHimself())
					return 30;

				return 88;
			case SLB_ETaskType.CLEAR:
				m_sReason = "clears the next room";
				if (m_Brain.m_sRole != "")
					m_sReason = m_Brain.m_sRole;
				return 88;
			case SLB_ETaskType.HOLD:
				m_sReason = "covers the way somebody could come";
				if (m_Brain.FightsForHimself())
					return 30;

				return 79;
		}

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("the squad needs him");
		m_Body.m_fLean = 0;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_ETaskType task = m_Brain.GetTask();
		SLB_Contact contact = m_Brain.GetMain();
		vector goal = m_Brain.GetPostPosition();
		float left = vector.Distance(m_Brain.GetPosition(), goal);
		bool visible = contact && contact.m_bVisible;
		bool there = left < 0.45 || m_Brain.IsSettled(goal);
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_fLean = 0;

		// Upright and weapon up: nobody crawls through a door
		m_Body.m_eStance = ECharacterStance.STAND;
		if (task == SLB_ETaskType.HOLD && there && !visible)
			m_Body.m_eStance = ECharacterStance.CROUCH;

		if (m_Brain.IsMoveFailing())
			m_Brain.OpenDoorAhead();

		if (time > m_fNextIndoors_ms)
		{
			m_fNextIndoors_ms = time + 500;
			m_bIndoors = SLB_Utils.IsIndoors(m_Brain.GetPosition());
		}

		// Stops to shoot, except in the doorway where the others are behind him
		if (visible && task != SLB_ETaskType.ASSAULT && task != SLB_ETaskType.STACK && !m_Brain.m_bPush)
			m_Body.Stop();
		else if (there)
			m_Body.Stop();
		else if (((task == SLB_ETaskType.STACK || task == SLB_ETaskType.HOLD) && !m_bIndoors) || task == SLB_ETaskType.ASSAULT || m_Brain.m_bPush)
			m_Body.MoveTo(goal, EMovementType.RUN);
		else
			m_Body.MoveTo(goal, EMovementType.WALK);

		// Creeping through the doorway costs lives: weapon down for a moment and get in
		if (task != SLB_ETaskType.ASSAULT || visible || there || m_Brain.GetSpeed() > 0.8)
			m_fSlow_ms = time;

		if (time - m_fSlow_ms > 900)
		{
			m_fSlow_ms = time;
			m_fHurry_ms = time + 1500;
			m_Brain.Log("is too slow in the doorway, sprints in");
		}

		// Along the wall up to the door he runs, the weapon comes up before the doorway
		if (task == SLB_ETaskType.ASSAULT && !visible && !m_bIndoors && left > 4)
			m_fHurry_ms = time + 100;

		if (time < m_fHurry_ms && task == SLB_ETaskType.ASSAULT && !visible && !there)
		{
			m_Body.MoveTo(goal, EMovementType.SPRINT);
			m_Gun.Down();
			return;
		}

		if (task == SLB_ETaskType.STACK && m_Brain.IsBlindTask())
		{
			m_Body.Stop();
			m_Body.m_ePose = m_Brain.GetBlindPose();
			m_Gun.Shoot(m_Brain.GetBlindTarget(), true);
			m_iBlind = m_Gun.m_iBlindShots;
			return;
		}

		if (task == SLB_ETaskType.STACK && m_Brain.IsDoorLean() && left < 0.7)
			m_Body.m_fLean = m_Brain.GetDoorLean();

		if (visible)
		{
			m_Gun.Shoot(contact.GetAimPoint());
			return;
		}

		// Rifle up over his head and a long burst at the landing
		if (m_Brain.m_bStairs && m_Brain.IsBlindTask())
		{
			m_Body.Stop();
			m_Body.m_ePose = m_Brain.GetBlindPose();
			m_Gun.Shoot(m_Brain.GetBlindTarget(), true);
			m_iBlind = m_Gun.m_iBlindShots;
			return;
		}

		if (m_iBlind > 0)
		{
			m_Brain.Log(string.Format("fired %1 rounds blind, wait '%2'", m_iBlind, m_Gun.m_sWait));
			m_iBlind = 0;
		}

		if (m_Brain.IsSuppressing())
		{
			m_Gun.Shoot(m_Brain.GetSuppressTarget());
			return;
		}

		// Up the stairs the weapon points to where somebody could look down, and fires there first
		if (task == SLB_ETaskType.CLEAR && m_Brain.m_bStairs)
		{
			if (!m_Gun.PreFireAt(contact, m_Brain.GetTaskWatch()))
				m_Gun.Watch(m_Brain.GetTaskWatch());

			return;
		}

		// At the corner where somebody could wait
		if (task != SLB_ETaskType.STACK && m_Gun.PreFire(contact, 20))
			return;

		// Beside the entrance he does not only wait: whoever he saw a moment ago is about to show up there again
		if (task == SLB_ETaskType.STACK && contact && !contact.m_bVisible && contact.GetSeenAge() < STACK_SEEN_S && m_Brain.GetTurn(SLB_Utils.DirectionXZ(m_Brain.GetPosition(), contact.m_vPosition)) < 60
			&& SeesWatch(contact.GetAimPoint(), time) && m_Gun.PreFireAt(contact, contact.GetAimPoint()))
			return;

		// Through the door towards somebody who is known to be in there
		if (task == SLB_ETaskType.ASSAULT && !there && left < 9 && contact && contact.GetAge() < 45 && Math.AbsFloat(contact.m_vPosition[1] - m_Brain.GetPosition()[1]) < 1.6
			&& vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < 16 && m_Gun.FireAhead(m_Brain.GetTaskWatch()))
			return;

		// On the way through the house towards what comes next, not towards somebody upstairs
		vector watch = m_Brain.GetTaskWatch();
		if (task == SLB_ETaskType.STACK && m_Brain.GetSquad())
			watch = m_Brain.GetSquad().GetStackWatch(m_Brain, watch);

		if ((task == SLB_ETaskType.STACK || task == SLB_ETaskType.HOLD) && left > 6 && !m_bIndoors)
			m_Gun.Down();
		else if (task == SLB_ETaskType.STACK || task == SLB_ETaskType.ASSAULT || SeesWatch(watch, time))
			m_Gun.Watch(watch);
		else if (!there && task == SLB_ETaskType.CLEAR && left > 1.5)
			m_Gun.Watch(m_Brain.FindOpenViewWalking(goal + "0 1.2 0"));
		else
			m_Gun.Watch(m_Brain.FindOpenViewSlow(watch));
	}

	protected static const float STACK_SEEN_S = 6;
	protected vector m_vSeesFor;
	protected bool m_bSees;
	protected float m_fNextSees_ms;
	protected static const float SEES_MS = 100;

	//------------------------------------------------------------------------------------------------
	protected bool SeesWatch(vector watch, float time)
	{
		if (time < m_fNextSees_ms && vector.Distance(watch, m_vSeesFor) < 0.3)
			return m_bSees;

		m_fNextSees_ms = time + SEES_MS;
		m_vSeesFor = watch;
		m_bSees = m_Brain.SeesFromHeight(watch, 1.5);
		return m_bSees;
	}
}

//! A grenade for somebody who hides
class SLB_Frag : SLB_Decision
{
	override float GetHighest() { return 95; }

	protected float m_fNext_ms;
	protected vector m_vTarget;
	protected vector m_vPlace;		//!< From here nothing is in the way
	protected bool m_bSteps;
	protected SLB_EArmPose m_ePose;	//!< Around the edge, or straight on

	protected static const float MIN = 5;
	protected static const float MAX = 32;
	protected static const float NEXT_TO_HIM = 5;
	protected static const float FLOOR = 1.2;		//!< Nobody runs down the stairs to throw from a window there
	protected static const float MET = 12;
	protected static const float AGE_S = 12;

	override string GetName()
	{
		return "GRENADE OUT";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		if (active)
		{
			// Somebody turns up in front of him on the way: the rifle, not the grenade
			SLB_Contact close = m_Brain.GetMain();
			bool met = close && close.m_bVisible && vector.Distance(close.m_vPosition, m_Brain.GetPosition()) < MET;
			if (m_bSteps && GetDuration() < 8 && !m_Brain.IsMoveFailing() && !met)
				return 95;

			if (m_Brain.IsThrowing() && !m_Brain.IsThrowDone())
				return 95;

			return 0;
		}

		float time = SLB_Utils.GetTime();
		SLB_Contact contact = m_Brain.GetMain();
		SLB_Squad squad = m_Brain.GetSquad();
		if (time < m_fNext_ms || !squad || (contact && contact.m_bVisible) || !IsFree())
			return 0;

		m_fNext_ms = time + CHECK_MS;
		int measure = SLB_Perf.Start();
		bool stairs = FindStairThrow(contact, time);
		SLB_Perf.Stop("    throw stairs", measure);
		if (stairs)
			return 95;

		SLB_Loss loss = squad.FindLoss(m_Brain.GetPosition(), LOSS_AGE_S);

		// The one who did it is not there any more, as far as anybody knows
		if (loss && (!contact || !IsWorth(contact)) && loss.GetAge() > 15)
			loss = null;

		// They are in the house and fire down the hallway: that is when one goes around the corner
		bool inside = SLB_Utils.IsIndoors(m_Brain.GetPosition());
		bool hallway = squad.IsStationary() && inside && contact && contact.GetAge() < 6 && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < 16
			&& Math.AbsFloat(contact.m_vPosition[1] - m_Brain.GetPosition()[1]) < 1.5 && (SLB_Utils.IsIndoors(contact.m_vPosition) || m_Knowledge.IsShotAt(3));
		if (!loss && (!contact || (contact.m_bCanHurt && !hallway && m_Knowledge.IsShotAt(1.5)) || !IsWorth(contact)))
			return 0;

		vector enemy;
		if (contact && IsWorth(contact))
			enemy = contact.m_vPosition;
		else
			enemy = GuessShooter(loss);

		if (IsNearMates(enemy + "0 0.2 0"))
			return 0;

		string why;
		float wish = GetWish(contact, loss, enemy, why);
		float needed = WISH_MIN;
		if (squad.IsStationary())
			needed = 0.5;

		if (hallway)
		{
			wish += 0.2;
			if (m_Knowledge.IsShotAt(4))
			{
				wish += 0.25;
				why = "they are in and fire down the hallway";
			}
		}

		if (wish < needed)
			return 0;

		// No grenade in his pocket: at least nobody follows without a shot
		float distance = vector.Distance(enemy, m_Brain.GetPosition());
		float nearest = MIN;
		if (squad.IsStationary() && !SLB_Utils.IsLineClear(m_Brain.GetPosition() + "0 1 0", enemy + "0 0.5 0", m_Brain.GetEntity()))
			nearest = NEAREST_WALL;

		if (distance < nearest || distance > MAX || m_Brain.IsReloading() || (m_Knowledge.IsShotAt(0.5) && !hallway) || !m_Brain.HasGrenade())
		{
			FireInstead(time, loss, enemy);
			return 0;
		}

		// The search for a free way takes hundreds of looks: one man at a time, and never long enough to be noticed.
		// The next time he goes on where he stopped.
		if (time - s_fSearched_ms < 120 && time >= s_fSearched_ms)
			return 0;

		// Nothing has changed since all ways were tried in vain
		if (time - m_fVain_ms < VAIN_MS && time >= m_fVain_ms && vector.Distance(enemy, m_vVainTarget) < VAIN_MOVED && vector.Distance(m_Brain.GetPosition(), m_vVainFrom) < VAIN_MOVED)
		{
			m_fNext_ms = time + 1000;
			FireInstead(time, loss, enemy);
			return 0;
		}

		s_fSearched_ms = time;
		m_iSince = System.GetTickCount();
		m_fNext_ms = time + 2000;
		m_vTarget = enemy + "0 0.2 0";
		m_sReason = why;
		m_bSteps = false;
		m_bCutShort = false;
		m_vHole = vector.Zero;
		m_Brain.m_fThrowDrop = 0;
		bool doorway = m_Brain.IsInDoorway(m_Brain.GetPosition());
		m_ePose = SLB_EArmPose.NONE;
		if (!(inside && (hallway || doorway) && FindSideThrow(enemy)) && (doorway || (!m_Brain.CanThrow(m_vTarget, SLB_EArmPose.NONE) && !FindSpotNextToHim(enemy))) && !FindPlaceToThrow(enemy))
		{
			m_Brain.Log(string.Format("wants to throw (%1, wish %2), no free way to %3", why, wish, enemy));
			if (m_bCutShort || IsTimeUp())
				m_iVain = 0;
			else
				m_iVain++;

			// Upright and from the hip, both to the end
			if (m_iVain >= 2)
			{
				m_iVain = 0;
				m_fVain_ms = time;
				m_vVainTarget = enemy;
				m_vVainFrom = m_Brain.GetPosition();
			}

			FireInstead(time, loss, enemy);
			return 0;
		}

		// Not over the hatch
		if (m_bSteps && m_Brain.m_bOnRoof && !SLB_RoofMan.IsRoofBetween(m_Brain.GetPosition(), m_vPlace, m_Brain.GetEntity()))
			return 0;

		if (!squad.RequestGrenade(m_vTarget, loss != null))
		{
			m_Brain.Log(string.Format("wants to throw (%1, wish %2), not safe or too early at %3", why, wish, m_vTarget));
			FireInstead(time, loss, enemy);
			return 0;
		}

		if (loss)
			loss.m_iAnswers++;

		m_Brain.Log(string.Format("decides to throw: %1, wish %2, at %3", why, wish, m_vTarget));
		return 95;
	}

	protected float m_fNextStair_ms;
	protected static float s_fSearched_ms;
	protected static const int SEARCH_MS = 6;
	protected static const float VAIN_MS = 10000;
	protected static const float VAIN_MOVED = 1.2;
	protected float m_fVain_ms = -100000;
	protected bool m_bCutShort;
	protected int m_iVain;
	protected vector m_vVainTarget;
	protected vector m_vVainFrom;
	protected int m_iSince;
	protected int m_iWindow;		//!< He stopped at this one
	protected int m_iHole;
	protected bool m_bDrop;

	protected bool IsTimeUp()
	{
		return System.GetTickCount(m_iSince) >= SEARCH_MS;
	}

	//------------------------------------------------------------------------------------------------
	//! They are at the foot of the stairs he holds: it only has to fall down to them, the floor he stands on takes the splinters
	protected bool FindStairThrow(SLB_Contact contact, float time)
	{
		SLB_Stair stair = m_Brain.GetStair();
		if (!stair || time < m_fNextStair_ms || !contact || contact.GetAge() > 10 || !m_Brain.GetStairGuard().IsForStair(contact) || m_Brain.IsReloading() || !m_Brain.HasGrenade())
			return false;

		vector spot = m_Brain.GetStairGuard().GetSpot();
		if (vector.Distance(spot, m_Brain.GetPosition()) > 1.5 || vector.Distance(contact.m_vPosition, spot) > 16)
			return false;

		m_fNextStair_ms = time + 1500;
		m_iSince = System.GetTickCount() + SEARCH_MS;	// Twice as long: there are few better throws
		vector foot = stair.m_vFoot + "0 0.2 0";
		vector down = SLB_Utils.DirectionXZ(stair.m_vTop, stair.m_vFoot);
		array<vector> goals = {foot, foot + down * 0.8, vector.Lerp(foot, stair.m_vTop, 0.2) + "0 0.2 0"};
		array<vector> places = {m_Brain.GetPosition(), stair.m_vTop, spot};
		array<SLB_EArmPose> poses = {SLB_EArmPose.NONE};
		int side = m_Brain.GetStairGuard().GetSide();
		if (side > 0)
			poses.InsertAt(SLB_EArmPose.RIGHT, 0);
		else if (side < 0)
			poses.InsertAt(SLB_EArmPose.LEFT, 0);

		m_vHole = vector.Zero;
		m_Brain.m_fThrowDrop = 0;
		m_Brain.m_bThrowUpright = true;
		bool found;
		foreach (vector place : places)
		{
			foreach (SLB_EArmPose pose : poses)
			{
				foreach (vector goal : goals)
				{
					// Out in the open above them only when nobody fires up
					if (found || IsTimeUp() || (place == stair.m_vTop && m_Knowledge.IsShotAt(3)) || !m_Brain.CanThrowFrom(place, goal, pose))
						continue;

					m_vPlace = place;
					m_vTarget = goal;
					m_ePose = pose;
					found = true;
				}
			}
		}

		m_Brain.m_bThrowUpright = false;
		if (!found)
		{
			m_Brain.Log(string.Format("no throw down the stairs from %1 to %2, side %3, in the way: %4", spot, foot, side, SLB_Utils.FindAnythingBetween(spot + "0 1.75 0", foot + "0 0.3 0", m_Brain.GetEntity())));
			m_fNextStair_ms = time + 6000;
			return false;
		}

		if (IsNearMates(m_vTarget) || !m_Brain.GetSquad().RequestGrenade(m_vTarget, false))
			return false;

		m_fNextStair_ms = time + 9000;
		m_bSteps = true;
		m_sReason = "throws it down the stairs";
		m_Brain.Log(string.Format("decides to throw: down the stairs at %1, pose %2", m_vTarget, m_ePose));
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! From behind the wall beside an opening, only the arm goes around the edge
	protected bool FindSideThrow(vector enemy)
	{
		vector me = m_Brain.GetPosition();
		array<vector> goals = {};
		vector danger;
		if (m_Brain.FindDangerPoint(enemy, danger))
			goals.Insert(Vector(danger[0], enemy[1] + 0.2, danger[2]));

		goals.Insert(enemy + "0 0.2 0");
		if (!goals.IsEmpty())
			goals.Insert(vector.Lerp(goals[0], enemy + "0 0.2 0", 0.5));

		array<vector> places = {};
		m_Brain.FindLikelyPlaces(enemy, places);
		foreach (vector likely : places)
		{
			if (goals.Count() < 6 && vector.Distance(likely, enemy) < NEXT_TO_HIM)
				goals.Insert(Vector(likely[0], enemy[1] + 0.2, likely[2]));
		}

		foreach (vector goal : goals)
		{
			vector spot;
			int side;
			if (IsTimeUp() || vector.Distance(goal, me) < 3.5 || !m_Brain.FindLeanSpotAt(me, goal + "0 1 0", 3.2, spot, side) || vector.Distance(goal, spot) < 3.5)
				continue;

			SLB_EArmPose pose = SLB_EArmPose.RIGHT;
			if (side < 0)
				pose = SLB_EArmPose.LEFT;

			m_Brain.m_bThrowUpright = true;
			bool free = m_Brain.CanThrowFrom(spot, goal, pose);
			m_Brain.m_bThrowUpright = false;
			if (!free)
				continue;

			m_vPlace = spot;
			m_vTarget = goal;
			m_ePose = pose;
			m_bSteps = true;
			m_sReason = "throws it around the corner from behind the wall";
			return true;
		}

		return false;
	}

	protected vector m_vHole;

	//------------------------------------------------------------------------------------------------
	//! Out of his own window at those below it, or from outside into the room where he was shot at from
	protected bool FindHoleThrow(vector enemy)
	{
		vector me = m_Brain.GetPosition();
		SLB_Squad squad = m_Brain.GetSquad();
		bool inside = SLB_Utils.IsIndoors(me);
		bool enemyInside = SLB_Utils.IsIndoors(enemy);
		if (inside == enemyInside || (inside && m_Knowledge.IsShotAt(0.8)))
			return false;

		SLB_PostSet house;
		if (inside)
			house = squad.FindBuildingAt(me);
		else
			house = squad.FindBuildingAt(enemy);

		SLB_Holes holes = SLB_Holes.Get(house);
		if (!holes)
			return false;

		array<float> steps;
		if (inside)
			steps = {0.9, 1.4, 2};
		else
			steps = {4, 5.5, 7, 9, 11};

		float best = float.MAX;
		int tries;
		int number = holes.m_aHoles.Count();
		for (int h = 0; h < number && !IsTimeUp(); h++)
		{
			m_iHole = (m_iHole + 1) % number;
			SLB_Hole hole = holes.m_aHoles[m_iHole];
			array<vector> targets = {};
			if (inside)
			{
				float height = hole.m_vPosition[1] - me[1];
				if (vector.DistanceXZ(hole.m_vPosition, me) > 7 || height < 0.6 || height > 2.2 || vector.DistanceXZ(hole.m_vPosition, enemy) > 32)
					continue;

				vector towards = SLB_Utils.DirectionXZ(hole.m_vPosition, enemy);
				float gap = vector.DistanceXZ(hole.m_vPosition, enemy);
				if (gap > 2.5 && vector.Dot(towards, hole.m_vOutward) > 0.3)
					targets.Insert(enemy + "0 0.2 0");

				// Right below the wall or around its corner: next to him does it as well
				for (float away = 2.5; away < 7; away += 1.5)
				{
					vector ground = SLB_Utils.SnapToGround(hole.m_vPosition + hole.m_vOutward * away) + "0 0.2 0";
					if (vector.Distance(ground, enemy) < SPLINTERS - 0.5)
						targets.Insert(ground);
				}
			}
			else
			{
				float above = hole.m_vPosition[1] - enemy[1];
				if (vector.DistanceXZ(hole.m_vPosition, enemy) > 6.5 || above < 0.3 || above > 2.4 || vector.Dot(hole.m_vOutward, SLB_Utils.DirectionXZ(hole.m_vPosition, me)) < 0.2)
					continue;

				if (vector.DistanceXZ(hole.m_vPosition, enemy) > 1 && vector.Dot(hole.m_vOutward, SLB_Utils.DirectionXZ(enemy, hole.m_vPosition)) > 0.6)
					targets.Insert(enemy + "0 0.2 0");

				vector room = hole.m_vPosition - hole.m_vOutward * 1.8;
				targets.Insert(Vector(room[0], enemy[1] + 0.2, room[2]));
			}

			foreach (vector target : targets)
			{
				vector direction = SLB_Utils.DirectionXZ(hole.m_vPosition, target);
				foreach (float back : steps)
				{
					vector stand = hole.m_vPosition - direction * back;
					stand[1] = me[1];
					if (!inside)
						stand = SLB_Utils.SnapToGround(stand);

					float way = vector.DistanceXZ(stand, me);
					if (way > 11 || way >= best || IsTimeUp())
						continue;

					vector place;
					if (!m_Brain.FindOnNavmesh(stand, 0.4, place) || Math.AbsFloat(place[1] - stand[1]) > 0.6 || SLB_Utils.IsIndoors(place) != inside)
						continue;

					tries++;
					vector origin;
					if (!m_Brain.CanThrowThrough(place, target, hole.m_vPosition, origin))
						continue;

					best = way;
					m_vPlace = place;
					m_vTarget = target;
					m_vHole = hole.m_vPosition;
				}
			}

			if (best < 2.5)
				break;
		}

		if (best == float.MAX)
		{
			if (number > 0)
				m_Brain.Log(string.Format("no throw through any of %1 holes, %2 tried, inside %3", number, tries, inside));

			return false;
		}

		m_ePose = SLB_EArmPose.NONE;
		m_bSteps = true;
		m_sReason = "throws it into the window they fire from";
		if (inside)
			m_sReason = "throws it out of the window at those below";

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false when there is nothing to do for this window any more
	protected void ThrowThroughHole(float time)
	{
		vector origin;
		SLB_Utils.s_bThroughGlass = true;
		bool possible = m_Brain.CanThrowThrough(m_Brain.GetPosition(), m_vTarget, m_vHole, origin);
		SLB_Utils.s_bThroughGlass = false;
		if (!possible)
		{
			m_Brain.Log(string.Format("not in line with the hole %1 from %2", m_vHole, m_Brain.GetPosition()));
			m_bSteps = false;
			return;
		}

		if (m_Brain.CanThrowThrough(m_Brain.GetPosition(), m_vTarget, m_vHole, origin))
		{
			m_bSteps = false;
			m_Body.m_bFire = false;
			m_Brain.m_vThrowHole = m_vHole;
			m_Brain.Log(string.Format("%1, hole %2, for %3", m_sReason, m_vHole, m_vTarget));
			m_Brain.ThrowGrenade(m_vTarget, SLB_EArmPose.NONE);
			return;
		}

		if (m_fGlass_ms == 0)
			m_fGlass_ms = time;

		if (time - m_fGlass_ms > 2500)
		{
			m_Brain.Log(string.Format("the pane at %1 does not break", m_vHole));
			m_bSteps = false;
			return;
		}

		m_Gun.Shoot(origin + (m_vHole - origin) * 2, false, false);
		m_Gun.Force(200);
	}

	protected static const float CHECK_MS = 400;
	protected static const float NEAREST_WALL = 3;	//!< With the wall of the house in between
	protected static const float LOSS_AGE_S = 15;
	protected static const float WISH_MIN = 0.7;
	protected float m_fFired_ms = -100000;

	//------------------------------------------------------------------------------------------------
	//! Going through a door or up the stairs the hands stay on the rifle, and the squad does its own throw before that
	protected bool IsFree()
	{
		SLB_ETaskType task = m_Brain.GetTask();
		if (task == SLB_ETaskType.ASSAULT || task == SLB_ETaskType.STACK || m_Brain.m_bPush || m_Brain.m_bStairs)
			return m_Brain.FightsForHimself();

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody saw who it was: he fell in front of whoever shot him
	protected vector GuessShooter(notnull SLB_Loss loss)
	{
		vector eye = loss.m_vPlace + "0 1.2 0";
		return loss.m_vPlace + loss.m_vFacing * Math.Min(4, Math.Max(0, SLB_Utils.GetClearDistance(eye, loss.m_vFacing, 5) - 0.6));
	}

	//------------------------------------------------------------------------------------------------
	//! How much speaks for a grenade right now, from what he saw and heard himself or was told
	//! Heard or seen a moment ago, or in a house they are after and nobody saw him leave
	protected bool IsWorth(notnull SLB_Contact contact)
	{
		return contact.GetAge() < AGE_S || (contact.m_bHeld && contact.GetTrueAge() < 60 && contact.IsIndoors());
	}

	//------------------------------------------------------------------------------------------------
	protected float GetWish(SLB_Contact contact, SLB_Loss loss, vector enemy, out string why)
	{
		float wish = 0.25 * m_Brain.m_fNerve + Math.RandomFloat(0, 0.15);
		why = "somebody is in there";
		if (contact && contact.GetAge() >= AGE_S)
		{
			wish += 0.35;
			why = "they fired from there";
		}

		// The longer it goes on without anything happening
		if (contact)
			wish += Math.Clamp((SLB_Utils.GetTime() - contact.m_fFirst_ms) * 0.000002, 0, 0.25);

		if (contact && contact.GetAge() < AGE_S)
		{
			wish += 0.35;
			if (contact.GetSeenAge() < 20)
			{
				wish += 0.25;
				why = "he hides, so he gets a grenade";
			}
		}

		// They line up at the wall of his house
		SLB_Squad squad = m_Brain.GetSquad();
		if (squad.IsStationary() && !SLB_Utils.IsIndoors(enemy) && vector.Distance(enemy, m_Brain.GetPosition()) < 14)
		{
			wish += 0.35;
			why = "they are right outside his house";
		}

		int enemies;
		foreach (SLB_Contact other : m_Brain.GetSquad().GetContacts())
		{
			if (other.GetAge() < 20 && vector.Distance(other.m_vPosition, enemy) < 5)
				enemies++;
		}

		if (enemies > 1)
		{
			wish += 0.25;
			why = string.Format("%1 of them in one place", enemies);
		}

		if (loss && loss.m_iAnswers < 2)
		{
			wish += 0.6;
			why = "a friend was just shot there";
			if (m_Brain.GetSquad().CountLosses(loss.m_vPlace, 8, 40) > 1)
			{
				wish += 0.3;
				why = "friends were shot there one after the other";
			}
		}

		return wish;
	}

	//------------------------------------------------------------------------------------------------
	protected void FireInstead(float time, SLB_Loss loss, vector enemy)
	{
		if (!loss || time - m_fFired_ms < 5000 || m_Brain.IsReloading() || !m_Gun.HasAmmoToSpare())
			return;

		m_fFired_ms = time;
		m_Brain.Suppress(m_Brain.FindOpenView(enemy + "0 1.2 0"), 1800);
		m_Brain.Log("no grenade for the friend who was shot, fires there instead");
	}

	//------------------------------------------------------------------------------------------------
	//! In the open towards it, or right below a window high up: when it misses, it comes back down on them
	protected bool IsNearMates(vector target)
	{
		bool inside = SLB_Utils.IsIndoors(m_Brain.GetPosition());
		foreach (SLB_Brain mate : m_Brain.GetSquad().GetSoldiers())
		{
			if (!mate || mate == m_Brain || !mate.IsFit())
				continue;

			vector body = mate.GetPosition();
			if (vector.DistanceXZ(body, target) > 8)
				continue;

			float above = target[1] - body[1];
			if (above > 1.6)
			{
				if (!inside && !SLB_Utils.IsIndoors(body))
					return true;
			}
			else if (above > -1.6 && SLB_GrenadeWatch.IsOpenTo(target, body))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A cupboard in the way: a step or two aside it is free
	protected bool FindPlaceToThrow(vector enemy)
	{
		// Upright, and a closed window is no wall
		m_Brain.m_bThrowUpright = true;
		SLB_Utils.s_bThroughGlass = true;
		m_Brain.m_fThrowDrop = 0;
		int measure = SLB_Perf.Start();
		bool found = FindHoleThrow(enemy);
		SLB_Perf.Stop("    throw hole", measure);
		m_bCutShort = IsTimeUp();
		if (!found)
		{
			// Every other time from the hip, below the upper edge of a window
			m_bDrop = !m_bDrop && (m_Brain.IsStationary() || (SLB_Utils.IsIndoors(enemy) && !SLB_Utils.IsIndoors(m_Brain.GetPosition())));
			if (m_bDrop)
				m_Brain.m_fThrowDrop = 0.45;

			m_iSince = System.GetTickCount();
			measure = SLB_Perf.Start();
			found = SearchPlaceToThrow(enemy);
			SLB_Perf.Stop("    throw place", measure);
			if (!found)
				m_Brain.m_fThrowDrop = 0;
		}

		SLB_Utils.s_bThroughGlass = false;
		m_Brain.m_bThrowUpright = false;
		m_fGlass_ms = 0;
		return found;
	}

	protected static const float SPLINTERS = 5.5;	//!< So near to him it is worth it [m]

	//------------------------------------------------------------------------------------------------
	//! A place on the ground which he can reach through this window, with nothing between it and the enemy
	protected bool FindGroundOutside(notnull SLB_Post post, vector from, vector enemy, out vector ground)
	{
		float best = SPLINTERS;
		for (int angle = -50; angle <= 50; angle += 20)
		{
			vector direction = SLB_Utils.RotateY(post.m_vDirection, angle);
			for (float distance = 4; distance < 28; distance += 3)
			{
				vector place = SLB_Utils.SnapToGround(post.m_vPosition + direction * distance + "0 0.5 0") + "0 0.2 0";
				float gap = vector.Distance(place, enemy);
				if (gap >= best || IsTimeUp() || SLB_Utils.IsIndoors(place) || !SLB_Utils.IsLineClear(place + "0 0.3 0", enemy + "0 1 0", m_Brain.GetEntity()))
					continue;

				if (!m_Brain.CanThrowFrom(from, place, SLB_EArmPose.NONE))
					continue;

				best = gap;
				ground = place;
			}
		}

		return best < SPLINTERS;
	}

	protected float m_fGlass_ms;	//!< Since then he shoots at the pane

	//------------------------------------------------------------------------------------------------
	protected bool SearchPlaceToThrow(vector enemy)
	{
		vector me = m_Brain.GetPosition();
		vector direction = SLB_Utils.DirectionXZ(me, enemy);
		array<vector> goals = {enemy + "0 0.2 0"};
		array<vector> places = {};
		m_Brain.FindLikelyPlaces(enemy, places);
		foreach (vector likely : places)
		{
			vector goal = likely;
			goal[1] = enemy[1] + 0.2;
			if (goals.Count() < 3 && vector.Distance(goal, enemy) < NEXT_TO_HIM && vector.Distance(goal, me) > MIN)
				goals.Insert(goal);
		}

		// Out of a window
		SLB_PostSet house;
		if (m_Brain.IsStationary())
			house = m_Brain.GetSquad().FindBuildingAt(me);

		if (house)
		{
			// Into the entrance where they stack up or come in, from deeper in the house
			foreach (SLB_Post way : house.m_aPosts)
			{
				if (way.m_bHasParapet || vector.Distance(way.m_vPosition, enemy) > 4.5 || vector.Distance(way.m_vPosition, me) < MIN)
					continue;

				goals.Insert(way.m_vPosition + way.m_vDirection * 1.2 + "0 0.2 0");
				goals.Insert(way.m_vPosition - way.m_vDirection * 0.8 + "0 0.2 0");
			}

			int posts = house.m_aPosts.Count();
			for (int w = 0; w < posts && !IsTimeUp(); w++)
			{
				m_iWindow = (m_iWindow + 1) % posts;
				SLB_Post post = house.m_aPosts[m_iWindow];
				if (vector.Distance(post.m_vPosition, me) > 10 || Math.AbsFloat(post.m_vPosition[1] - me[1]) > FLOOR || vector.Dot(post.m_vDirection, direction) < 0.2 || !house.IsFree(post, m_Brain) || m_Brain.IsInDoorway(post.m_vPosition))
					continue;

				// Upright in a window they are firing at: no
				if (m_Knowledge.IsShotAt(1.2))
					continue;

				vector back = post.m_vPosition;
				m_Brain.FindOnNavmesh(post.m_vPosition - post.m_vDirection * 0.6, 0.3, back);
				// Many windows have a bar in the middle, so a bit to the side of it as well
				vector aside = SLB_Utils.RightOf(post.m_vDirection) * 0.28;
				array<vector> stands_at = {post.m_vPosition, back, post.m_vPosition + aside, post.m_vPosition - aside, back + aside, back - aside};
				foreach (vector outside : goals)
				{
					vector stands;
					bool free;
					foreach (vector stand : stands_at)
					{
						// The window he has begun with gets a little longer
						if (System.GetTickCount(m_iSince) >= 2 * SEARCH_MS || !m_Brain.CanThrowFrom(stand, outside, SLB_EArmPose.NONE))
							continue;

						stands = stand;
						free = true;
						break;
					}

					if (!free)
						continue;

					m_vPlace = stands;
					m_vTarget = outside;
					m_bSteps = true;
					m_sReason = "throws it out of the window";
					return true;
				}

				// He is around the corner of the window: as near to him as it gets
				vector beside;
				vector from = post.m_vPosition + aside;
				if (!FindGroundOutside(post, from, enemy, beside))
				{
					from = post.m_vPosition - aside;
					if (!FindGroundOutside(post, from, enemy, beside))
						continue;
				}

				m_vPlace = from;
				m_vTarget = beside;
				m_bSteps = true;
				m_sReason = "throws it out of the window, next to them";
				return true;
			}
		}

		float reach = 2;
		if (house)
			reach = 3.6;
		else if (SLB_Utils.IsIndoors(enemy) && !SLB_Utils.IsIndoors(me))
			reach = 5;		// A window or an open door somewhere beside him

		int first = Math.RandomInt(0, 8);
		for (float radius = 0.6; radius < reach; radius += 0.6)
		{
			for (int i = first; i < first + 8; i++)
			{
				vector place;
				if (IsTimeUp() || !m_Brain.FindOnNavmesh(me + SLB_Utils.RotateY(direction, 45 * i) * radius, 0.3, place) || !SLB_Utils.IsLineClear(me + "0 1 0", place + "0 1 0", m_Brain.GetEntity()))
					continue;

				foreach (vector target : goals)
				{
					if (IsTimeUp() || !m_Brain.CanThrowFrom(place, target, SLB_EArmPose.NONE) || m_Brain.IsInDoorway(place))
						continue;

					m_vPlace = place;
					m_vTarget = target;
					m_bSteps = true;
					m_sReason = "steps aside for a clear throw";
					return true;
				}
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		m_Brain.m_bAtThrow = m_bSteps && vector.DistanceXZ(m_Brain.GetPosition(), m_vPlace) < 1;

		// Somebody of his own may have gone there since he made up his mind
		if (m_bSteps && IsNearMates(m_vTarget))
		{
			m_Brain.Log(string.Format("no grenade to %1, own men are in its reach", m_vTarget));
			m_bSteps = false;
			return;
		}

		// At a window a hand's breadth decides
		if (!m_bSteps || !m_Brain.HasArrived() || (m_Body.m_bMove && vector.DistanceXZ(m_Brain.GetPosition(), m_vPlace) > 0.2 && GetDuration() < 6))
			return;

		m_Body.Stop();
		if (!m_Body.IsStanceReached())
			return;

		if (m_vHole != vector.Zero)
		{
			ThrowThroughHole(time);
			return;
		}

		if (m_Brain.IsInDoorway(m_Brain.GetPosition()))
		{
			m_bSteps = false;
			return;
		}

		if (m_Brain.CanThrow(m_vTarget, m_ePose))
		{
			m_bSteps = false;
			m_Body.m_bFire = false;
			m_Brain.ThrowGrenade(m_vTarget, m_ePose);
			return;
		}

		// He does not stand exactly where it was tried: a bit to the side or nearer is good as well
		vector me = m_Brain.GetPosition();
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(me, m_vTarget));
		for (int i = 0; i < 8; i++)
		{
			vector other = m_vTarget + right * (1.2 * (i - 4 * (i / 4) - 1.5));
			if (i >= 4)
				other = vector.Lerp(me, other, 0.85);

			other[1] = m_vTarget[1];
			if (vector.Distance(other, me) < NEAREST_WALL || !m_Brain.CanThrow(other, m_ePose))
				continue;

			m_vTarget = other;
			m_bSteps = false;
			m_Brain.ThrowGrenade(m_vTarget, m_ePose);
			return;
		}

		// The pane first
		if (m_fGlass_ms == 0)
			m_fGlass_ms = time;

		vector origin = m_Brain.GetThrowOrigin(m_Brain.GetPosition(), m_vTarget, m_ePose);
		vector velocity;
		SLB_Utils.s_bThroughGlass = true;
		bool glass = SLB_Utils.FindThrow(origin, m_vTarget, m_Brain.GetEntity(), velocity);
		SLB_Utils.s_bThroughGlass = false;
		if (!glass || time - m_fGlass_ms > 1500)
		{
			m_Brain.Log(string.Format("cannot throw from there after all, glass %1", glass));
			m_bSteps = false;
			return;
		}

		m_sReason = "shoots the glass away for a grenade";
		m_Gun.Shoot(origin + velocity.Normalized() * 4, false, false);
		m_Gun.Force(200);
	}

	//------------------------------------------------------------------------------------------------
	//! He is behind a wall: the doorway or corner beside him
	protected bool FindSpotNextToHim(vector enemy)
	{
		array<vector> places = {};
		m_Brain.FindLikelyPlaces(enemy, places);
		foreach (vector place : places)
		{
			vector spot = place;
			spot[1] = enemy[1] + 0.2;
			if (vector.Distance(spot, enemy) > NEXT_TO_HIM || vector.Distance(spot, m_Brain.GetPosition()) < MIN || !m_Brain.CanThrow(spot, SLB_EArmPose.NONE))
				continue;

			m_vTarget = spot;
			m_sReason = "throws a grenade around his corner";
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Body.m_fLean = 0;
		m_Brain.m_bThrowPlan = true;
		if (m_bSteps)
		{
			m_Body.m_eStance = ECharacterStance.STAND;
			m_Body.MoveTo(m_vPlace, EMovementType.RUN);
			return;
		}

		m_Body.Stop();
		m_Brain.ThrowGrenade(m_vTarget, m_ePose);
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		m_Brain.m_bAtThrow = false;
		m_Brain.m_bThrowPlan = false;
		m_Brain.m_vThrowHole = vector.Zero;
		if (m_bSteps)
			m_Brain.Log(string.Format("throw comes to nothing after %1 s, %2 m from the place", GetDuration(), vector.DistanceXZ(m_Brain.GetPosition(), m_vPlace)));

		m_Brain.CancelThrow();
	}
}
