[EntityEditorProps(category: "Soldier Brain", description: "One man with the new brain against one or more base game soldiers.")]
class SLB_ManTestClass : GenericEntityClass
{
}

class SLB_ManTest : GenericEntity
{
	[Attribute("1", UIWidgets.EditBox, "Another number gives another place")]
	protected int m_iSeed;

	[Attribute("40", UIWidgets.EditBox, "[m]")]
	protected float m_fDistance;

	[Attribute("1", UIWidgets.EditBox)]
	protected int m_iEnemies;

	[Attribute("1", UIWidgets.CheckBox, "Nobody gets hurt")]
	protected bool m_bInvincible;

	[Attribute("1", UIWidgets.CheckBox, "Off: he keeps the AI of the base game, to compare")]
	protected bool m_bBrain;

	[Attribute("0", UIWidgets.CheckBox)]
	protected bool m_bCamera;

	[Attribute("150", UIWidgets.EditBox, "[m]")]
	protected float m_fRadius;

	protected SCR_AIGroup m_Group;
	protected SCR_AIGroup m_Enemy;
	protected SCR_AIUtilityComponent m_Utility;
	protected ref array<ChimeraCharacter> m_aEnemies = {};
	protected vector m_vStart;
	protected vector m_vEnemy;
	protected int m_iSecond;
	protected int m_iSeen;

	//------------------------------------------------------------------------------------------------
	void SLB_ManTest(IEntitySource src, IEntity parent)
	{
		SetEventMask(EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnInit(IEntity owner)
	{
		if (GetGame().InPlayMode() && Replication.IsServer())
			GetGame().GetCallqueue().CallLater(StartTest, 6000);
	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_ManTest()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(StartTest);
		GetGame().GetCallqueue().Remove(Begin);
		GetGame().GetCallqueue().Remove(Step);
	}

	//------------------------------------------------------------------------------------------------
	protected SCR_AIGroup SpawnGroup(ResourceName prefab, vector position, vector lookAt)
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.DirectionAndUpMatrix(SLB_Utils.DirectionXZ(position, lookAt), vector.Up, params.Transform);
		params.Transform[3] = position;
		return SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(Resource.Load(prefab), GetWorld(), params));
	}

	//------------------------------------------------------------------------------------------------
	protected void StartTest()
	{
		RandomGenerator random = new RandomGenerator();
		random.SetSeed(m_iSeed);
		bool found;
		for (int i = 0; i < 1000; i++)
		{
			m_vStart = SLB_Utils.SnapToGround(GetOrigin() + Vector(random.RandFloatXY(-m_fRadius, m_fRadius), 0, random.RandFloatXY(-m_fRadius, m_fRadius)));
			m_vEnemy = SLB_Utils.SnapToGround(m_vStart + SLB_Utils.RotateY(vector.Forward, random.RandFloatXY(0, 360)) * m_fDistance);
			if (m_vStart[1] < 3 || m_vEnemy[1] < 3 || Math.AbsFloat(m_vStart[1] - m_vEnemy[1]) > 3 || SLB_Utils.IsIndoors(m_vStart) || SLB_Utils.IsIndoors(m_vEnemy))
				continue;

			if (SLB_Utils.IsLineClear(m_vStart + "0 1.5 0", m_vEnemy + "0 1.5 0"))
			{
				found = true;
				break;
			}
		}

		if (!found)
		{
			Print("[SLB MAN] no place for " + GetName());
			return;
		}

		m_Group = SpawnGroup("{DDF3799FA1387848}Prefabs/Groups/BLUFOR/Group_US_RifleSquad.et", m_vStart, m_vEnemy);
		m_Enemy = SpawnGroup("{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et", m_vEnemy, m_vStart);
		GetGame().GetCallqueue().CallLater(Begin, 9000);
	}

	//------------------------------------------------------------------------------------------------
	protected void Keep(SCR_AIGroup group, int count, notnull array<AIAgent> kept)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity entity = agent.GetControlledEntity();
			if (kept.Count() >= count)
			{
				SCR_EntityHelper.DeleteEntityAndChildren(entity);
				continue;
			}

