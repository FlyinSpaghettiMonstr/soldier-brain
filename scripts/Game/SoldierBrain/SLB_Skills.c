//! Before he goes around a corner he looks around it, weapon up. The corner is the last point of his own way that he can see.
class SLB_PeekCorner : SLB_Decision
{
	override float GetHighest() { return 93; }

	protected vector m_vCorner;
	protected vector m_vBehind;
	protected vector m_vHeading;
	protected int m_iSide;
	protected bool m_bFires;
	protected bool m_bSawSomebody;
	protected int m_iAmmo;
	protected float m_fEnd_ms;
	protected float m_fNext_ms;
	protected SLB_EArmPose m_ePose;
	protected float m_fPoseEnd_ms;
	protected float m_fBegin_ms;	//!< Since then he leans
	protected float m_fBurstEnd_ms;	//!< Then he goes back behind the edge
	protected float m_fHideEnd_ms;	//!< Then he leans out again
	protected float m_fOut_ms;		//!< Out since then
	protected static const float FACE_TO_FACE = 5;

	protected static const float CHECK_MS = 100;
	protected static const float REACH = 2.4;			//!< So near before he stops for it [m]
	protected static const float OPENING_NEAR = 2.2;
	protected static const float STEP = 0.35;
	protected static const float LOOK_AHEAD = 7;
	protected static const float TURN_MIN = 20;			//!< Less than this is no corner [deg]
	protected static const float ENEMY_DISTANCE = 35;
	protected static const float ENEMY_AGE_S = 90;
	protected static const float LONGEST_S = 6;

	override string GetName()
	{
		if (m_ePose != SLB_EArmPose.NONE)
			return "BLIND FIRE";

		return "CORNER";
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsWanted()
	{
		// The push through a door or up the stairs has its own way to look first
		SLB_ETaskType task = m_Brain.GetTask();
		if (task == SLB_ETaskType.ASSAULT || task == SLB_ETaskType.STACK || m_Brain.m_bPush || m_Brain.m_bStairs)
			return false;

		if (!m_Body.m_bMove || m_Body.m_eSpeed == EMovementType.SPRINT || m_Brain.IsReloading() || m_Gun.GetAmmo() == 0)
			return false;

		SLB_Contact contact = m_Brain.GetMain();

		// Whoever holds a house does not stop on his way for somebody far outside
		if (contact && m_Brain.IsStationary() && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) > 12)
			return false;

		return contact && !contact.m_bVisible && contact.GetAge() < ENEMY_AGE_S && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < ENEMY_DISTANCE;
	}

	//------------------------------------------------------------------------------------------------
	protected bool FindCorner()
	{
		array<vector> path = {};
		m_Body.GetPath(path);
		if (path.Count() < 2)
			return FindOpening();

		// The part which is already behind him does not count
		vector me = m_Brain.GetPosition();
		int nearest;
		float best = float.MAX;
		vector from = me;
		for (int i = 0; i < path.Count() - 1; i++)
		{
			vector way = path[i + 1] - path[i];
			float part = Math.Clamp(vector.Dot(me - path[i], way) / Math.Max(way.LengthSq(), 0.01), 0, 1);
			vector point = path[i] + way * part;
			float distance = vector.Distance(point, me);
			if (distance >= best)
				continue;

			best = distance;
			nearest = i;
			from = point;
		}

		if (best > 2)
			return FindOpening();

		vector eye = me + "0 1.5 0";
		vector visible = me;
		float walked;
		for (int k = nearest + 1; k < path.Count(); k++)
		{
			float length = vector.Distance(from, path[k]);
			for (float along = STEP; along <= length; along += STEP)
			{
				vector sample = vector.Lerp(from, path[k], along / length);
				if (walked + along > LOOK_AHEAD)
					return FindOpening();

				if (SLB_Utils.IsLineClear(eye, sample + "0 1.3 0", m_Brain.GetEntity()))
				{
					visible = sample;

					// He only stops for a corner in his reach, what comes further on does not matter yet
					if (vector.DistanceXZ(me, visible) > REACH)
						return FindOpening();

					continue;
				}

				if (FindOpening())
					return true;

				return JudgeCorner(me, visible, vector.Lerp(sample, path[k], Math.Min(1, 1.2 / Math.Max(length - along, 0.01))));
			}

			walked += length;
			from = path[k];
		}

		return FindOpening();
	}

