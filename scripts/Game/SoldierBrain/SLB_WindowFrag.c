//! Somebody is known on an upper floor and he is outside: shoot the glass away, then a grenade through the window
class SLB_WindowFrag : SLB_Decision
{
	override float GetHighest() { return 95; }

	protected float m_fNext_ms;
	protected vector m_vWindow;		//!< Middle of the opening
	protected vector m_vOut;		//!< From the room to the outside
	protected vector m_vSpot;
	protected vector m_vTarget;
	protected int m_iStep;			//!< 0 on the way, 1 shoots the glass, 2 throws, 3 over
	protected float m_fStep_ms;
	protected int m_iNoGround;
	protected int m_iTooFar;
	protected int m_iNoView;
	protected ref array<vector> m_aWindows = {};
	protected ref array<vector> m_aOut = {};

	protected static const float AGE_S = 25;
	protected static const float HEIGHT_MIN = 1.8;		//!< Above him
	protected static const float DISTANCE_MAX = 40;
	protected static const float WINDOW_REACH = 7;		//!< From where he was seen to the window
	protected static const float INTO_ROOM = 2.2;
	protected static const float WALK_MS = 9000;
	protected static const float GLASS_MS = 3500;

	//------------------------------------------------------------------------------------------------
	override string GetName()
	{
		return "WINDOW";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		float time = SLB_Utils.GetTime();
		if (active)
		{
			if (m_iStep == 3 || m_Knowledge.m_Grenade)
				return 0;

			if (m_iStep == 2)
			{
				if (m_Brain.IsThrowing() && !m_Brain.IsThrowDone())
					return 95;

				return 0;
			}

			// Whoever is shot at has other worries
			if (m_Knowledge.IsShotAt(0.7) || (m_Brain.GetMain() && m_Brain.GetMain().m_bVisible && m_Brain.GetMain().m_bCanHurt))
				return 0;

			return 76;
		}

		if (time < m_fNext_ms)
			return 0;

		m_fNext_ms = time + 3000;
		SLB_Squad squad = m_Brain.GetSquad();
		if (!squad || squad.IsStationary() || m_Brain.GetTask() != SLB_ETaskType.NONE || !m_Brain.HasGrenade() || m_Brain.IsReloading() || m_Knowledge.IsShotAt(3))
			return 0;

		vector me = m_Brain.GetPosition();
		SLB_Contact enemy;
		foreach (SLB_Contact contact : squad.GetContacts())
		{
			if (contact.GetSeenAge() > AGE_S || !SLB_Utils.IsAlive(contact.m_Enemy) || contact.m_vPosition[1] - me[1] < HEIGHT_MIN || vector.Distance(contact.m_vPosition, me) > DISTANCE_MAX)
				continue;

			if (contact.IsIndoors() && (!enemy || contact.GetSeenAge() < enemy.GetSeenAge()))
				enemy = contact;
		}

		if (!enemy || SLB_Utils.IsIndoors(me))
			return 0;

		// Nobody of his own up there
		foreach (SLB_Brain man : squad.GetSoldiers())
		{
			if (man && SLB_Utils.IsAlive(man.GetEntity()) && Math.AbsFloat(man.GetPosition()[1] - enemy.m_vPosition[1]) < 2 && vector.Distance(man.GetPosition(), enemy.m_vPosition) < 12)
				return 0;
		}

		FindWindows(enemy.m_vPosition, me);
		if (!FindSpot(enemy.m_vPosition, me))
		{
			m_fNext_ms = time + 8000;
			m_Brain.Log(string.Format("no grenade through a window: %1 windows near %2, none with a place below it: %3 without ground, %4 too far from %5, %6 without a view", m_aWindows.Count(), enemy.m_vPosition, m_iNoGround, m_iTooFar, me, m_iNoView));
			return 0;
		}

		if (!squad.RequestGrenade(m_vTarget))
			return 0;

		m_sReason = "goes below a window for a grenade";
		return 76;
	}

