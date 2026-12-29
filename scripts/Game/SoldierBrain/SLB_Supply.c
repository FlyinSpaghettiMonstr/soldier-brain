//! Brings magazines from those who have them to those who run out. Goes through one man's pockets at a time.
class SLB_Supply : Managed
{
	protected SLB_Squad m_Squad;
	protected SLB_Brain m_Donor;
	protected SLB_Brain m_Receiver;
	protected float m_fNext_ms;
	protected float m_fStart_ms;
	protected int m_iNext;

	protected static const float INTERVAL_MS = 1500;
	protected static const float REACH = 45;
	protected static const float HAND_OVER = 2.5;
	protected static const float TIMEOUT_MS = 25000;
	protected static const float CALM = 0.35;
	protected static const int LOW = 1;
	protected static const int KEEP = 3;
	protected static const int GIVE_MAX = 3;
	protected static const int STOCK_KEEP = 2;			//!< A garrison man with fewer magazines takes one from the stock
	protected static const float STOCK_MS = 12000;
	protected static const float STOCK_GRENADE_MS = 75000;
	protected static const int STOCK_GRENADES = 3;		//!< For each man

	//------------------------------------------------------------------------------------------------
	void SLB_Supply(notnull SLB_Squad squad)
	{
		m_Squad = squad;
	}

	//------------------------------------------------------------------------------------------------
	//! A garrison has boxes in its building. He takes what he carried at the start, one piece at a time, and only
	//! while nobody shoots at him.
	protected void TakeFromStock(notnull SLB_Brain man, float time)
	{
		SLB_Gun gun = man.GetGun();
		gun.RememberStock();
		if (!man.IsFit() || man.IsReloading() || man.m_bThrowPlan || man.GetKnowledge().IsShotAt(3) || (man.GetMain() && man.GetMain().m_bVisible) || !m_Squad.FindBuildingAt(man.GetPosition()))
			return;

		if (gun.CountFull() < STOCK_KEEP && time > gun.m_fNextStock_ms)
		{
			gun.m_fNextStock_ms = time + STOCK_MS;
			if (gun.Take(gun.m_sStockMagazine, true))
				m_Squad.Log(string.Format("AMMO: %1 takes a magazine from the stock of the house", man.GetName()));
		}

		if (man.HasGrenade())
			gun.m_fNextStockGrenade_ms = time + STOCK_GRENADE_MS;
		else if (time > gun.m_fNextStockGrenade_ms && gun.m_iStockGrenades < STOCK_GRENADES)
		{
			gun.m_fNextStockGrenade_ms = time + STOCK_GRENADE_MS;
			if (gun.Take(gun.m_sStockGrenade))
			{
				gun.m_iStockGrenades++;
				m_Squad.Log(string.Format("AMMO: %1 takes a grenade from the stock of the house", man.GetName()));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	bool IsBringing(notnull SLB_Brain man) { return man == m_Donor && m_Receiver; }
	SLB_Brain GetReceiver() { return m_Receiver; }

	//------------------------------------------------------------------------------------------------
	protected void Stop(float time)
	{
		m_Donor = null;
		m_Receiver = null;
		m_fNext_ms = time + INTERVAL_MS;
	}

	//------------------------------------------------------------------------------------------------
	void Update(float time)
	{
		if (m_Donor || m_Receiver)
		{
			if (!m_Donor || !m_Receiver || !m_Donor.IsFit() || !m_Receiver.IsFit() || m_Donor.GetTask() != SLB_ETaskType.NONE || time - m_fStart_ms > TIMEOUT_MS)
			{
				Stop(time);
				return;
			}

			if (vector.Distance(m_Donor.GetPosition(), m_Receiver.GetPosition()) > HAND_OVER)
				return;

			int spare = GetSpare(m_Donor, m_Receiver);
			int given = m_Donor.GetGun().Give(m_Receiver.GetGun(), Math.Min(GIVE_MAX, spare));
			m_Squad.Log(string.Format("AMMO: %1 gives %2 magazines to %3", m_Donor.GetName(), given, m_Receiver.GetName()));
			Stop(time);
			return;
		}

		array<SLB_Brain> men = m_Squad.GetSoldiers();
		if (time < m_fNext_ms || men.Count() < 2)
			return;

		m_fNext_ms = time + INTERVAL_MS;
		m_iNext = (m_iNext + 1) % men.Count();
		SLB_Brain needy = men[m_iNext];
		if (needy && m_Squad.m_bStock && m_Squad.IsStationary())
			TakeFromStock(needy, time);

		if (!needy || !needy.IsFit() || needy.GetGun().GetMagazines() > LOW)
			return;

		SLB_Brain best;
		float bestScore;
		foreach (SLB_Brain man : men)
		{
			if (!man || man == needy || !man.IsFit() || man.GetTask() != SLB_ETaskType.NONE || man.HasBound() || man.GetKnowledge().m_fSuppression > CALM || (man.GetMain() && man.GetMain().m_bVisible))
				continue;

			// A garrison man on another floor stays there
			float distance = vector.Distance(man.GetPosition(), needy.GetPosition());
			if (distance > REACH || (m_Squad.IsStationary() && Math.AbsFloat(man.GetPosition()[1] - needy.GetPosition()[1]) > 1.5))
				continue;

			int count = GetSpare(man, needy);
			if (count <= 0)
				continue;

			float score = 10 * Math.Min(count, GIVE_MAX) + REACH - distance;
			if (score <= bestScore)
				continue;

			best = man;
			bestScore = score;
		}

		if (!best)
			return;

		m_Donor = best;
		m_Receiver = needy;
		m_fStart_ms = time;
		needy.Call(ECommunicationType.REPORT_NO_AMMO);
		m_Squad.Log(string.Format("AMMO: %1 brings magazines to %2", best.GetName(), needy.GetName()));
	}

	//------------------------------------------------------------------------------------------------
	//! What he can give away without running out himself. An assistant carries belts he cannot fire.
	protected int GetSpare(notnull SLB_Brain donor, notnull SLB_Brain receiver)
	{
		array<IEntity> magazines = {};
		int count = donor.GetGun().FindMagazinesFor(receiver.GetGun(), magazines);
		if (donor.GetGun().UsesSameMagazines(receiver.GetGun()))
			count -= KEEP;

		return count;
	}
}

//! A mate has nothing left to fire
class SLB_BringAmmo : SLB_Decision
{
	override float GetHighest() { return 83; }

	override string GetName() { return "BRINGS AMMO"; }

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Squad squad = m_Brain.GetSquad();
		if (!squad || !squad.GetSupply().IsBringing(m_Brain) || (m_Brain.GetMain() && m_Brain.GetMain().m_bVisible) || m_Knowledge.IsShotAt(2))
			return 0;

		m_sReason = "for " + squad.GetSupply().GetReceiver().GetName();
		return 83;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("brings ammunition");
		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Brain receiver = m_Brain.GetSquad().GetSupply().GetReceiver();
		if (!receiver)
			return;

		m_Gun.Down();
		m_Body.m_eStance = ECharacterStance.STAND;
		if (!m_Body.m_bMove || vector.Distance(m_Body.m_vMove, receiver.GetPosition()) > 2)
			m_Body.MoveTo(receiver.GetPosition(), EMovementType.SPRINT);
	}
}