	//------------------------------------------------------------------------------------------------
	//! A doorway or a side passage which he is about to walk past, on the side of the enemy
	protected bool FindOpening()
	{
		SLB_Contact contact = m_Brain.GetMain();
		vector me = m_Brain.GetPosition();
		if (!contact || Math.AbsFloat(contact.m_vPosition[1] - me[1]) > 2 || !SLB_Utils.IsIndoors(me))
			return false;

		vector heading = SLB_Utils.DirectionXZ(me, m_Body.m_vMove);
		vector velocity = m_Brain.GetEntity().GetPhysics().GetVelocity();
		if (velocity.Length() > 0.4)
			heading = SLB_Utils.DirectionXZ(vector.Zero, velocity);

		// To the left it turns the other way round
		float sign = 1;
		if (vector.Dot(SLB_Utils.RightOf(heading), SLB_Utils.DirectionXZ(me, contact.m_vPosition)) < 0)
			sign = -1;

		vector eye = me + "0 1.5 0";
		float turn = 1;
		if (vector.Dot(SLB_Utils.RotateY(heading, 90), SLB_Utils.RightOf(heading)) < 0)
			turn = -1;

		float last = -1;
		for (int angle = 85; angle >= 25; angle -= 10)
		{
			vector direction = SLB_Utils.RotateY(heading, angle * sign * turn);
			float clear = SLB_Utils.GetClearDistance(eye, direction, 6);
			if (last > 0 && last < OPENING_NEAR && clear > last + 1.4)
			{
				vector edge = me + SLB_Utils.RotateY(heading, (angle + 10) * sign * turn) * last;
				float ahead = vector.Dot(edge - me, heading);
				if (ahead < 0.2 || ahead > OPENING_NEAR || m_Brain.IsCornerDone(edge))
					return false;

				m_vCorner = edge;
				m_vBehind = me + direction * (last + 1.4);
				m_vHeading = heading;
				m_iSide = sign;
				return m_Brain.CanLeanTo(me, m_vBehind + "0 1.2 0", m_iSide);
			}

			last = clear;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool JudgeCorner(vector me, vector corner, vector behind)
	{
		if (vector.DistanceXZ(me, corner) > REACH || Math.AbsFloat(behind[1] - me[1]) > 1)
			return false;

		vector heading = SLB_Utils.DirectionXZ(me, corner);
		if (vector.DistanceXZ(me, corner) < 0.4)
			heading = SLB_Utils.DirectionXZ(vector.Zero, m_Brain.GetEntity().VectorToParent(vector.Forward));

		vector turn = SLB_Utils.DirectionXZ(me, behind);
		if (vector.Dot(heading, turn) > Math.Cos(TURN_MIN * Math.DEG2RAD) && vector.DistanceXZ(me, corner) > 0.4)
			return false;

		if (m_Brain.IsCornerDone(corner))
			return false;

		m_vCorner = corner;
		m_vBehind = behind;
		m_vHeading = heading;
		m_iSide = -1;
		if (vector.Dot(SLB_Utils.RightOf(heading), turn) > 0)
			m_iSide = 1;

		// Only right at the edge: further back a lean shows him nothing but the wall
		return m_Brain.CanLeanTo(me, m_vBehind + "0 1.2 0", m_iSide);
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		float time = SLB_Utils.GetTime();
		if (active)
		{
			SLB_Contact contact = m_Brain.GetMain();
			bool visible = contact && contact.m_bVisible;
			if (m_ePose != SLB_EArmPose.NONE)
				return 93;

			// Back behind the edge for a moment, then out again
			if (time < m_fHideEnd_ms)
				return 93;

			// He keeps the edge as long as somebody is there to shoot at
			if (visible && m_Gun.GetAmmo() > 0 && time - m_fBegin_ms < 15000)
				return 93;

			float longest = LONGEST_S * 1000;
			if (m_bSawSomebody)
				longest = 15000;

			if (time > m_fEnd_ms || time - m_fBegin_ms > longest || m_Gun.GetAmmo() == 0)
				return 0;

			return 93;
		}

		if (time < m_fNext_ms || !IsWanted())
			return 0;

		m_fNext_ms = time + CHECK_MS;
		if (!FindCorner())
			return 0;

		m_sReason = "leans around the corner to the left";
		if (m_iSide > 0)
			m_sReason = "leans around the corner to the right";

		return 93;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		float time = SLB_Utils.GetTime();
		m_fBegin_ms = time;
		m_fOut_ms = time;
		m_fBurstEnd_ms = 0;
		m_fHideEnd_ms = 0;
		m_ePose = SLB_EArmPose.NONE;
		m_bSawSomebody = false;
		m_iAmmo = m_Gun.GetAmmo();
		m_Body.Stop();
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.m_fLean = m_iSide;

		// Somebody known around there: fire first and look then
		SLB_Contact contact = m_Brain.GetMain();
		m_bFires = false;
		if (contact)
		{
			bool likely = vector.Dot(SLB_Utils.DirectionXZ(m_vCorner, contact.m_vPosition), SLB_Utils.DirectionXZ(m_vCorner, m_vBehind)) > 0;
			float chance = 0.35;
			if (likely && contact.GetAge() < 40)
				chance = 0.85;

			m_bFires = m_Gun.HasAmmoToSpare() && Math.RandomFloat01() < chance;
		}

		m_fEnd_ms = time + Math.RandomFloat(1100, 1700) + 500 * (1 - m_Brain.m_fNerve);
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		m_ePose = SLB_EArmPose.NONE;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_fLean = 0;
		m_Brain.MarkCorner(m_vCorner);
		m_Brain.Log(string.Format("corner done, %1 rounds, saw somebody %2, leaned %3", Math.Max(0, m_iAmmo - m_Gun.GetAmmo()), m_bSawSomebody, m_Brain.IsLeaningOut()));
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		m_Body.Stop();
		vector beyond = m_vBehind + "0 1.2 0";
		if (m_ePose != SLB_EArmPose.NONE)
		{
			m_Body.m_fLean = 0;
			m_Body.m_ePose = m_ePose;
			m_Gun.Shoot(beyond, true);
			if (time < m_fPoseEnd_ms && m_Gun.GetAmmo() > 0)
				return;

			m_ePose = SLB_EArmPose.NONE;
			m_Body.m_ePose = SLB_EArmPose.NONE;
			m_fEnd_ms = time + 1500;
			return;
		}

		bool visible = contact && contact.m_bVisible;
		bool face = visible && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < FACE_TO_FACE;
		if (time < m_fHideEnd_ms && !face)
		{
			m_Body.m_fLean = 0;
			m_Gun.Watch(beyond);
			return;
		}

		if (m_fHideEnd_ms > 0)
		{
			m_fHideEnd_ms = 0;
			m_fBurstEnd_ms = 0;
			m_fOut_ms = time;
			m_sReason = "leans out again";
		}

		m_Body.m_fLean = m_iSide;
		if (visible && m_fBurstEnd_ms == 0)
			m_fBurstEnd_ms = time + Math.RandomFloat(500, 1200) + 300 * m_Brain.m_fNerve;

		// Back in before the answer comes, at once when it is already there
		bool answered = m_Knowledge.m_fShotAt_ms > m_fOut_ms && time - m_fOut_ms > 250;
		if (!face && m_fBurstEnd_ms > 0 && (time > m_fBurstEnd_ms || answered))
		{
			m_bSawSomebody = true;
			m_sReason = "a burst and back behind the edge";
			m_fHideEnd_ms = time + Math.RandomFloat(500, 1300);
			m_fEnd_ms = m_fHideEnd_ms + 1600;
			m_Body.m_fLean = 0;
			m_Gun.Watch(beyond);
			return;
		}

		if (visible)
		{
			m_bSawSomebody = true;
			m_sReason = "shoots around the corner";
			m_Gun.Shoot(contact.GetAimPoint());
			m_fEnd_ms = Math.Max(m_fEnd_ms, time + 900);
			return;
		}

		// Shot at while he leans: head back, only the weapon goes around
		if (m_Knowledge.m_fShotAt_ms > m_fBegin_ms && time - m_fBegin_ms > 300 && m_fPoseEnd_ms < m_fBegin_ms && m_Gun.GetAmmo() > 5)
		{
			m_ePose = m_Brain.FindBlindPose(beyond);
			if (m_ePose != SLB_EArmPose.NONE)
			{
				m_sReason = "was shot at, only the weapon goes around";
				m_fPoseEnd_ms = time + Math.RandomFloat(1500, 2300);
				return;
			}
		}

		if (m_bFires && time - m_fBegin_ms > 250 && time - m_fBegin_ms < 1100)
		{
			m_sReason = "pre-fires around the corner";
			m_Gun.Shoot(beyond);
			return;
		}

		m_Gun.Watch(beyond);
	}
}

//! Somebody is behind the corner and he stands somewhere in front of it: up to the edge, and lean out there
class SLB_LeanOut : SLB_PeekCorner
{
	override float GetHighest() { return 77; }

	protected bool m_bThere;
	protected vector m_vSpot;
	protected float m_fNextTry_ms;
	protected int m_iEmpty;			//!< Looks in a row without seeing anybody
	protected float m_fLastEmpty_ms;

	protected static const int EMPTY_MAX = 2;
	protected static const float NEAR_ENEMY = 20;
	protected static const float SEARCH_REACH = 4.5;

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		float time = SLB_Utils.GetTime();
		SLB_Contact contact = m_Brain.GetMain();
		if (active)
		{
			if (m_bThere)
				return super.Rate(true);

			if (!contact || contact.m_bVisible || GetDuration() > 5 || m_Brain.IsMoveFailing())
				return 0;

			return 77;
		}

		if (time < m_fNextTry_ms || !contact || contact.m_bVisible || contact.GetAge() > 40 || !m_Brain.FightsForHimself() || m_Brain.IsReloading() || m_Gun.GetAmmoPart() < 0.3)
			return 0;

		// Looked twice and nobody there: go on, not the same look again
		if (contact.GetAge() < 2 || time - m_fLastEmpty_ms > 12000)
			m_iEmpty = 0;

		if (m_iEmpty >= EMPTY_MAX)
			return 0;

		m_fNextTry_ms = time + 900;
		vector me = m_Brain.GetPosition();
		if (vector.Distance(contact.m_vPosition, me) > NEAR_ENEMY || Math.AbsFloat(contact.m_vPosition[1] - me[1]) > 2 || !SLB_Utils.IsIndoors(me))
			return 0;

		// Towards himself, or towards the edge where he would come out
		array<vector> goals = {contact.GetAimPoint()};
		array<vector> places = {};
		m_Brain.FindLikelyPlaces(contact.m_vPosition, places);
		foreach (vector place : places)
		{
			if (goals.Count() < 3)
				goals.Insert(place + SLB_Utils.DirectionXZ(place, contact.m_vPosition) * 1.2);
		}

		foreach (vector goal : goals)
		{
			if (!m_Brain.FindLeanSpot(goal, SEARCH_REACH, m_vSpot, m_iSide))
				continue;

			m_vCorner = m_vSpot;
			m_vBehind = goal - "0 1.2 0";
			m_sReason = "goes up to the edge to lean out";
			return 77;
		}

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_bThere = false;
		m_ePose = SLB_EArmPose.NONE;
		m_iAmmo = m_Gun.GetAmmo();
		m_bSawSomebody = false;
		m_Brain.LeaveCover("leans out at the edge");
		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_vSpot, EMovementType.WALK);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		if (m_bThere)
		{
			super.OnUpdate(time);
			if (m_bSawSomebody)
				m_iEmpty = 0;

			return;
		}

		SLB_Contact contact = m_Brain.GetMain();
		if (contact && vector.Distance(m_Brain.GetPosition(), m_vSpot) > 0.35 && !m_Brain.HasArrived())
		{
			m_Gun.Watch(m_vBehind + "0 1.2 0");
			return;
		}

		m_bThere = true;
		m_iEmpty++;
		m_fLastEmpty_ms = time;
		super.OnStart();
		m_sReason = "leans out to the left";
		if (m_iSide > 0)
			m_sReason = "leans out to the right";
	}
}

