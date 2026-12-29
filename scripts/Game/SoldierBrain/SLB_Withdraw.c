//! The attack in reverse: one half fires while the other half turns around and runs past it, then they swap.
//! Once nobody sees them any more they simply go, the base game walks them.
class SLB_FallBack : Managed
{
	protected SLB_Squad m_Squad;
	protected vector m_vDestination;
	protected int m_iHalf = -1;
	protected float m_fBoundEnd_ms;
	protected float m_fContact_ms;

	protected static const float BOUND = 25;
	protected static const float BOUND_MS = 13000;
	protected static const float LOST_MS = 9000;
	protected static const float CALM = 0.25;

	//------------------------------------------------------------------------------------------------
	void SLB_FallBack(notnull SLB_Squad squad, vector destination)
	{
		m_Squad = squad;
		m_vDestination = destination;
		m_fContact_ms = SLB_Utils.GetTime();
	}

	void SetDestination(vector destination) { m_vDestination = destination; }

	//------------------------------------------------------------------------------------------------
	bool IsContactBroken() { return SLB_Utils.GetTime() - m_fContact_ms > LOST_MS; }

	//------------------------------------------------------------------------------------------------
	void Update(float time)
	{
		array<SLB_Brain> men = m_Squad.GetSoldiers();
		bool contact;
		bool running;
		foreach (SLB_Brain man : men)
		{
			if (man.GetKnowledge().m_fSuppression > CALM || (man.GetMain() && man.GetMain().WasSeenWithin(4)))
				contact = true;

			if (man.HasWithdraw())
				running = true;
		}

		if (contact)
			m_fContact_ms = time;

		if (IsContactBroken() || (running && time < m_fBoundEnd_ms))
			return;

		StartBound(time);
	}

	//------------------------------------------------------------------------------------------------
	//! The half which is closer to the enemy runs past the other one
	protected void StartBound(float time)
	{
		array<SLB_Brain> men = m_Squad.GetSoldiers();
		float left[2] = {0, 0};
		int count[2] = {0, 0};
		foreach (int i, SLB_Brain man : men)
		{
			left[i & 1] = left[i & 1] + vector.DistanceXZ(man.GetPosition(), m_vDestination);
			count[i & 1] = count[i & 1] + 1;
		}

		if (count[0] == 0)
			return;

		m_iHalf = 0;
		if (count[1] > 0 && left[1] / count[1] > left[0] / count[0])
			m_iHalf = 1;

		int other = 1 - m_iHalf;
		float goal = left[m_iHalf] / count[m_iHalf] - BOUND;
		if (count[other] > 0)
			goal = Math.Min(goal, left[other] / count[other] - 0.5 * BOUND);

		goal = Math.Max(goal, 0);
		m_fBoundEnd_ms = time + BOUND_MS;
		foreach (int k, SLB_Brain soldier : men)
		{
			if ((k & 1) != m_iHalf)
			{
				soldier.EndWithdraw();
				continue;
			}

			// Everybody keeps his place in the line, so nobody runs through the fire of the others
			vector position = soldier.GetPosition();
			float distance = Math.Max(vector.DistanceXZ(position, m_vDestination) - goal, 0);
			vector point = SLB_Utils.SnapToGround(position + SLB_Utils.DirectionXZ(position, m_vDestination) * distance);
			vector reachable;
			if (soldier.FindOnNavmesh(point, 6, reachable))
				point = reachable;

			soldier.OrderWithdraw(point);
		}

		if (men.Count() > 1)
			men[other].Call(ECommunicationType.REPORT_COVERING);

		m_Squad.Log(string.Format("FALL BACK: half %1 runs, %2 m to go", m_iHalf, Math.Round(goal)));
	}
}

//! His half turns around and runs, the other one fires
class SLB_Withdraw : SLB_Decision
{
	override float GetHighest() { return 88; }

	override string GetName() { return "FALLS BACK"; }

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		if (!m_Brain.HasWithdraw())
			return 0;

		m_sReason = "the others cover him";
		return 88;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("falls back");
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_Brain.GetWithdraw(), EMovementType.SPRINT);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		m_Gun.Down();
		if (!m_Brain.HasArrived() && !m_Brain.IsMoveFailing() && GetDuration() < 15)
			return;

		m_Body.Stop();
		m_Body.m_eStance = ECharacterStance.CROUCH;
		m_Brain.EndWithdraw();
	}
}
