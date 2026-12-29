//! The enemy changes his magazine right there: that is the moment to go at him, firing on the way
class SLB_RushReload : SLB_Decision
{
	override float GetHighest() { return 78; }

	protected float m_fNext_ms;
	protected ref SLB_Contact m_Target;
	protected float m_fNextGoal_ms;

	protected static const float DISTANCE_MAX = 16;
	protected static const float HEARD_DISTANCE = 9;	//!< The clatter of a magazine carries this far
	protected static const float TIME_MAX_S = 4;

	//------------------------------------------------------------------------------------------------
	override string GetName()
	{
		return "RUSH";
	}

	//------------------------------------------------------------------------------------------------
	//! Only what he can see or hear
	protected bool IsReloadingNoticed(notnull SLB_Contact contact)
	{
		ChimeraCharacter enemy = ChimeraCharacter.Cast(contact.m_Enemy);
		if (!enemy || !enemy.GetCharacterController() || !enemy.GetCharacterController().IsReloading())
			return false;

		return contact.m_bVisible || (contact.GetSeenAge() < 6 && vector.Distance(enemy.GetOrigin(), m_Brain.GetPosition()) < HEARD_DISTANCE);
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact || !SLB_Utils.IsAlive(contact.m_Enemy))
			return 0;

		if (active)
		{
			if (contact != m_Target || GetDuration() > TIME_MAX_S || m_Brain.IsMoveFailing() || m_Gun.GetAmmo() == 0 || (GetDuration() > 1.5 && !IsReloadingNoticed(contact)))
				return 0;

			return 78;
		}

		float time = SLB_Utils.GetTime();
		if (time < m_fNext_ms || m_Brain.IsStationary() || m_Brain.IsReloading() || !m_Brain.FightsForHimself() || m_Knowledge.IsShotAt(0.5) || m_Knowledge.m_fSuppression > 0.6)
			return 0;

		vector me = m_Brain.GetPosition();
		float distance = vector.Distance(contact.m_vPosition, me);
		if (distance < 2.5 || distance > DISTANCE_MAX || Math.AbsFloat(contact.m_vPosition[1] - me[1]) > 1 || !m_Gun.HasAmmoToSpare() || !IsReloadingNoticed(contact))
			return 0;

		m_fNext_ms = time + 6000;
		m_Target = contact;
		m_sReason = "the enemy reloads, goes at him";
		return 78;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("the enemy reloads");
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_eStance = ECharacterStance.STAND;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		if (!m_Target)
			return;

		// He runs after a man who moves: a new goal in every frame would start the search for a way in every frame
		if (vector.Distance(m_Target.m_vPosition, m_Brain.GetPosition()) <= 2.5)
			m_Body.Stop();
		else if (time >= m_fNextGoal_ms || !m_Body.m_bMove)
		{
			m_fNextGoal_ms = time + 250;
			m_Body.MoveTo(m_Target.m_vPosition, EMovementType.RUN);
		}

		m_Gun.Shoot(m_Target.GetAimPoint());
	}

	//------------------------------------------------------------------------------------------------
	override void OnStop()
	{
		m_Body.Stop();
	}
}
