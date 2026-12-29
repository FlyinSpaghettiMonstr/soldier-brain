//! One flight of stairs in a house, held from above
class SLB_Stair : Managed
{
	vector m_vTop;		//!< Last flat ground before it goes down
	vector m_vFoot;
	SLB_Brain m_Guard;

	//------------------------------------------------------------------------------------------------
	static void FindAll(notnull SLB_PostSet house)
	{
		array<vector> tops = {};
		array<vector> feet = {};
		house.m_Map.FindStairs(tops, feet);
		house.m_aStairs.Clear();
		array<ref SLB_Stair> parts = {};
		foreach (int i, vector top : tops)
		{
			SLB_Stair part = new SLB_Stair();
			part.m_vTop = top;
			part.m_vFoot = feet[i];
			int index;
			while (index < parts.Count() && parts[index].GetHeight() >= part.GetHeight())
			{
				index++;
			}

			parts.InsertAt(part, index);
		}

		// A gap in the walking data makes two of one flight, and each side of it counts once more
		foreach (SLB_Stair piece : parts)
		{
			bool known;
			foreach (SLB_Stair stair : house.m_aStairs)
			{
				float shared = Math.Min(stair.m_vTop[1], piece.m_vTop[1]) - Math.Max(stair.m_vFoot[1], piece.m_vFoot[1]);
				if (known || shared < 0.5 || vector.DistanceXZ(vector.Lerp(stair.m_vTop, stair.m_vFoot, 0.5), vector.Lerp(piece.m_vTop, piece.m_vFoot, 0.5)) > 2.8)
					continue;

				known = true;
				if (piece.m_vTop[1] > stair.m_vTop[1] + 0.2)
					stair.m_vTop = piece.m_vTop;

				if (piece.m_vFoot[1] < stair.m_vFoot[1] - 0.2)
					stair.m_vFoot = piece.m_vFoot;
			}

			if (!known)
				house.m_aStairs.Insert(piece);
		}

		foreach (SLB_Stair flight : house.m_aStairs)
			SLB_Debug.Say(string.Format("[SLB HOME] stairs from %1 down to %2", flight.m_vTop, flight.m_vFoot));
	}

	//------------------------------------------------------------------------------------------------
	float GetHeight() { return m_vTop[1] - m_vFoot[1]; }

	//------------------------------------------------------------------------------------------------
	bool IsFree(notnull SLB_Brain forWhom)
	{
		return !m_Guard || m_Guard == forWhom || !m_Guard.IsFit() || m_Guard.GetStair() != this;
	}
}

enum SLB_EStairStep
{
	GO,
	HIDE,
	OUT,
	BLIND
}

//! Holds the top of the stairs: a look down, a burst, back behind the edge. When it gets too hot, one floor up.
class SLB_StairGuard : SLB_Decision
{
	override float GetHighest() { return 82.8; }

	protected SLB_Stair m_Stair;
	protected SLB_EStairStep m_eStep;
	protected vector m_vSpot;
	protected int m_iSide;			//!< Leans to this side, 0: ducks behind the edge of the floor
	protected float m_fStep_ms;
	protected float m_fStepEnd_ms;
	protected float m_fNextSearch_ms;
	protected float m_fBurstEnd_ms;
	protected int m_iAmmo;
	protected int m_iShotAt;
	protected SLB_EArmPose m_ePose;

	protected static const float FLOOR = 1.2;
	protected static const float REACH = 14;
	protected static const float NEAR = 14;		//!< Enemies so near to the flight concern him [m]
	protected static const float CLOSE = 20;
	protected static const int HOT = 4;

	override string GetName()
	{
		switch (m_eStep)
		{
			case SLB_EStairStep.GO:		return "TO STAIRS";
			case SLB_EStairStep.HIDE:	return "STAIRS HIDE";
			case SLB_EStairStep.BLIND:	return "STAIRS BLIND FIRE";
		}

		return "STAIRS";
	}

