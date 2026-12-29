//! Ordered to defend and still outside: into the house, to a window on the side the enemy comes from.
//! Once he is in, SLB_Defend finds him the exact place.
class SLB_ManHouse : SLB_Decision
{
	override float GetHighest() { return 81; }

	protected SLB_Post m_Post;
	protected float m_fNext_ms;
	protected static const float RETRY_MS = 3000;
	protected static const float TIMEOUT_S = 40;
	protected static const float SIDE_BONUS = 6;
	protected static const float FLOOR_PENALTY = 2;

	override string GetName() { return "INTO THE HOUSE"; }

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Squad squad = m_Brain.GetSquad();
		if (!squad || !squad.IsStationary() || m_Brain.m_bOnRoof || squad.IsWaitingToStart(m_Brain) || m_Brain.GetTask() != SLB_ETaskType.NONE)
			return 0;

		// A fight at his feet comes first
		if (m_Brain.GetMain() && m_Brain.GetMain().m_bVisible && vector.Distance(m_Brain.GetMain().m_vPosition, m_Brain.GetPosition()) < 25)
			return 0;

		if (active)
		{
			if (m_Post && !m_Brain.HasArrived() && !m_Brain.IsMoveFailing() && GetDuration() < TIMEOUT_S)
				return 81;

			m_fNext_ms = SLB_Utils.GetTime() + RETRY_MS;
			return 0;
		}

		if (SLB_Utils.GetTime() < m_fNext_ms || squad.FindBuildingAt(m_Brain.GetPosition()))
			return 0;

		m_fNext_ms = SLB_Utils.GetTime() + RETRY_MS;
		m_Post = FindPost(squad);
		if (!m_Post)
			return 0;

		m_sReason = string.Format("%1 m to his window", Math.Round(vector.Distance(m_Post.m_vPosition, m_Brain.GetPosition())));
		return 81;
	}

	//------------------------------------------------------------------------------------------------
	protected SLB_Post FindPost(notnull SLB_Squad squad)
	{
		vector me = m_Brain.GetPosition();
		vector enemy;
		bool known = squad.GetReport(enemy);
		if (m_Brain.GetMain())
		{
			enemy = m_Brain.GetMain().m_vPosition;
			known = true;
		}

		SLB_Post best;
		float bestScore = -float.MAX;
		foreach (SLB_PostSet house : squad.GetBuildings())
		{
			if (!house || !house.m_bReady || !house.m_bReachKnown)
				continue;

			foreach (SLB_Post post : house.m_aPosts)
			{
				if (!house.IsFree(post, m_Brain))
					continue;

				float score = post.m_fScore - 0.2 * vector.Distance(post.m_vPosition, me) - FLOOR_PENALTY * Math.AbsFloat(post.m_vPosition[1] - me[1]) / 3;
				if (known)
					score += SIDE_BONUS * vector.Dot(post.m_vDirection, SLB_Utils.DirectionXZ(post.m_vPosition, enemy));

				if (score <= bestScore)
					continue;

				best = post;
				bestScore = score;
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Post.m_Occupant = m_Brain;
		m_Brain.LeaveCover("into the house");
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_Post.m_vPosition, EMovementType.SPRINT);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time) { m_Gun.Down(); }

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		if (m_Post && m_Post.m_Occupant == m_Brain)
			m_Post.m_Occupant = null;

		m_Post = null;
	}
}
