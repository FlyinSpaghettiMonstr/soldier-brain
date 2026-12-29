[EntityEditorProps(category: "Soldier Brain", description: "Can a soldier walk, aim, shoot and notice enemies without the base game's decisions?")]
class SLB_ProofTestClass : GenericEntityClass
{
}

class SLB_ProofTest : GenericEntity
{
	protected SCR_AIGroup m_Group;
	protected SCR_AIGroup m_Enemy;
	protected SCR_AIUtilityComponent m_Utility;
	protected ChimeraCharacter m_Soldier;
	protected ChimeraCharacter m_EnemySoldier;
	protected vector m_vStart;
	protected int m_iSecond;
	protected int m_iBaseDecisions;

	//------------------------------------------------------------------------------------------------
	void SLB_ProofTest(IEntitySource src, IEntity parent)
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
	void ~SLB_ProofTest()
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
		// An open place where the two can see each other
		vector enemy;
		for (int i = 0; i < 500; i++)
		{
			m_vStart = SLB_Utils.SnapToGround(GetOrigin() + Vector(Math.RandomFloat(-80, 80), 0, Math.RandomFloat(-80, 80)));
			enemy = SLB_Utils.SnapToGround(m_vStart + "0 0 45");
			vector side = SLB_Utils.SnapToGround(m_vStart + "20 0 0");
			if (Math.AbsFloat(m_vStart[1] - enemy[1]) < 2 && SLB_Utils.IsLineClear(m_vStart + "0 0.5 0", enemy + "0 0.5 0") && SLB_Utils.IsLineClear(m_vStart + "0 0.5 0", side + "0 0.5 0"))
				break;
		}

		m_Group = SpawnGroup("{DDF3799FA1387848}Prefabs/Groups/BLUFOR/Group_US_RifleSquad.et", m_vStart, enemy);
		m_Enemy = SpawnGroup("{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et", enemy, enemy + "0 0 50");
		GetGame().GetCallqueue().CallLater(Begin, 4000);
	}

	//------------------------------------------------------------------------------------------------
	protected ChimeraCharacter KeepOne(SCR_AIGroup group, out AIAgent kept)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		ChimeraCharacter character;
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter found = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!character)
			{
				character = found;
				kept = agent;
				continue;
			}

			SCR_EntityHelper.DeleteEntityAndChildren(found);
		}

		if (character)
			SCR_DamageManagerComponent.GetDamageManager(character).EnableDamageHandling(false);

		return character;
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		AIAgent agent, enemyAgent;
		m_Soldier = KeepOne(m_Group, agent);
		m_EnemySoldier = KeepOne(m_Enemy, enemyAgent);
		if (!m_Soldier || !m_EnemySoldier)
		{
			Print("[SLB PROOF] nobody was spawned", LogLevel.WARNING);
			return;
		}

		agent.SetPermanentLOD(0);
		enemyAgent.DeactivateAI();
		m_Utility = SCR_AIUtilityComponent.Cast(agent.FindComponent(SCR_AIUtilityComponent));
		if (!m_Utility.SLB_TakeControl())
			return;

		m_iBaseDecisions = m_Utility.m_iSLB_BaseGameDecisions;
		m_vStart = m_Soldier.GetOrigin();
		GetGame().GetCallqueue().CallLater(Step, 1000, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void Step()
	{
		SLB_Body body = m_Utility.m_SLB_Body;
		m_iSecond++;
		string phase;

		// 1-8 stand still with an enemy in the open: he must not do anything by himself
		if (m_iSecond <= 8)
		{
			phase = "nothing ordered";
		}
		// 9-20 run to the right while aiming and firing to the front
		else if (m_iSecond <= 20)
		{
			phase = "run right, aim and fire at a point in front";
			body.MoveTo(SLB_Utils.SnapToGround(m_vStart + "20 0 0"), EMovementType.RUN);
			body.AimAt(m_vStart + "10 1.2 25");
			body.m_bFire = m_iSecond % 3 == 0;
		}
		// 21-34 a new goal half way, weapon down, walking the other way
		else if (m_iSecond <= 34)
		{
			phase = "weapon down, sprint back, new goal after 5 s";
			body.m_bFire = false;
			body.m_bAim = false;
			vector goal = "8 0 0";
			if (m_iSecond > 26)
				goal = "14 0 -10";

			body.MoveTo(SLB_Utils.SnapToGround(m_vStart + goal), EMovementType.SPRINT);
		}
		// 35-44 crouch, sprint back is not possible, aim at the enemy
		else if (m_iSecond <= 44)
		{
			phase = "stop, kneel, aim at the enemy";
			body.Stop();
			body.m_eStance = ECharacterStance.CROUCH;
			body.AimAt(m_EnemySoldier.GetOrigin() + "0 1.2 0");
		}
		else
		{
			Print("[SLB PROOF] finished");
			GetGame().GetCallqueue().Remove(Step);
			return;
		}

		SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(m_Soldier.GetCharacterController());
		float angle = -1;
		vector muzzle[4];
		if (body.m_bAim && controller.GetWeaponManagerComponent().GetCurrentMuzzleTransform(muzzle))
			angle = Math.Acos(Math.Clamp(vector.Dot(muzzle[2], (body.m_vAim - muzzle[3]).Normalized()), -1, 1)) * Math.RAD2DEG;

		int ammo = -1;
		BaseWeaponComponent weapon = controller.GetWeaponManagerComponent().GetCurrentWeapon();
		if (weapon && weapon.GetCurrentMagazine())
			ammo = weapon.GetCurrentMagazine().GetAmmoCount();

		array<BaseTarget> targets = {};
		m_Utility.m_PerceptionComponent.GetTargetsList(targets, ETargetCategory.ENEMY);
		array<BaseTarget> detected = {};
		m_Utility.m_PerceptionComponent.GetTargetsList(detected, ETargetCategory.DETECTED);
		string seen = string.Format("no enemy known, %1 detected, view clear %2", detected.Count(), SLB_Utils.IsLineClear(m_Soldier.GetOrigin() + "0 1.5 0", m_EnemySoldier.GetOrigin() + "0 1.2 0", m_Soldier));
		if (!targets.IsEmpty())
			seen = string.Format("%1 enemy known, seen %2 s ago", targets.Count(), targets[0].GetTimeSinceSeen());

		Print(string.Format("[SLB PROOF] %1 %2 | pos %3 | speed %4 | to goal %5 | off aim %6 deg | ammo %7 | %8", m_iSecond, phase, m_Soldier.GetOrigin() - m_vStart, controller.GetVelocity().Length(), vector.DistanceXZ(m_Soldier.GetOrigin(), body.m_vMove), angle, ammo, seen)
			+ string.Format(" | stance %1 up %2 | tree ticks %3 | base game decisions %4 | does %5", controller.GetStance(), controller.IsWeaponRaised(), body.m_iTicks, m_Utility.m_iSLB_BaseGameDecisions - m_iBaseDecisions, m_Utility.GetExecutedAction()));
	}
}
