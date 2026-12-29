//! A truck of his own side honks behind him: off the road, to the side he is on already
class SLB_GiveWay : SLB_Decision
{
	override float GetHighest() { return 82; }

	protected static const float HORN_S = 4;
	protected static const float NEAR = 14;
	protected static const float ASIDE = 5;
	protected static const float WAIT_S = 6;

	override string GetName() { return "GIVES WAY"; }

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		IEntity vehicle = m_Knowledge.m_Honking;
		if (!vehicle)
			return 0;

		if (active)
		{
			if (GetDuration() < WAIT_S)
				return 82;

			m_Knowledge.m_Honking = null;
			return 0;
		}

		if (SLB_Utils.GetTime() - m_Knowledge.m_fHonk_ms > HORN_S * 1000 || vector.Distance(vehicle.GetOrigin(), m_Brain.GetPosition()) > NEAR)
			return 0;

		m_sReason = "a truck wants to pass";
		return 82;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("a truck wants to pass");
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_eStance = ECharacterStance.STAND;

		vector mat[4];
		m_Knowledge.m_Honking.GetWorldTransform(mat);
		vector me = m_Brain.GetPosition();
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(vector.Zero, mat[2]));
		float side = vector.Dot(me - mat[3], right);
		if (side < 0)
			right = -right;

		vector place;
		if (m_Brain.FindOnNavmesh(me + right * ASIDE, 1.5, place) || m_Brain.FindOnNavmesh(me - right * (ASIDE + Math.AbsFloat(side) * 2), 1.5, place))
			m_Body.MoveTo(place, EMovementType.RUN);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time) { m_Gun.Down(); }
}