			agent.SetPermanentLOD(0);
			kept.Insert(agent);
			if (m_bInvincible)
				SCR_DamageManagerComponent.GetDamageManager(entity).EnableDamageHandling(false);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! With many fights at once some men appear later than planned and would help
	protected void RemoveLate(SCR_AIGroup group)
	{
		if (!group)
			return;

		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			IEntity entity = agent.GetControlledEntity();
			if (!entity || entity == m_Utility.m_OwnerEntity || m_aEnemies.Contains(ChimeraCharacter.Cast(entity)))
				continue;

			Print(string.Format("[SLB MAN] %1 removes a man who came late", GetName()));
			SCR_EntityHelper.DeleteEntityAndChildren(entity);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		array<AIAgent> men = {};
		array<AIAgent> enemies = {};
		Keep(m_Group, 1, men);
		Keep(m_Enemy, m_iEnemies, enemies);
		if (men.IsEmpty() || enemies.IsEmpty())
		{
			Print("[SLB MAN] nobody was spawned", LogLevel.WARNING);
			return;
		}

		foreach (AIAgent enemy : enemies)
			m_aEnemies.Insert(ChimeraCharacter.Cast(enemy.GetControlledEntity()));

		m_Utility = SCR_AIUtilityComponent.Cast(men[0].FindComponent(SCR_AIUtilityComponent));
		if (!m_Utility)
			return;

		if (m_bBrain && m_Utility.SLB_GiveBrain())
			m_Utility.m_SLB_Brain.m_bDebug = true;

		GetGame().GetCallqueue().CallLater(Step, 1000, true);
		if (m_bCamera)
			MoveCamera();
	}

	//------------------------------------------------------------------------------------------------
	protected void MoveCamera()
	{
		SCR_CameraEditorComponent editor = SCR_CameraEditorComponent.Cast(SCR_CameraEditorComponent.GetInstance(SCR_CameraEditorComponent));
		if (!editor || !editor.GetCamera())
			return;

		vector transform[4];
		vector forward = SLB_Utils.DirectionXZ(m_vStart, m_vEnemy);
		vector position = m_vStart - forward * 12 + SLB_Utils.RightOf(forward) * 6 + "0 11 0";
		Math3D.DirectionAndUpMatrix(vector.Direction(position, m_vStart + forward * 3 + "0 1 0").Normalized(), vector.Up, transform);
		transform[3] = position;
		editor.GetCamera().SetWorldTransform(transform);
	}

	//------------------------------------------------------------------------------------------------
	protected void Step()
	{
		if (!m_Utility || !m_Utility.m_OwnerEntity || !SLB_Utils.IsAlive(m_Utility.m_OwnerEntity))
		{
			Print(string.Format("[SLB MAN] %1 is down after %2 s", GetName(), m_iSecond));
			GetGame().GetCallqueue().Remove(Step);
			return;
		}

		RemoveLate(m_Group);
		RemoveLate(m_Enemy);
		m_iSecond++;
		IEntity self = m_Utility.m_OwnerEntity;
		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(ChimeraCharacter.Cast(self).GetCharacterController());
		vector me = self.GetOrigin();
		float height = SLB_Utils.GetEyeHeight(controller.GetStance());
		int seen;
		int alive;
		float nearest = float.MAX;
		foreach (ChimeraCharacter enemy : m_aEnemies)
		{
			if (!enemy || !SLB_Utils.IsAlive(enemy))
				continue;

			alive++;
			nearest = Math.Min(nearest, vector.Distance(enemy.GetOrigin(), me));
			vector eye = enemy.GetOrigin() + Vector(0, SLB_Utils.GetEyeHeight(enemy.GetCharacterController().GetStance()), 0);
			if (SLB_Utils.IsLineClear(eye, me + Vector(0, 0.6 * height, 0), self))
				seen = 1;
		}

		if (alive == 0)
		{
			Print(string.Format("[SLB MAN] %1 won after %2 s, body seen %3 pct", GetName(), m_iSecond, Math.Round(100 * m_iSeen / (float)m_iSecond)));
			GetGame().GetCallqueue().Remove(Step);
			return;
		}

		m_iSeen += seen;
		SLB_Brain brain = m_Utility.m_SLB_Brain;
		if (!brain)
			return;

		SLB_Body body = brain.GetBody();
		string contact = "knows nobody";
		if (brain.GetMain())
			contact = string.Format("visible %1 can hurt %2 age %3", brain.GetMain().m_bVisible, brain.GetMain().m_bCanHurt, Math.Round(brain.GetMain().GetAge()));

		Print(string.Format("[SLB MAN] %1 %2 | %3 | body seen %4 (%5 pct) | enemies %6 at %7 m | %8", GetName(), m_iSecond, brain.GetReport(), seen, Math.Round(100 * m_iSeen / (float)m_iSecond), alive, Math.Round(nearest), contact)
			+ string.Format(" | up %1 wait '%2' ticks %3", controller.IsWeaponRaised(), brain.GetGun().m_sWait, body.m_iTicks)
			+ string.Format(" | ammo %1 mags %2 stance %3 lean %4 speed %5 pose %6 supp %7", brain.GetGun().GetAmmo(), brain.GetGun().GetMagazines(), controller.GetStance(), controller.GetWantedLeaning(), controller.GetVelocity().Length(), body.m_ePose, brain.GetKnowledge().m_fSuppression));
	}
}