	//------------------------------------------------------------------------------------------------
	//! From the room outwards: where a line leaves the house there is a hole, with or without glass
	protected void FindWindows(vector enemy, vector me)
	{
		m_aWindows.Clear();
		m_aOut.Clear();
		vector eye = enemy + "0 1.4 0";
		vector bearing = SLB_Utils.DirectionXZ(enemy, me);
		for (int turn = 0; turn < 24; turn++)
		{
			vector outside = SLB_Utils.RotateY(bearing, 15 * turn);
			if (vector.Dot(outside, bearing) < 0 || !SLB_Utils.IsLineClear(eye, eye + outside * (WINDOW_REACH + 4)))
				continue;

			// The last place with a roof is inside
			float inside = -1;
			for (float along = 0; along <= WINDOW_REACH; along += 0.5)
			{
				if (SLB_Utils.IsIndoors(enemy + outside * along + "0 0.2 0"))
					inside = along;
			}

			if (inside < 0 || inside >= WINDOW_REACH)
				continue;

			m_aWindows.Insert(eye + outside * (inside + 0.25));
			m_aOut.Insert(outside);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Far enough back that the arc goes over the sill, not so far that he misses the window
	protected bool FindSpot(vector enemy, vector me)
	{
		float best = float.MAX;
		m_iNoGround = 0;
		m_iTooFar = 0;
		m_iNoView = 0;
		foreach (int i, vector window : m_aWindows)
		{
			for (float back = 6; back <= 15; back += 1.5)
			{
				for (int side = -1; side <= 1; side++)
				{
					vector outside = SLB_Utils.RotateY(m_aOut[i], side * 18);
					vector place;
					if (!m_Brain.FindOnNavmesh(SLB_Utils.SnapToGround(window + outside * back), 0.8, place) || window[1] - place[1] < HEIGHT_MIN)
					{
						m_iNoGround++;
						continue;
					}

					float score = vector.Distance(place, me) + 0.5 * Math.AbsFloat(back - 8);
					if (score >= best)
						continue;

					if (score > 25)
					{
						m_iTooFar++;
						continue;
					}

					if (SLB_Utils.IsIndoors(place) || !SLB_Utils.IsLineClear(place + "0 1.7 0", window, m_Brain.GetEntity()))
					{
						m_iNoView++;
						continue;
					}

					best = score;
					m_vWindow = window;
					m_vOut = outside;
					m_vSpot = place;
					m_vTarget = Vector(window[0], enemy[1] + 0.3, window[2]) - outside * INTO_ROOM;
				}
			}
		}

		return best < float.MAX;
	}

	//------------------------------------------------------------------------------------------------
	//! Glass stops a grenade, so here it counts
	protected bool IsOpen()
	{
		vector eye = m_Brain.GetPosition() + "0 1.7 0";
		vector direction = vector.Direction(eye, m_vWindow);
		float distance = direction.Length() + 0.6;
		return SLB_Utils.GetClearDistance(eye + direction.Normalized() * 0.6, direction.Normalized(), distance - 0.6) >= distance - 0.65;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_iStep = 0;
		m_fStep_ms = SLB_Utils.GetTime();
		m_Brain.LeaveCover("a grenade through the window");
		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_vSpot, EMovementType.RUN);
		m_Brain.Log(string.Format("goes to %1 for a grenade through the window at %2", m_vSpot, m_vWindow));
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		if (m_iStep == 0)
		{
			m_Gun.Watch(m_vWindow);
			if (vector.DistanceXZ(m_Brain.GetPosition(), m_vSpot) > 0.6 && !m_Brain.HasArrived())
			{
				if (time - m_fStep_ms > WALK_MS)
					GiveUp("did not get below the window");

				return;
			}

			m_Body.Stop();
			m_iStep = 1;
			m_fStep_ms = time;
			m_sReason = "shoots the window out";
			return;
		}

		if (m_iStep != 1)
			return;

		if (time - m_fStep_ms > 400 && IsOpen())
		{
			// A little deeper or less deep, as the sill allows
			for (float depth = 0; depth < 4; depth += 0.8)
			{
				vector target = m_vTarget - m_vOut * (depth - 0.8);
				if (!m_Brain.CanThrow(target, SLB_EArmPose.NONE))
					continue;

				m_iStep = 2;
				m_sReason = "throws a grenade through the window";
				m_Brain.Log(string.Format("throws it through the window after %1 s, for %2", (time - m_fStep_ms) * 0.001, target));
				m_Brain.ThrowGrenade(target, SLB_EArmPose.NONE);
				return;
			}
		}

		if (time - m_fStep_ms > GLASS_MS)
		{
			GiveUp(string.Format("no throw through the window, open %1", IsOpen()));
			return;
		}

		// Across the pane, not always the same hole
		vector right = SLB_Utils.RightOf(m_vOut);
		m_Gun.Shoot(m_vWindow + right * (0.3 * Math.Sin((time - m_fStep_ms) * 0.004)), false, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveUp(string why)
	{
		m_iStep = 3;
		m_fNext_ms = SLB_Utils.GetTime() + 12000;
		m_Brain.Log(why);
	}

	//------------------------------------------------------------------------------------------------
	//! It may fall back down
	override void OnStop()
	{
		m_fNext_ms = SLB_Utils.GetTime() + 12000;
	}
}

//! From outside: stays low below a window and holds the weapon over the sill into the room
class SLB_WindowBlind : SLB_Decision
{
	override float GetHighest() { return 81; }

	protected float m_fNext_ms;
	protected vector m_vSpot;
	protected vector m_vAim;
	protected SLB_EArmPose m_ePose;
	protected float m_fFire_ms;

	protected static const float WAY_MAX = 16;
	protected static const float AGE_S = 15;
	protected static const float DEPTH = 10;

	//------------------------------------------------------------------------------------------------
	override string GetName()
	{
		return "SILL";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		float time = SLB_Utils.GetTime();
		SLB_Contact contact = m_Brain.GetMain();
		if (active)
		{
			if (!contact || GetDuration() > 8 || m_Gun.GetAmmo() == 0 || (m_fFire_ms > 0 && time > m_fFire_ms) || (m_ePose == SLB_EArmPose.NONE && contact.m_bVisible) || m_Brain.IsMoveFailing())
				return 0;

			return 81;
		}

		if (time < m_fNext_ms)
			return 0;

		m_fNext_ms = time + 1500;
		SLB_Squad squad = m_Brain.GetSquad();
		if (!squad || squad.IsStationary() || !contact || contact.m_bVisible || contact.GetAge() > AGE_S || !contact.IsIndoors() || m_Brain.GetTask() != SLB_ETaskType.NONE || m_Brain.IsReloading() || !m_Gun.HasAmmoToSpare())
			return 0;

		vector me = m_Brain.GetPosition();
		SLB_PostSet house = squad.FindBuildingAt(contact.m_vPosition);
		if (!house || SLB_Utils.IsIndoors(me) || vector.Distance(contact.m_vPosition, me) > WAY_MAX + DEPTH)
			return 0;

		// Not into a room where his own men are
		foreach (SLB_Brain mate : squad.GetSoldiers())
		{
			if (mate && mate != m_Brain && vector.Distance(mate.GetPosition(), contact.m_vPosition) < DEPTH && SLB_Utils.IsIndoors(mate.GetPosition()))
				return 0;
		}

		float best = WAY_MAX;
		foreach (SLB_Post post : house.m_aPosts)
		{
			vector place;
			if (!post.m_bHasParapet || vector.Distance(post.m_vPosition, contact.m_vPosition) > DEPTH || vector.Distance(post.m_vPosition, me) > WAY_MAX + 2)
				continue;

			if (!m_Brain.FindOnNavmesh(SLB_Utils.SnapToGround(post.m_vPosition + post.m_vDirection * 1.5), 0.6, place) || SLB_Utils.IsIndoors(place) || squad.IsMateWithin(m_Brain, place, 1.5))
				continue;

			// The sill has to be where arms reach over it
			float way = vector.Distance(place, me);
			if (way >= best || Math.AbsFloat(place[1] - post.m_vPosition[1]) > 0.7)
				continue;

			best = way;
			m_vSpot = place;
			m_vAim = contact.GetAimPoint();
		}

		if (best >= WAY_MAX)
			return 0;

		m_sReason = "goes below the window, the weapon over the sill";
		return 81;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_fFire_ms = 0;
		m_ePose = SLB_EArmPose.NONE;
		m_Brain.LeaveCover("to the window from outside");
		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_vSpot, EMovementType.RUN);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (contact && contact.IsIndoors())
			m_vAim = contact.GetAimPoint();

		if (!m_Brain.HasArrived())
		{
			m_Gun.Watch(m_vAim);
			return;
		}

		m_Body.Stop();
		m_Body.m_eStance = ECharacterStance.CROUCH;
		if (!m_Body.IsStanceReached())
			return;

		if (m_ePose == SLB_EArmPose.NONE)
		{
			m_ePose = m_Brain.FindBlindPose(m_vAim);
			m_fFire_ms = time + Math.RandomFloat(1800, 3000);
			if (m_ePose == SLB_EArmPose.NONE)
			{
				m_Brain.Log("no way over the sill from " + m_Brain.GetPosition());
				m_fFire_ms = 1;
				return;
			}
		}

		m_Body.m_ePose = m_ePose;
		m_Gun.Shoot(m_vAim, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		if (m_ePose != SLB_EArmPose.NONE)
			m_Brain.Log(string.Format("fire over the sill over, %1 rounds, wait '%2'", m_Gun.m_iBlindShots, m_Gun.m_sWait));

		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_ePose = SLB_EArmPose.NONE;
		m_fNext_ms = SLB_Utils.GetTime() + 7000;
	}
}