//! He was hit: some men run for the nearest thing which hides them, others shoot back
class SLB_Hurt : SLB_Decision
{
	override float GetHighest() { return 94; }

	protected float m_fHandled_ms;
	protected ref SLB_Cover m_Found;
	protected bool m_bThere;
	protected bool m_bOnlyHidden;		//!< Out of his line, but no real cover
	protected vector m_vHidden;
	protected float m_fRest_ms;

	protected static const float REACT_MS = 600;
	protected static const float REACH = 12;
	protected static const float LONGEST_S = 5;

	override string GetName()
	{
		return "HIT";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		// Up there he has his own way back from the edge
		if (m_Brain.m_bOnRoof)
			return 0;

		float time = SLB_Utils.GetTime();
		if (active)
		{
			if ((!m_bOnlyHidden && !m_Brain.GetCover()) || (!m_bThere && (GetDuration() > LONGEST_S || m_Brain.IsMoveFailing())) || (m_bThere && time > m_fRest_ms))
				return 0;

			return 94;
		}

		if (m_Knowledge.m_fHit_ms <= m_fHandled_ms || time - m_Knowledge.m_fHit_ms > REACT_MS)
			return 0;

		m_fHandled_ms = m_Knowledge.m_fHit_ms;

		// In the middle of a push everybody keeps going
		if (m_Brain.GetTask() == SLB_ETaskType.ASSAULT || m_Brain.m_bPush || m_Brain.IsThrowing())
			return 0;

		vector me = m_Brain.GetPosition();
		SLB_Contact contact = m_Brain.GetMain();
		vector threat = me + m_Brain.GetFacing() * 10;
		if (contact)
			threat = contact.m_vPosition;

		m_Found = m_Brain.FindCover(threat, 0, REACH);
		m_bOnlyHidden = !m_Found;
		if (m_bOnlyHidden && !m_Brain.FindHidden(threat, 8, m_vHidden))
		{
			m_Brain.Log(string.Format("was hit, health %1, nothing near to hide, fights back", m_Knowledge.m_fHealth));
			return 0;
		}

		string behind = "out of his line";
		if (m_Found)
		{
			m_vHidden = m_Found.m_vPosition;
			behind = "behind " + m_Found.m_sObject;
		}

		// The worse he is hurt and the nearer the cover, the sooner he runs. Close to the enemy fewer turn their back.
		float distance = vector.Distance(me, m_vHidden);
		float chance = 0.5 + 0.6 * (1 - m_Knowledge.m_fHealth) - 0.03 * distance - 0.35 * m_Brain.m_fNerve;
		if (distance < 4)
			chance += 0.2;

		if (contact && contact.m_bVisible && vector.Distance(contact.m_vPosition, me) < 6)
			chance -= 0.3;

		if (m_Gun.GetAmmo() == 0)
			chance = 1;

		bool runs = Math.RandomFloat01() < chance;
		m_Brain.Log(string.Format("was hit, health %1, cover %2 m away, chance to run %3, runs %4", m_Knowledge.m_fHealth, distance, chance, runs));
		if (!runs)
			return 0;

		m_sReason = "was hit, sprints " + behind;
		return 94;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_bThere = false;
		if (m_Found)
			m_Brain.TakeCover(m_Found);
		else
			m_Brain.LeaveCover("was hit");

		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Gun.Down();
		m_Body.MoveTo(m_vHidden, EMovementType.SPRINT);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Cover cover = m_Brain.GetCover();
		if (!cover && !m_bOnlyHidden)
			return;

		if (!m_bThere)
		{
			if ((m_bOnlyHidden && !m_Brain.HasArrived()) || (!m_bOnlyHidden && !m_Brain.IsAtCover()))
				return;

			m_bThere = true;
			m_fRest_ms = time + Math.RandomFloat(1200, 2600);
			m_sReason = "was hit, catches his breath";
			m_Body.Stop();
			if (cover)
				m_Body.m_eStance = cover.m_eHide;
		}

		SLB_Contact contact = m_Brain.GetMain();
		if (contact && contact.m_bVisible)
			m_Gun.Shoot(contact.GetAimPoint());
		else if (contact)
			m_Gun.Watch(m_Brain.GetWatchPoint(contact));
	}
}
