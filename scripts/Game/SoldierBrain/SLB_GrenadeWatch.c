//! Follows one grenade from the hand to the bang. It is not thrown when something got into the way,
//! and everybody of the group who can be hit by it runs.
class SLB_GrenadeWatch : Managed
{
	protected SLB_Squad m_Group;
	protected SLB_Brain m_Thrower;
	protected vector m_vTarget;
	protected SLB_EArmPose m_ePose;
	protected IEntity m_Grenade;
	protected bool m_bReleased;
	protected bool m_bExploded;
	protected float m_fStart_ms;
	protected float m_fNextCheck_ms;
	protected vector m_vLast;
	protected vector m_vOrigin;
	protected bool m_bLanded;
	protected float m_fReleased_ms;

	protected vector m_vStill;
	protected float m_fStill_ms;

	protected static const float STILL_MS = 200;
	protected static const int INTERVAL_MS = 0;
	protected static const float CHECK_INTERVAL_MS = 200;
	protected static const float TIMEOUT_MS = 20000;
	protected static const float DANGER_DISTANCE = 9.5;
	static const float NEAR_DISTANCE = 5.5;	//!< So near it does not matter what seems to be in between

	//------------------------------------------------------------------------------------------------
	void SLB_GrenadeWatch(notnull SLB_Squad group, notnull SLB_Brain thrower, vector target, SLB_EArmPose pose)
	{
		m_Group = group;
		m_Thrower = thrower;
		m_vTarget = target;
		m_ePose = pose;
		m_fStart_ms = SLB_Utils.GetTime();
		GetGame().GetCallqueue().CallLater(Update, INTERVAL_MS, true);
	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_GrenadeWatch()
	{
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(Update);
	}

	//------------------------------------------------------------------------------------------------
	bool IsOver()
	{
		return m_bExploded || SLB_Utils.GetTime() - m_fStart_ms > TIMEOUT_MS;
	}

	//------------------------------------------------------------------------------------------------
	bool IsReleased()
	{
		return m_bReleased;
	}

	//------------------------------------------------------------------------------------------------
	//! The grenade has left the hand and is gone
	bool HasExploded()
	{
		return m_bExploded;
	}

	//------------------------------------------------------------------------------------------------
	//! In the air or on the ground, and not a dud
	bool IsLive()
	{
		return m_bReleased && !m_bExploded && m_Grenade && SLB_Utils.GetTime() - m_fReleased_ms < DUD_MS;
	}

	//------------------------------------------------------------------------------------------------
	//! Still in the hand of somebody who is throwing it
	bool IsPending()
	{
		return !m_bReleased && m_Thrower && m_Thrower.IsFit() && m_Thrower.IsThrowing() && SLB_Utils.GetTime() - m_fStart_ms < 8000;
	}

	//------------------------------------------------------------------------------------------------
	SLB_Brain GetThrower() { return m_Thrower; }

	//------------------------------------------------------------------------------------------------
	//! Where the bang will be
	vector GetDangerPosition()
	{
		if (m_bLanded && m_Grenade)
			return m_Grenade.GetOrigin();

		return m_vTarget;
	}

	//------------------------------------------------------------------------------------------------
	//! Can it hurt somebody who stands there?
	bool Reaches(vector position)
	{
		vector danger = GetDangerPosition();
		float distance = vector.Distance(danger, position);
		if (distance > DANGER_DISTANCE)
			return false;

		if (distance < NEAR_DISTANCE)
			return !SLB_Utils.IsWallBetween(danger, position, m_Grenade);

		return IsOpenTo(danger, position, m_Grenade);
	}

	//------------------------------------------------------------------------------------------------
	//! Legs, chest and both shoulders: one line past the frame of a door is not enough
	static bool IsOpenTo(vector danger, vector position, IEntity grenade = null)
	{
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(danger, position)) * 0.35;
		for (float side = -1; side <= 1; side += 1)
		{
			vector body = position + right * side;
			if (SLB_Utils.IsLineClear(danger + "0 0.3 0", body + "0 0.4 0", grenade) || SLB_Utils.IsLineClear(danger + "0 0.3 0", body + "0 1.3 0", grenade))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetHealth(notnull SLB_Brain soldier)
	{
		SCR_DamageManagerComponent damage = SCR_DamageManagerComponent.Cast(soldier.GetEntity().FindComponent(SCR_DamageManagerComponent));
		if (!damage)
			return 0;

		return damage.GetHealthScaled();
	}

	//------------------------------------------------------------------------------------------------
	//! Who of the own men stands in the open towards it, and who was hurt
	protected void CheckOwnMen(bool bang)
	{
		// All of this is only written to the log, and it takes up to six traces for each man
		if (!m_Group.m_bDebug)
			return;

		if (!bang)
			m_aHealth.Clear();

		int exposed;
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			if (!soldier || !soldier.GetEntity())
				continue;

			if (!bang)
			{
				m_aHealth.Insert(soldier, GetHealth(soldier));
				if (Reaches(soldier.GetPosition()))
					exposed++;

				continue;
			}

			if (m_aHealth.Contains(soldier) && GetHealth(soldier) < m_aHealth.Get(soldier) - 0.01 && vector.Distance(soldier.GetPosition(), m_vLast) < 15)
				m_Group.Log(string.Format("%1 lost %2 health at the bang of the own grenade, %3 m away", soldier.GetName(), m_aHealth.Get(soldier) - GetHealth(soldier), vector.Distance(soldier.GetPosition(), m_vLast)));
		}

		if (!bang)
			m_iExposed = exposed;
		else
			m_Group.Log(string.Format("bang, %1 own men were in its reach", m_iExposed));
	}

	protected ref map<SLB_Brain, float> m_aHealth = new map<SLB_Brain, float>();
	protected int m_iExposed;
	protected float m_fFarthest;
	protected static const float DUD_MS = 8000;

	//------------------------------------------------------------------------------------------------
	IEntity GetGrenade() { return m_Grenade; }

	//------------------------------------------------------------------------------------------------
	protected void Finish()
	{
		GetGame().GetCallqueue().Remove(Update);
	}

	//------------------------------------------------------------------------------------------------
	protected void Update()
	{
		float time = SLB_Utils.GetTime();
		if (!m_Group || time - m_fStart_ms > TIMEOUT_MS)
		{
			Finish();
			return;
		}

		if (!m_bReleased)
		{
			UpdateInHand(time);
			return;
		}

		if (!m_Grenade)
		{
			m_bExploded = true;
			CheckOwnMen(true);
			m_Group.OnBang(m_vLast);
			m_Group.Log(string.Format("grenade for %1 is gone after %2 s, %3 m from the aim, height %4 m", m_vTarget, (time - m_fReleased_ms) / 1000, vector.DistanceXZ(m_vLast, m_vTarget), m_vLast[1] - m_vTarget[1]));
			if (SLB_Utils.IsIndoors(m_vTarget) && (!SLB_Utils.IsIndoors(m_vLast) || vector.Distance(m_vLast, m_vOrigin) < 0.5 * vector.Distance(m_vTarget, m_vOrigin)))
				m_Group.OnThrowMissed(m_vTarget, m_vLast);

			Finish();
			return;
		}

		// On its way up to another floor it is below the aim as well, that is no bounce
		bool falling = m_Grenade.GetOrigin()[1] < m_vLast[1] - 0.01;
		m_vLast = m_Grenade.GetOrigin();
		if (!m_bLanded && (vector.DistanceXZ(m_vLast, m_vOrigin) >= vector.DistanceXZ(m_vTarget, m_vOrigin) - 0.4 || time - m_fReleased_ms > 3500))
		{
			m_bLanded = true;
			m_Group.Log(string.Format("grenade for %1 comes down at %2 after %3 s", m_vTarget, m_vLast, (time - m_fReleased_ms) / 1000));
		}

		// Bounced off something: it comes back or lies there, so the danger is where it is and not where it should be
		float flown = vector.DistanceXZ(m_vLast, m_vOrigin);
		m_fFarthest = Math.Max(m_fFarthest, flown);
		if (!m_bLanded && time - m_fReleased_ms > 300 && (flown < m_fFarthest - 0.4 || (falling && flown < 4 && m_vLast[1] < m_vTarget[1] + 0.3)))
		{
			m_bLanded = true;
			m_fNextCheck_ms = 0;
			SLB_Debug.s_iThrowsFailed++;
			if (m_vTarget[1] - m_vOrigin[1] > 1.2)
				SLB_Debug.s_iThrowsUpFailed++;

			m_Group.Log(string.Format("grenade for %1 bounced back, it is at %2, in its way was %3", m_vTarget, m_vLast, SLB_Utils.FindAnythingBetween(m_vOrigin, m_vTarget, m_Grenade)));
		}

		// Stopped short, at his own feet for example, or on its way down past the floor it was meant for
		if (vector.Distance(m_vLast, m_vStill) > 0.15)
		{
			m_vStill = m_vLast;
			m_fStill_ms = time;
		}

		if (!m_bLanded && time - m_fReleased_ms > 300 && (time - m_fStill_ms > STILL_MS || (falling && m_vLast[1] < Math.Min(m_vTarget[1], m_vOrigin[1]) - 2)))
		{
			m_bLanded = true;
			m_fNextCheck_ms = 0;
			SLB_Debug.s_iThrowsFailed++;
			if (m_vTarget[1] - m_vOrigin[1] > 1.2)
				SLB_Debug.s_iThrowsUpFailed++;

			m_Group.Log(string.Format("grenade for %1 did not get there, it is at %2 after %3 s", m_vTarget, m_vLast, (time - m_fReleased_ms) / 1000));
		}

		if (time < m_fNextCheck_ms)
			return;

		m_fNextCheck_ms = time + CHECK_INTERVAL_MS;
		CheckOwnMen(false);
		// It is still on its way
		if (m_bLanded || time - m_fReleased_ms > 500)
			WarnGroup();
	}

	//------------------------------------------------------------------------------------------------
	//! The game throws every grenade flat and at full speed. Give it the arc which was checked before.
	protected void Lob()
	{
		m_fReleased_ms = SLB_Utils.GetTime();
		vector origin = m_Thrower.GetThrowOrigin(m_Thrower.GetPosition(), m_vTarget, m_ePose);

		// From the open hand it is already where it should be, and not next to his own head
		if (m_ePose == SLB_EArmPose.NONE)
			origin = m_Grenade.GetOrigin();

		// Through a window it has to start in line with the hole
		vector planned;
		if (m_Thrower.m_vThrowHole != vector.Zero && m_Thrower.CanThrowThrough(m_Thrower.GetPosition(), m_vTarget, m_Thrower.m_vThrowHole, planned) && vector.Distance(planned, origin) < 1.3)
			origin = planned;

		m_vOrigin = origin;
		vector velocity;
		if (!SLB_Utils.FindThrow(origin, m_vTarget, m_Thrower.GetEntity(), velocity))
		{
			// From where it was checked, or at least far enough down the same way
			vector hand = origin;
			origin = m_Thrower.GetThrowOrigin(m_Thrower.GetPosition(), m_vTarget, m_ePose);
			bool found = SLB_Utils.FindThrow(origin, m_vTarget, m_Thrower.GetEntity(), velocity);
			vector full = m_vTarget;
			for (float part = 0.85; !found && part > 0.4; part -= 0.15)
			{
				vector shorter = vector.Lerp(m_Thrower.GetPosition(), full, part);
				shorter[1] = full[1];
				if (vector.Distance(shorter, m_Thrower.GetPosition()) < 4)
					break;

				found = SLB_Utils.FindThrow(origin, shorter, m_Thrower.GetEntity(), velocity);
				if (found)
					m_vTarget = shorter;
			}

			if (!found)
			{
				m_Group.Log(m_Thrower.GetName() + " found no arc in the last moment, everybody runs");
				m_bLanded = true;
				return;
			}

			m_Group.Log(string.Format("%1 corrects the throw, hand at %2, origin %3", m_Thrower.GetName(), hand, origin));
			m_vOrigin = origin;
		}

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_Thrower.GetEntity().FindComponent(SCR_CharacterControllerComponent));
		if (controller)
			controller.SLB_Lob(m_Grenade, origin, velocity);

		ProjectileMoveComponent movement = ProjectileMoveComponent.Cast(m_Grenade.FindComponent(ProjectileMoveComponent));
		if (movement)
			m_Group.Log(string.Format("%1 is off by %2 m/s", m_Thrower.GetName(), vector.Distance(movement.GetVelocity(), velocity)));

		m_Group.Log(string.Format("%1 lobs it with %2 m/s, %3 m up, for %4", m_Thrower.GetName(), velocity.Length(), Math.Max(velocity[1], 0) * velocity[1] / 19.62, m_vTarget));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateInHand(float time)
	{
		if (!m_Thrower || !SLB_Utils.IsAlive(m_Thrower.GetEntity()))
		{
			// He may have dropped it
			m_bReleased = m_Grenade != null;
			if (!m_bReleased)
				Finish();

			return;
		}

		if (m_Grenade && !m_Grenade.GetParent())
		{
			m_bReleased = true;
			m_Thrower.OnGrenadeReleased();
			SLB_Utils.s_ThrownGrenade = m_Grenade;
			Lob();
			SLB_Utils.s_ThrownGrenade = null;
			SLB_Debug.s_iThrows++;
			if (m_vTarget[1] - m_Grenade.GetOrigin()[1] > 1.2)
				SLB_Debug.s_iThrowsUp++;

			m_Group.Log(string.Format("%1 threw from %2, he stands at %3", m_Thrower.GetName(), m_Grenade.GetOrigin(), m_Thrower.GetPosition()));
			return;
		}

		if (!m_Thrower.IsThrowing())
		{
			if (!m_Thrower.IsHandThrowing())
				Finish();

			return;
		}

		IEntity held = m_Thrower.GetHeldGrenade();
		if (held)
			m_Grenade = held;

		if (time < m_fNextCheck_ms || m_Thrower.IsHandThrowing())
			return;

		m_fNextCheck_ms = time + CHECK_INTERVAL_MS;
		// It takes him two seconds to get it out, and the others do not stand still
		bool friends = m_Group && (m_Group.IsMateInBlast(m_vTarget, m_Thrower) || m_Thrower.GetGun().IsOutsiderNear(m_vTarget));
		if (!friends && m_Thrower.CanThrow(m_vTarget, m_ePose))
			return;

		m_Group.Log(string.Format("%1 does not throw, something is in the way, own men at the target: %2", m_Thrower.GetName(), friends));
		m_Thrower.CancelThrow();
		Finish();
	}

	//------------------------------------------------------------------------------------------------
	protected void WarnGroup()
	{
		vector position = m_Grenade.GetOrigin();
		bool warned;
		foreach (SLB_Brain soldier : m_Group.GetSoldiers())
		{
			float distance = vector.Distance(soldier.GetPosition(), position);
			if (distance > DANGER_DISTANCE)
				continue;

			if (!Reaches(soldier.GetPosition()))
				continue;

			if (soldier.RunFromGrenade(m_Grenade))
				warned = true;
		}

		if (warned)
			m_Group.OnGrenadeTooClose();
	}
}
