//! Alone on the roof: from a few steps behind the edge nobody sees him. Up to the edge, a burst down, back again, at another place each time.
class SLB_RoofMan : SLB_Decision
{
	override float GetHighest() { return 82.6; }

	protected bool m_bOut;
	protected vector m_vEdge;
	protected vector m_vBack;
	protected float m_fEnd_ms;
	protected float m_fNextSearch_ms;
	protected vector m_vLast;

	protected static const float BACK = 3.2;

	override string GetName()
	{
		if (m_bOut)
			return "ROOF EDGE";

		return "ROOF BACK";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!m_Brain.m_bOnRoof || m_Brain.GetTask() != SLB_ETaskType.NONE || !contact || contact.GetAge() > 60)
			return 0;

		// He fell or went down, or they are up here with him
		vector me = m_Brain.GetPosition();
		if (SLB_Utils.IsIndoors(me))
		{
			m_Brain.m_bOnRoof = false;
			return 0;
		}

		if (contact.m_vPosition[1] > me[1] - 1.5 && vector.Distance(contact.m_vPosition, me) < 25)
			return 0;

		if (active)
			return 82.6;

		float time = SLB_Utils.GetTime();
		if (time < m_fNextSearch_ms)
			return 0;

		m_fNextSearch_ms = time + 1500;
		if (!FindEdge(contact))
			return 0;

		m_sReason = "fires down from the roof";
		return 82.6;
	}

	//------------------------------------------------------------------------------------------------
	//! The edge on their side, and not the same place twice
	protected bool FindEdge(notnull SLB_Contact contact)
	{
		SLB_PostSet house = m_Brain.GetSquad().FindBuildingAt(m_Brain.GetPosition());
		if (!house || house.m_aRoof.IsEmpty())
			return false;

		float best = float.MAX;
		foreach (vector place : house.m_aRoof)
		{
			float score = vector.DistanceXZ(place, contact.m_vPosition) + Math.RandomFloat(0, 5);
			if (vector.Distance(place, m_vLast) < 2)
				score += 6;

			if (score >= best || !IsRoofBetween(m_Brain.GetPosition(), place, m_Brain.GetEntity()))
				continue;

			best = score;
			m_vEdge = place;
		}

		if (best == float.MAX)
			return false;

		m_vBack = GetBack(house, m_vEdge);
		m_vLast = m_vEdge;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! A few steps from the edge towards the middle of the roof, as far as there is roof under him
	static vector GetBack(notnull SLB_PostSet house, vector edge)
	{
		vector min, max;
		house.m_Entity.GetWorldBounds(min, max);
		vector inwards = SLB_Utils.DirectionXZ(edge, (min + max) * 0.5);
		for (float distance = BACK; distance > 1; distance -= 0.7)
		{
			vector place = edge + inwards * distance;
			if (IsRoofBetween(edge, place))
				return place;
		}

		return edge;
	}

	//------------------------------------------------------------------------------------------------
	//! No hatch, no shaft and no chimney on the straight way
	static bool IsRoofBetween(vector from, vector to, IEntity himself = null)
	{
		if (!SLB_Utils.IsLineClear(from + "0 0.6 0", to + "0 0.6 0", himself) || !SLB_Utils.IsLineClear(from + "0 1.4 0", to + "0 1.4 0", himself))
			return false;

		vector direction = SLB_Utils.DirectionXZ(from, to);
		vector right = SLB_Utils.RightOf(direction);
		float length = vector.DistanceXZ(from, to);
		for (float way = 0.5; way <= length + 0.3; way += 0.35)
		{
			for (int side = -1; side <= 1; side++)
			{
				vector place = from + direction * way + right * (side * 0.35);
				if (Math.AbsFloat(SLB_Utils.FindSurfaceBelow(place + "0 0.6 0", from[1] - 1.5) - from[1]) > 0.45)
					return false;
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false when there is no straight way over the roof
	protected bool GoTo(vector place, EMovementType speed)
	{
		if (!IsRoofBetween(m_Brain.GetPosition(), place, m_Brain.GetEntity()))
			return false;

		m_Body.MoveTo(place, speed);
		if (!m_Body.m_bMove || vector.Distance(m_Body.m_vMove, place) > 0.2)
			return false;

		m_Body.m_bDirect = true;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("to the edge of the roof");
		GoBack(SLB_Utils.GetTime(), Math.RandomFloat(500, 1500));
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		m_Body.m_ePose = SLB_EArmPose.NONE;
	}

	//------------------------------------------------------------------------------------------------
	protected void GoBack(float time, float stay)
	{
		m_bOut = false;
		m_fEnd_ms = time + stay;
		m_Body.m_fLean = 0;
		m_Body.m_eStance = ECharacterStance.CROUCH;
		GoTo(m_vBack, EMovementType.RUN);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact)
			return;

		if (!m_bOut)
		{
			m_Gun.Watch(contact.GetAimPoint());
			if (m_Body.m_bMove && m_Brain.HasArrived())
				m_Body.Stop();

			if (time < m_fEnd_ms || m_Brain.IsReloading() || m_Gun.GetAmmo() == 0 || !FindEdge(contact))
				return;

			m_bOut = true;
			m_fEnd_ms = time + 6000;
			m_Body.m_eStance = ECharacterStance.CROUCH;
			GoTo(m_vEdge, EMovementType.WALK);
			return;
		}

		if (m_Body.m_bMove && m_Brain.HasArrived())
		{
			m_Body.Stop();
			m_fEnd_ms = Math.Min(m_fEnd_ms, time + Math.RandomFloat(2200, 3800));
		}

		if (contact.m_bVisible)
			m_Gun.Shoot(contact.GetAimPoint());
		else if (!m_Body.m_bMove && contact.GetAge() < 15 && m_Gun.HasAmmoToSpare())
			m_Gun.Shoot(contact.GetAimPoint());
		else
			m_Gun.Watch(contact.GetAimPoint());

		if (time > m_fEnd_ms || m_Gun.GetAmmo() == 0 || (m_Knowledge.IsShotAt(0.4) && !m_Body.m_bMove))
			GoBack(time, Math.RandomFloat(1500, 4000));
	}
}
