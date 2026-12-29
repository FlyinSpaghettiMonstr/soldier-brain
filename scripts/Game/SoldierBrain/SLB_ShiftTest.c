[EntityEditorProps(category: "Soldier Brain", description: "Measures how small a step to the side a man can make with his weapon up.")]
class SLB_ShiftTestClass : GenericEntityClass
{
}

class SLB_ShiftTest : GenericEntity
{
	protected SCR_AIGroup m_Group;
	protected SCR_AIUtilityComponent m_Man;
	protected SCR_CharacterControllerComponent m_Controller;
	protected int m_iTry = -1;
	protected int m_iTicks;
	protected vector m_vFrom;
	protected vector m_vWay;
	protected float m_fWorst;
	protected float m_fStart_ms;
	protected float m_fStopped_ms;

	protected ref array<float> m_aSteps = {0.05, 0.1, 0.2, 0.3, 0.5};
	protected ref array<float> m_aPowers = {0.25, 0.5, 1};

	//------------------------------------------------------------------------------------------------
	void SLB_ShiftTest(IEntitySource src, IEntity parent)
	{
		SetEventMask(EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnInit(IEntity owner)
	{
		if (GetGame().InPlayMode() && Replication.IsServer())
			GetGame().GetCallqueue().CallLater(Spawn, 4000);
	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_ShiftTest()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(Spawn);
		GetGame().GetCallqueue().Remove(Begin);
		GetGame().GetCallqueue().Remove(Step);
	}

	//------------------------------------------------------------------------------------------------
	protected void Spawn()
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = SLB_Utils.SnapToGround(GetOrigin());
		m_Group = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(Resource.Load("{DDF3799FA1387848}Prefabs/Groups/BLUFOR/Group_US_RifleSquad.et"), GetWorld(), params));
		GetGame().GetCallqueue().CallLater(Begin, 9000);
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		array<AIAgent> agents = {};
		m_Group.GetAgents(agents);
		if (agents.IsEmpty())
		{
			Print("[SLB SHIFT] nobody there");
			return;
		}

		foreach (int i, AIAgent agent : agents)
		{
			if (i > 0)
				SCR_EntityHelper.DeleteEntityAndChildren(agent.GetControlledEntity());
		}

		m_Man = SCR_AIUtilityComponent.Cast(agents[0].FindComponent(SCR_AIUtilityComponent));
		agents[0].SetPermanentLOD(0);
		m_Man.SLB_TakeControl();
		m_Controller = SCR_CharacterControllerComponent.Cast(ChimeraCharacter.Cast(agents[0].GetControlledEntity()).GetCharacterController());
		m_Man.m_SLB_Body.AimAt(agents[0].GetControlledEntity().GetOrigin() + "0 1.4 15");
		GetGame().GetCallqueue().CallLater(Step, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Step()
	{
		IEntity self = m_Man.GetAIAgent().GetControlledEntity();
		if (!self)
			return;

		float time = SLB_Utils.GetTime();
		if (m_iTry >= 0)
		{
			m_iTicks++;
			vector aim = m_Controller.GetAimingComponent().GetAimingDirectionWorld();
			float off = Math.Acos(Math.Clamp(vector.Dot(aim, vector.Direction(self.GetOrigin() + "0 1.4 0", m_Man.m_SLB_Body.m_vAim).Normalized()), -1, 1)) * Math.RAD2DEG;
			m_fWorst = Math.Max(m_fWorst, off);
			if (m_fStopped_ms == 0 && !m_Man.m_SLB_Body.IsShifting())
				m_fStopped_ms = time;
		}

		if (time - m_fStart_ms < 2200)
			return;

		int count = m_aSteps.Count() * m_aPowers.Count();
		if (m_iTry >= 0)
		{
			vector done = self.GetOrigin() - m_vFrom;
			Print(string.Format("[SLB SHIFT] %1 power %2 wanted %3 m, got %4 m, %5 m off the line, in %6 s, weapon up %7, aim at most %8 deg off", GetHow(m_iTry), m_aPowers[(m_iTry / m_aSteps.Count()) % m_aPowers.Count()], m_aSteps[m_iTry % m_aSteps.Count()], vector.Dot(done, m_vWay), vector.Dot(done, SLB_Utils.RightOf(m_vWay)), (m_fStopped_ms - m_fStart_ms) * 0.001, m_Controller.IsWeaponRaised(), m_fWorst));
		}

		m_iTry++;
		m_fStart_ms = time;
		m_fStopped_ms = 0;
		m_fWorst = 0;
		if (m_iTry >= 3 * count)
		{
			Print("[SLB SHIFT] all done");
			GetGame().GetCallqueue().Remove(Step);
			return;
		}

		SLB_Body body = m_Man.m_SLB_Body;
		int round = m_iTry / count;
		body.m_eStance = ECharacterStance.STAND;
		body.m_fLean = 0;
		if (round == 1)
			body.m_eStance = ECharacterStance.CROUCH;
		else if (round == 2)
			body.m_fLean = 1;

		// Right and left in turns, so that he stays about where he is
		m_vWay = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(self.GetOrigin(), body.m_vAim));
		if (m_iTry % 2 == 1)
			m_vWay = m_vWay * -1;

		// The first one of a round waits for the new stance
		m_vFrom = self.GetOrigin();
		int power = m_iTry / m_aSteps.Count();
		SLB_Body.s_fShiftPower = m_aPowers[power % m_aPowers.Count()];
		body.Shift(m_vFrom + m_vWay * m_aSteps[m_iTry % m_aSteps.Count()]);
	}

	//------------------------------------------------------------------------------------------------
	protected string GetHow(int number)
	{
		int round = number / (m_aSteps.Count() * m_aPowers.Count());
		if (round == 1)
			return "crouched";

		if (round == 2)
			return "leaning";

		return "upright";
	}
}
