//! A man of the squad went down here. Everybody near has to do something about it.
class SLB_Loss : Managed
{
	ChimeraCharacter m_Man;
	vector m_vPlace;
	vector m_vFacing;
	float m_fTime_ms;
	int m_iAnswers;			//!< Grenades which were thrown for it

	//------------------------------------------------------------------------------------------------
	void SLB_Loss(IEntity man)
	{
		m_Man = ChimeraCharacter.Cast(man);
		m_fTime_ms = SLB_Utils.GetTime();
		if (!man)
			return;

		m_vPlace = man.GetOrigin();
		m_vFacing = SLB_Utils.DirectionXZ(vector.Zero, man.VectorToParent(vector.Forward));
	}

	//------------------------------------------------------------------------------------------------
	float GetAge()
	{
		return (SLB_Utils.GetTime() - m_fTime_ms) * 0.001;
	}

	//------------------------------------------------------------------------------------------------
	//! Down but not dead
	bool IsWounded()
	{
		return m_Man && m_Man.GetCharacterController() && m_Man.GetCharacterController().GetLifeState() != ECharacterLifeState.DEAD;
	}
}