	SLB_Stair GetStair() { return m_Stair; }
	bool IsHidden() { return m_eStep == SLB_EStairStep.HIDE; }
	vector GetSpot() { return m_vSpot; }
	int GetSide() { return m_iSide; }

	//------------------------------------------------------------------------------------------------
	//! Below him, or on the flight
	bool IsForStair(SLB_Contact contact)
	{
		if (!contact || !m_Stair || contact.GetAge() > 30 || contact.m_vPosition[1] > m_Stair.m_vTop[1] - 0.6)
			return false;

		// Whoever is still out in the yard gets it from the windows
		float distance = vector.DistanceXZ(contact.m_vPosition, m_Stair.m_vFoot);
		return distance < NEAR && (distance < 4 || SLB_Utils.IsIndoors(contact.m_vPosition));
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody in the yard may matter most to him, but the one below him in the house matters to the stairs
	protected SLB_Contact GetForStair()
	{
		SLB_Contact main = m_Brain.GetMain();
		if (!main || main.m_bVisible || IsForStair(main))
			return main;

		SLB_Contact found = main;
		float age = float.MAX;
		foreach (SLB_Contact contact : m_Knowledge.m_aContacts)
		{
			if (contact.GetAge() >= age || !IsForStair(contact))
				continue;

			age = contact.GetAge();
			found = contact;
		}

		return found;
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Squad squad = m_Brain.GetSquad();
		if (!squad || !squad.IsStationary() || m_Brain.GetTask() != SLB_ETaskType.NONE || squad.IsWaitingToStart(m_Brain))
			return 0;

		float time = SLB_Utils.GetTime();
		vector me = m_Brain.GetPosition();
		SLB_Contact contact = m_Brain.GetMain();

		// Up here already: that is another fight
		if (contact && contact.m_bVisible && contact.m_vPosition[1] > me[1] - 0.6)
			return 0;

		bool dedicated = m_Brain.m_vStartStair != vector.Zero;
		if (!active)
		{
			if (time < m_fNextSearch_ms)
				return 0;

			m_fNextSearch_ms = time + 1500;
			bool inside = contact && contact.GetAge() < 20 && contact.m_vPosition[1] < me[1] - 1.5 && SLB_Utils.IsIndoors(contact.m_vPosition);
			if ((!dedicated && !inside) || !FindStair(false))
				return 0;

			m_sReason = "holds the stairs";
		}
		else if (!m_Stair || (m_eStep == SLB_EStairStep.GO && (GetDuration() > 15 || m_Brain.IsMoveFailing())))
		{
			m_Brain.Log(string.Format("does not get to the stairs %1 from %2", m_vSpot, me));
			m_vNoWay = m_vSpot;
			m_fNextSearch_ms = time + 6000;
			return 0;
		}

		if (!contact || contact.GetAge() > 60)
			return 21;

		// Whoever was put there stays: the others do the fighting at the windows
		return 82.8;
	}

	protected vector m_vNoWay;
	protected vector m_vBlindAim;
	protected vector m_vBadBlind;	//!< No round got there from here
	protected vector m_vOutAim;
	protected float m_fNextBlind_ms;

	//------------------------------------------------------------------------------------------------
	protected bool FindStair(bool higher)
	{
		vector me = m_Brain.GetPosition();
		SLB_PostSet house = m_Brain.GetSquad().FindBuildingAt(me);
		if (!house)
			return false;

		SLB_Stair found;
		float best = float.MAX;
		vector spot;
		int side;
		foreach (SLB_Stair stair : house.m_aStairs)
		{
			float up = stair.m_vTop[1] - me[1];
			if (higher && (up < 1.5 || up > 5))
				continue;

			if ((!higher && Math.AbsFloat(up) > FLOOR) || !stair.IsFree(m_Brain))
				continue;

			float distance = vector.DistanceXZ(stair.m_vTop, me);
			if (distance > REACH || distance >= best)
				continue;

			vector place;
			int lean;
			if (!FindSpot(stair, place, lean) || vector.Distance(place, m_vNoWay) < 0.8)
				continue;

			found = stair;
			best = distance;
			spot = place;
			side = lean;
		}

		if (!found)
			return false;

		if (m_Stair && m_Stair.m_Guard == m_Brain)
			m_Stair.m_Guard = null;

		m_Stair = found;
		m_Stair.m_Guard = m_Brain;
		m_vSpot = spot;
		m_iSide = side;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Behind the wall beside the flight, or a step back from the edge where only a standing man looks down
	protected bool FindSpot(notnull SLB_Stair stair, out vector spot, out int side)
	{
		// Stairwells have big windows: from outside nobody should see him while he waits
		vector goal = GetAim(stair);
		float best = -float.MAX;
		if (m_Brain.FindLeanSpotAt(stair.m_vTop, goal, 2.6, spot, side) && !m_Brain.GetSquad().IsMateWithin(m_Brain, spot, 1.5))
		{
			int open = SLB_Utils.CountFarViews(spot + "0 1 0");
			if (open == 0)
				return true;

			best = 1 - open;
		}

		vector back = SLB_Utils.DirectionXZ(stair.m_vFoot, stair.m_vTop);
		for (float distance = 0.2; distance < 2.6; distance += 0.3)
		{
			for (int turn = -2; turn <= 2; turn++)
			{
				vector place;
				if (!m_Brain.FindOnNavmesh(stair.m_vTop + SLB_Utils.RotateY(back, 30 * turn) * distance, 0.3, place) || Math.AbsFloat(place[1] - stair.m_vTop[1]) > 0.4)
					continue;

				// Seen from below only his head would show
				if (SLB_Utils.IsLineClear(place + "0 0.95 0", goal, m_Brain.GetEntity()) || !SLB_Utils.IsLineClear(place + "0 1.38 0", goal, m_Brain.GetEntity()) || m_Brain.GetSquad().IsMateWithin(m_Brain, place, 1.5))
					continue;

				float score = 0.3 * distance - SLB_Utils.CountFarViews(place + "0 0.9 0", 14, 0.3 * distance - best);
				if (score <= best)
					continue;

				best = score;
				spot = place;
				side = 0;
			}
		}

		return best > -float.MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! Chest of somebody who comes up the lower part of the flight
	protected vector GetAim(notnull SLB_Stair stair)
	{
		return vector.Lerp(stair.m_vFoot, stair.m_vTop, 0.2) + "0 1.1 0";
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStep(SLB_EStairStep step, float duration)
	{
		m_eStep = step;
		m_fStep_ms = SLB_Utils.GetTime();
		m_fStepEnd_ms = m_fStep_ms + duration;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("to the stairs");
		m_iShotAt = 0;
		Go();
	}

	//------------------------------------------------------------------------------------------------
	protected void Go()
	{
		m_vOutAim = vector.Zero;
		m_vBadBlind = vector.Zero;
		SetStep(SLB_EStairStep.GO, 15000);
		m_ePose = SLB_EArmPose.NONE;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_vSpot, EMovementType.RUN);
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_ePose = SLB_EArmPose.NONE;

		// For a throw or a reload he only stops for a moment
	}

	//------------------------------------------------------------------------------------------------
	protected void Hide(float duration, string reason)
	{
		SetStep(SLB_EStairStep.HIDE, duration);
		m_sReason = reason;
		m_ePose = SLB_EArmPose.NONE;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.CROUCH;
		float away = vector.DistanceXZ(m_Brain.GetPosition(), m_vSpot);
		if (away > 1.2)
		{
			m_Body.MoveTo(m_vSpot, EMovementType.RUN);
			return;
		}

		m_Body.Stop();
		if (away > 0.08)
			m_Body.Shift(m_vSpot);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		if (!m_Stair)
			return;

		SLB_Contact contact = GetForStair();
		vector aim = GetAim(m_Stair);
		if (m_eStep == SLB_EStairStep.GO)
		{
			if (contact && contact.m_bVisible)
				m_Gun.Shoot(contact.GetAimPoint());
			else if (vector.Distance(m_Brain.GetPosition(), m_vSpot) < 4)
				m_Gun.Watch(aim);

			if (vector.Distance(m_Brain.GetPosition(), m_vSpot) > 1 || !m_Brain.HasArrived())
				return;

			m_Body.Stop();
			Hide(400, "behind the edge at the stairs");
			return;
		}

		bool below = IsForStair(contact);

		// The part of their way he really sees from here, not the foot of the stairs behind the wall
		if (m_eStep == SLB_EStairStep.OUT && m_vOutAim != vector.Zero)
			aim = m_vOutAim;

		if (m_eStep == SLB_EStairStep.HIDE)
		{
			UpdateHidden(time, contact, below, aim);
			return;
		}

		if (m_eStep == SLB_EStairStep.BLIND)
		{
			m_Gun.Shoot(m_vBlindAim, true);

			// Nothing comes out of it: he does not stand there with his arms out
			bool useless = time - m_fStep_ms > 900 && m_Gun.m_iBlindShots == 0;
			if (useless)
			{
				m_fNextBlind_ms = time + 3000;
				m_vBadBlind = m_vBlindAim;
			}

			if (useless || time > m_fStepEnd_ms || m_Gun.GetAmmo() == 0)
			{
				m_Brain.Log(string.Format("blind fire down the stairs over, %1 rounds, the last ones came down %2 m from the target %3, wait '%4'", m_Gun.m_iBlindShots, m_Gun.m_fBlindMiss, m_vBlindAim, m_Gun.m_sWait));
				Hide(Math.RandomFloat(500, 1100), "back behind the edge");
			}

			return;
		}

		// Out: whoever shows up on the flight gets it, and the foot of it gets it anyway while they are near
		if (contact && contact.m_bVisible)
		{
			m_sReason = "shoots down the stairs";
			m_Gun.Shoot(contact.GetAimPoint());
			if (m_fBurstEnd_ms == 0 && m_Gun.GetAmmo() < m_iAmmo)
				m_fBurstEnd_ms = time + Math.RandomFloat(900, 1700);
		}
		else if (below && contact.GetAge() < 15 && m_Gun.HasAmmoToSpare())
		{
			m_sReason = "keeps them off the stairs";
			m_Gun.Shoot(aim);
		}
		else
		{
			m_sReason = "watches the stairs";
			m_Gun.Watch(aim);
		}

		bool hit = m_Knowledge.m_fHit_ms > m_fStep_ms;
		if (hit || (m_Knowledge.m_fShotAt_ms > m_fStep_ms && time - m_fStep_ms > 700))
		{
			m_iShotAt++;
			m_Brain.GetAdjust().OnShotAt();
			if (hit)
				m_iShotAt++;

			Hide(Math.RandomFloat(700, 1500), "was shot at on the stairs");
		}
		else if (m_Gun.GetAmmo() == 0)
			Hide(500, "empty, back");
		else if (time > m_fStepEnd_ms && (m_fBurstEnd_ms == 0 || time > m_fBurstEnd_ms))
			Hide(Math.RandomFloat(500, 1200), "back behind the edge");
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateHidden(float time, SLB_Contact contact, bool below, vector aim)
	{
		if (m_Body.m_bMove && vector.DistanceXZ(m_Brain.GetPosition(), m_vSpot) < 0.3)
			m_Body.Stop();

		m_Gun.Watch(aim);
		if (!m_Body.m_bMove)
		{
			vector way = m_Stair.m_vFoot;
			if (below)
				way = contact.m_vPosition;

			m_Brain.GetAdjust().Ask(m_vSpot, way, false);
		}

		if (time < m_fStepEnd_ms || m_Brain.IsReloading() || m_Gun.GetAmmo() == 0)
			return;

		// They are not in the house yet: he listens, and nobody outside gets to see him
		if (!below && contact && contact.GetAge() < 60)
		{
			m_fStepEnd_ms = time + 800;
			m_sReason = "waits for them, out of sight";
			return;
		}

		// They know this edge: the next flight up is as good, and he is still alive there
		if (m_iShotAt >= HOT && below)
		{
			m_iShotAt = 0;
			if (FindStair(true))
			{
				m_Brain.Log(string.Format("gives up this floor, holds the next flight from %1", m_vSpot));
				m_Brain.m_vStartStair = m_Stair.m_vTop;
				Go();
				m_Body.MoveTo(m_vSpot, EMovementType.SPRINT);
				return;
			}
		}

		float blind = 0.4;
		if (m_Knowledge.IsShotAt(3))
			blind = 0.7;

		// Further down than the next floor: a burst now and then tells them what waits here, the rounds are for later
		if (below && !contact.m_bVisible && contact.m_vPosition[1] < m_Stair.m_vFoot[1] - 1.5)
		{
			// Near: much more, they should not dare to come up
			float often = 0.2;
			if (vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < CLOSE && contact.GetAge() < 8)
				often = 0.5;

			if (Math.RandomFloat01() > often)
			{
				m_fStepEnd_ms = time + Math.RandomFloat(1500, 3000);
				m_sReason = "hears them further down";
				return;
			}

			blind = 1;
		}

		if (below && time > m_fNextBlind_ms && contact.GetAge() < 12 && m_Gun.HasAmmoToSpare() && Math.RandomFloat01() < blind)
		{
			// Anywhere on the way they come will do, as long as the rounds get there: the furthest first
			m_vBlindAim = aim;
			m_ePose = SLB_EArmPose.NONE;
			if (vector.Distance(aim, m_vBadBlind) > 0.5)
				m_ePose = m_Brain.FindBlindPose(aim);

			array<vector> points = m_Brain.GetAdjust().GetWay();
			for (int i = points.Count() - 1; i >= 0 && m_ePose == SLB_EArmPose.NONE; i--)
			{
				if (points[i][1] > m_Brain.GetPosition()[1] + 0.6 || vector.Distance(points[i], m_vBadBlind) < 0.5)
					continue;

				m_vBlindAim = points[i];
				m_ePose = m_Brain.FindBlindPose(points[i]);
			}

			if (m_ePose != SLB_EArmPose.NONE)
			{
				SetStep(SLB_EStairStep.BLIND, Math.RandomFloat(1500, 2600));
				m_Body.Stop();
				m_Body.m_ePose = m_ePose;
				m_sReason = "blind down the stairs";
				return;
			}
		}

		m_iAmmo = m_Gun.GetAmmo();
		m_fBurstEnd_ms = 0;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.m_fLean = m_iSide;
		m_Body.Stop();

		// Some centimetres, the other side or lower: from where he sees most of the way they come
		SLB_Posture posture = m_Brain.GetAdjust().TakeAnswer();
		if (posture)
		{
			m_vOutAim = posture.m_vWatch;
			m_iSide = posture.m_iLean;
			m_Body.m_fLean = m_iSide;
			m_Body.m_eStance = posture.m_eStance;
			if (vector.DistanceXZ(posture.m_vPlace, m_Brain.GetPosition()) > 0.04)
				m_Body.Shift(posture.m_vPlace);

			m_Brain.Log(string.Format("ADJUSTS at the stairs: sees %1 points of the way, step %2 m, lean %3, stance %4", posture.m_iSeen, vector.DistanceXZ(posture.m_vPlace, m_Brain.GetPosition()), posture.m_iLean, posture.m_eStance));
		}

		float stay = Math.RandomFloat(1500, 2500);
		if (!below)
			stay = Math.RandomFloat(3000, 6000);

		SetStep(SLB_EStairStep.OUT, stay);
	}
}
