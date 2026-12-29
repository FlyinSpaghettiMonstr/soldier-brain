[EntityEditorProps(category: "Soldier Brain", description: "Some men with the new brain against base game soldiers.")]
class SLB_FightTestClass : GenericEntityClass
{
}

class SLB_FightTest : GenericEntity
{
	[Attribute("1", UIWidgets.EditBox, "Another number gives another place")]
	protected int m_iSeed;

	[Attribute("40", UIWidgets.EditBox, "[m]")]
	protected float m_fDistance;

	[Attribute("2", UIWidgets.EditBox)]
	protected int m_iMen;

	[Attribute("2", UIWidgets.EditBox)]
	protected int m_iEnemies;

	[Attribute("1", UIWidgets.CheckBox, "Nobody gets hurt")]
	protected bool m_bInvincible;

	[Attribute("1", UIWidgets.CheckBox, "Off: he keeps the AI of the base game, to compare")]
	protected bool m_bBrain;

	[Attribute("0", UIWidgets.CheckBox)]
	protected bool m_bCamera;

	[Attribute("150", UIWidgets.EditBox, "[m]")]
	protected float m_fRadius;

	[Attribute("0 0 0", UIWidgets.EditBox, "The enemies garrison the house at this place and the others have to breach it")]
	protected vector m_vHouse;

	[Attribute("0 0 0", UIWidgets.EditBox, "Where the attackers start when there is a house")]
	protected vector m_vAttackFrom;

	[Attribute("0", UIWidgets.CheckBox, "The attackers hold the ground floor already and only have to get up the stairs")]
	protected bool m_bStairs;

	[Attribute("0", UIWidgets.CheckBox, "Both sides start on the ground floor, in different rooms")]
	protected bool m_bSameFloor;

	[Attribute("1", UIWidgets.EditBox, "The same fight again and again")]
	protected int m_iRounds;

	[Attribute("90", UIWidgets.EditBox, "[s] Only with more than one round")]
	protected int m_iRoundTime;

	[Attribute("", UIWidgets.EditBox, "Only watches two groups of the world, which have the component and their waypoints themselves")]
	protected string m_sPatrol;

	[Attribute("", UIWidgets.EditBox)]
	protected string m_sGarrison;

	//------------------------------------------------------------------------------------------------
	//! Nobody is told anything here
	protected void WatchPatrol()
	{
		array<AIAgent> men = {};
		array<AIAgent> enemies = {};
		Keep(m_Group, 100, men);
		Keep(m_Enemy, 100, enemies);
		m_iMen = men.Count();
		m_iEnemies = enemies.Count();
		foreach (AIAgent enemy : enemies)
			m_aEnemies.Insert(ChimeraCharacter.Cast(enemy.GetControlledEntity()));

		foreach (AIAgent man : men)
		{
			m_aMen.Insert(SCR_AIUtilityComponent.Cast(man.FindComponent(SCR_AIUtilityComponent)));
			m_aCharacters.Insert(ChimeraCharacter.Cast(man.GetControlledEntity()));
		}

		m_vStart = m_Group.GetOrigin();
		m_vEnemy = m_vHouse;
		FindHouse();
		BeginMeasure();
		Print(string.Format("[SLB FIGHT] patrol of %1, garrison of %2, waypoint %3", m_iMen, m_iEnemies, m_Group.GetCurrentWaypoint()));
		GetGame().GetCallqueue().CallLater(Step, 1000, true);
		if (m_bCamera)
			MoveCamera();
	}

	protected int m_iTraces;
	protected int m_iRound;
	protected vector m_vBrief;
	protected int m_iSumMen;
	protected int m_iSumEnemies;
	protected int m_iSumUp;

	protected SCR_AIGroup m_Group;
	protected SCR_AIGroup m_Enemy;
	protected ref array<SCR_AIUtilityComponent> m_aMen = {};
	protected ref array<ChimeraCharacter> m_aCharacters = {};
	protected ref array<ChimeraCharacter> m_aEnemies = {};
	protected vector m_vStart;
	protected vector m_vEnemy;
	protected int m_iSecond;
	protected int m_iSeen;

	//------------------------------------------------------------------------------------------------
	void SLB_FightTest(IEntitySource src, IEntity parent)
	{
		SetEventMask(EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnInit(IEntity owner)
	{
		SLB_WalkMap.Reset();
		if (GetGame().InPlayMode() && Replication.IsServer())
			GetGame().GetCallqueue().CallLater(StartTest, 6000);
	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_FightTest()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(StartTest);
		GetGame().GetCallqueue().Remove(WatchPatrol);
		GetGame().GetCallqueue().Remove(Begin);
		GetGame().GetCallqueue().Remove(PlaceForStairs);
		GetGame().GetCallqueue().Remove(Brief);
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

	protected IEntity m_FoundHouse;

	//------------------------------------------------------------------------------------------------
	//! The point only has to be near the house
	protected void FindHouse()
	{
		m_FoundHouse = null;
		GetWorld().QueryEntitiesBySphere(m_vHouse, 25, OnHouse, null, EQueryEntitiesFlags.ALL);
		if (!m_FoundHouse)
		{
			Print(string.Format("[SLB FIGHT] no building near %1", m_vHouse));
			return;
		}

		vector min, max;
		m_FoundHouse.GetWorldBounds(min, max);
		if (!(m_vHouse[0] > min[0] && m_vHouse[0] < max[0] && m_vHouse[2] > min[2] && m_vHouse[2] < max[2]))
			m_vHouse = (min + max) * 0.5;

		if (m_vHouse[1] < min[1] - 1 || m_vHouse[1] > max[1])
			m_vHouse[1] = min[1] + 1;

		Print(string.Format("[SLB FIGHT] the house is %1 at %2, bounds %3 to %4", m_FoundHouse.GetPrefabData().GetPrefabName(), m_vHouse, min, max));
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnHouse(IEntity entity)
	{
		if (!BaseBuilding.Cast(entity))
			return true;

		vector min, max;
		entity.GetWorldBounds(min, max);
		if ((max[0] - min[0]) * (max[2] - min[2]) < 25 || max[1] - min[1] < 2.2)
			return true;

		if (!m_FoundHouse || vector.DistanceXZ((min + max) * 0.5, m_vHouse) < vector.DistanceXZ(GetHouseCenter(), m_vHouse))
			m_FoundHouse = entity;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetHouseCenter()
	{
		vector min, max;
		m_FoundHouse.GetWorldBounds(min, max);
		return (min + max) * 0.5;
	}

	//------------------------------------------------------------------------------------------------
	//! The game puts groups on the bare terrain, and here a paved yard lies two metres above it
	protected void LiftOut(notnull SCR_AIGroup group)
	{
		array<AIAgent> agents = {};
		group.GetAgents(agents);
		foreach (AIAgent agent : agents)
		{
			ChimeraCharacter man = ChimeraCharacter.Cast(agent.GetControlledEntity());
			if (!man)
				continue;

			vector place = SLB_Utils.SnapToGround(man.GetOrigin() + "0 4 0");
			vector transform[4];
			man.GetWorldTransform(transform);
			if (place[1] < transform[3][1] + 0.3)
				continue;

			Print(string.Format("[SLB FIGHT] lifts a man from %1 to %2", transform[3], place));
			transform[3] = place;
			man.Teleport(transform);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StartTest()
	{
		if (m_sPatrol != "")
		{
			m_Group = SCR_AIGroup.Cast(GetWorld().FindEntityByName(m_sPatrol));
			m_Enemy = SCR_AIGroup.Cast(GetWorld().FindEntityByName(m_sGarrison));
			if (!m_Group || !m_Enemy)
			{
				Print("[SLB FIGHT] the groups are missing", LogLevel.WARNING);
				return;
			}

			LiftOut(m_Group);
			GetGame().GetCallqueue().CallLater(WatchPatrol, 6000);
			return;
		}

		if (m_vHouse != vector.Zero)
		{
			FindHouse();
			m_vStart = SLB_Utils.SnapToGround(m_vAttackFrom);
			m_vEnemy = m_vHouse;
			SpawnBoth(m_vHouse + SLB_Utils.DirectionXZ(m_vAttackFrom, m_vHouse) * 14);
			return;
		}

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
			Print("[SLB FIGHT] no place for " + GetName());
			return;
		}

		SpawnBoth(m_vEnemy);
	}

	//------------------------------------------------------------------------------------------------
	protected void SpawnBoth(vector enemyPlace)
	{
		m_Group = SpawnGroup("{DDF3799FA1387848}Prefabs/Groups/BLUFOR/Group_US_RifleSquad.et", m_vStart, m_vEnemy);
		m_Enemy = SpawnGroup("{30ED11AA4F0D41E5}Prefabs/Groups/OPFOR/Group_USSR_FireGroup.et", SLB_Utils.SnapToGround(enemyPlace), m_vStart);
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
			if (!entity || m_aCharacters.Contains(ChimeraCharacter.Cast(entity)) || m_aEnemies.Contains(ChimeraCharacter.Cast(entity)))
				continue;

			Print(string.Format("[SLB FIGHT] %1 removes a man who came late", GetName()));
			SCR_EntityHelper.DeleteEntityAndChildren(entity);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool m_bEntered;

	//------------------------------------------------------------------------------------------------
	protected void LogEnemy(notnull ChimeraCharacter enemy)
	{
		AIControlComponent control = AIControlComponent.Cast(enemy.FindComponent(AIControlComponent));
		if (!control || !control.GetControlAIAgent())
			return;

		SCR_AIUtilityComponent utility = SCR_AIUtilityComponent.Cast(control.GetControlAIAgent().FindComponent(SCR_AIUtilityComponent));
		if (!utility || !utility.m_SLB_Brain)
			return;

		SLB_Brain brain = utility.m_SLB_Brain;
		brain.m_sName = "DEFENDER " + m_aEnemies.Find(enemy) + " ";
		string contact = "knows nobody";
		if (brain.GetMain())
			contact = string.Format("visible %1 age %2, %3 m", brain.GetMain().m_bVisible, Math.Round(brain.GetMain().GetAge()), Math.Round(vector.Distance(brain.GetMain().m_vPosition, enemy.GetOrigin())));

		Print(string.Format("[SLB FIGHT] DEFENDER %1 %2 | %3 | %4 | wait '%5' ammo %6 at %7", m_aEnemies.Find(enemy), m_iSecond, brain.GetReport(), contact, brain.GetGun().m_sWait, brain.GetGun().GetAmmo(), enemy.GetOrigin()));
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		array<AIAgent> men = {};
		array<AIAgent> enemies = {};
		Keep(m_Group, m_iMen, men);
		Keep(m_Enemy, m_iEnemies, enemies);
		if (men.IsEmpty() || enemies.IsEmpty())
		{
			Print("[SLB FIGHT] nobody was spawned", LogLevel.WARNING);
			return;
		}

		foreach (AIAgent enemy : enemies)
			m_aEnemies.Insert(ChimeraCharacter.Cast(enemy.GetControlledEntity()));

		foreach (AIAgent man : men)
		{
			SCR_AIUtilityComponent utility = SCR_AIUtilityComponent.Cast(man.FindComponent(SCR_AIUtilityComponent));
			m_aMen.Insert(utility);
			m_aCharacters.Insert(ChimeraCharacter.Cast(man.GetControlledEntity()));
			if (m_bBrain && utility.SLB_GiveBrain())
				utility.m_SLB_Brain.m_bDebug = SLB_Debug.s_bOn;
		}

		if (m_vHouse != vector.Zero)
			BeginHouse(enemies);

		GetGame().GetCallqueue().CallLater(Step, 1000, true);
		if (m_bCamera && m_iRound == 0)
			MoveCamera();
	}

	//------------------------------------------------------------------------------------------------
	protected void BeginHouse(notnull array<AIAgent> enemies)
	{
		SLB_Squad garrison = m_Enemy.SLB_GetSquad();
		garrison.m_bDebug = SLB_Debug.s_bOn;
		garrison.SetGarrison(m_vHouse, true);
		m_Group.SLB_GetSquad().m_bDebug = SLB_Debug.s_bOn;
		foreach (AIAgent enemy : enemies)
			SCR_AIUtilityComponent.Cast(enemy.FindComponent(SCR_AIUtilityComponent)).SLB_GiveBrain();

		// They were told in the briefing which house is held, not where in it
		if (m_bStairs)
			GetGame().GetCallqueue().CallLater(PlaceForStairs, 8000);
		else
			GetGame().GetCallqueue().CallLater(Brief, 8000);

		if (SLB_Debug.s_bOn)
			GetGame().GetCallqueue().CallLater(LogNavmesh, 14000);
	}

	//------------------------------------------------------------------------------------------------
	//! Some meters apart, on one floor
	protected void PlaceOn(notnull array<SLB_Brain> soldiers, notnull SLB_PostSet building, float low, float high, bool hold)
	{
		array<vector> used = {};
		array<vector> places = {};
		foreach (vector place : building.m_aPlaces)
		{
			if (place[1] > low && place[1] < high)
				places.Insert(place);
		}

		for (int i = places.Count() - 1; i > 0; i--)
			places.SwapItems(i, Math.Min(Math.RandomInt(0, i + 1), i));

		foreach (SLB_Brain soldier : soldiers)
		{
			for (float spacing = 2.5; spacing > 0; spacing -= 0.8)
			{
				bool found;
				foreach (vector place : places)
				{
					bool free = true;
					foreach (vector other : used)
					{
						if (vector.Distance(place, other) < spacing)
							free = false;
					}

					if (!free)
						continue;

					used.Insert(place);
					soldier.StartAt(place, SLB_Utils.DirectionXZ(place, m_vHouse));
					if (hold)
						soldier.Hold(place, m_vHouse + "0 1.2 0");

					found = true;
					break;
				}

				if (found)
					break;
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The men stand just behind the front door, the enemies as far away as the floor allows
	protected void PlaceApart(notnull SLB_PostSet building)
	{
		vector entry = m_vHouse + SLB_Utils.DirectionXZ(m_vHouse, m_vAttackFrom) * 5.5;

		array<SLB_Brain> men = m_Group.SLB_GetSquad().GetSoldiers();
		foreach (int i, SLB_Brain man : men)
		{
			vector spot = entry;
			if (i > 0 && !man.FindOnNavmesh(entry + "1 0 0", 0.6, spot))
				spot = entry;

			man.StartAt(spot, SLB_Utils.DirectionXZ(spot, m_vHouse));
		}

		array<vector> used = {};
		foreach (SLB_Brain enemy : m_Enemy.SLB_GetSquad().GetSoldiers())
		{
			vector far = m_vHouse;
			array<vector> rooms = {};
			foreach (vector room : building.m_aPlaces)
			{
				if (Math.AbsFloat(room[1] - m_vHouse[1]) > 0.8 || used.Contains(room) || vector.Distance(room, entry) < 6 || SLB_Utils.IsLineClear(room + "0 1.4 0", entry + "0 1.4 0"))
					continue;

				rooms.Insert(room);
			}

			// Another room in every round
			if (!rooms.IsEmpty())
				far = rooms[(m_iRound * 3) - rooms.Count() * ((m_iRound * 3) / rooms.Count())];

			used.Insert(far);
			enemy.StartAt(far, SLB_Utils.DirectionXZ(far, entry));
			m_vBrief = far;
		}

		Print(string.Format("[SLB FIGHT] men start at %1, an enemy at %2", entry, m_vBrief));
	}

	//------------------------------------------------------------------------------------------------
	protected void PlaceForStairs()
	{
		if (!m_Enemy || !m_Group)
			return;

		SLB_PostSet building = m_Enemy.SLB_GetSquad().FindBuildingAt(m_vHouse);
		if (!building)
		{
			Print("[SLB FIGHT] the house is not ready", LogLevel.WARNING);
			return;
		}

		if (m_bSameFloor)
		{
			PlaceApart(building);
			m_iSecond = 0;
			Brief();
			return;
		}

		PlaceOn(m_Enemy.SLB_GetSquad().GetSoldiers(), building, m_vHouse[1] + 2.4, m_vHouse[1] + 5, false);
		PlaceOn(m_Group.SLB_GetSquad().GetSoldiers(), building, m_vHouse[1] - 1, m_vHouse[1] + 0.6, true);
		m_Group.SLB_GetSquad().BeginOnFloor(building, m_vHouse[1]);
		m_iSecond = 0;

		// They heard steps above them
		m_vBrief = m_vHouse + "0 3.2 0";
		Brief();
	}

	//------------------------------------------------------------------------------------------------
	protected void EndRound(int men, int enemies)
	{
		int up;
		foreach (ChimeraCharacter man : m_aCharacters)
		{
			if (man && SLB_Utils.IsAlive(man) && man.GetOrigin()[1] > m_vHouse[1] + 2.4)
				up++;
		}

		m_iRound++;
		m_iSumMen += men;
		m_iSumEnemies += enemies;
		m_iSumUp += up;
		Print(string.Format("[SLB FIGHT] %1 ROUND %2 after %3 s: men %4 of %5, enemies %6 of %7, upstairs %8", GetName(), m_iRound, m_iSecond, men, m_iMen, enemies, m_iEnemies, up)
			+ string.Format(" | all rounds: men %1, enemies %2, upstairs %3", m_iSumMen, m_iSumEnemies, m_iSumUp));
		GetGame().GetCallqueue().Remove(Step);
		GetGame().GetCallqueue().Remove(PlaceForStairs);
		GetGame().GetCallqueue().Remove(Brief);
		if (m_iRound >= m_iRounds)
			return;

		foreach (ChimeraCharacter man : m_aCharacters)
		{
			if (man)
				SCR_EntityHelper.DeleteEntityAndChildren(man);
		}

		foreach (ChimeraCharacter enemy : m_aEnemies)
		{
			if (enemy)
				SCR_EntityHelper.DeleteEntityAndChildren(enemy);
		}

		if (m_Group)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Group);

		if (m_Enemy)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Enemy);

		m_aMen.Clear();
		m_aCharacters.Clear();
		m_aEnemies.Clear();
		m_iSecond = 0;
		GetGame().GetCallqueue().CallLater(StartTest, 3000);
	}

	//------------------------------------------------------------------------------------------------
	protected void Brief()
	{
		foreach (SCR_AIUtilityComponent man : m_aMen)
		{
			if (!man || !man.m_SLB_Brain)
				continue;

			foreach (ChimeraCharacter enemy : m_aEnemies)
			{
				if (!enemy)
					continue;

				SLB_Contact contact = new SLB_Contact(enemy);
				contact.m_vPosition = m_vHouse;
				if (m_bStairs)
				{
					contact.m_vPosition = m_vBrief;
					contact.m_fRadius = 4;
				}

				contact.m_fLastSeen_ms = SLB_Utils.GetTime();
				contact.m_fLastInfo_ms = contact.m_fLastSeen_ms;
				man.m_SLB_Brain.GetKnowledge().OnTold(contact);
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Where the walking data of the game reaches, in and around the house: # inside, + outside, . nothing
	protected void LogNavmesh()
	{
		AIPathfindingComponent pathfinding = m_Group.SLB_GetSquad().FindPathfinding();
		if (!pathfinding || !m_FoundHouse)
			return;

		vector min, max;
		m_FoundHouse.GetWorldBounds(min, max);
		Print("[SLB NAV] house: " + SLB_Navmesh.Describe(pathfinding, m_vHouse) + ", attackers: " + SLB_Navmesh.Describe(pathfinding, m_vStart));
		for (float z = max[2] + 3; z > min[2] - 3; z -= 1)
		{
			string line;
			for (float x = min[0] - 3; x < max[0] + 3; x += 1)
			{
				vector ground = SLB_Utils.SnapToGround(Vector(x, 0, z)) + "0 0.4 0";
				vector found;
				if (!pathfinding.GetClosestPositionOnNavmesh(ground, "0.5 1 0.5", found))
					line += ".";
				else if (SLB_Utils.IsIndoors(found))
					line += "#";
				else
					line += "+";
			}

			Print("[SLB NAV] " + line);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void LogHouse()
	{
		string text;
		foreach (int i, ChimeraCharacter enemy : m_aEnemies)
		{
			if (enemy && SLB_Utils.IsAlive(enemy))
				text += string.Format(" enemy%1 inside %2 y %3", i, SLB_Utils.IsIndoors(enemy.GetOrigin()), enemy.GetOrigin()[1]);
		}

		foreach (int k, ChimeraCharacter man : m_aCharacters)
		{
			if (man && SLB_Utils.IsAlive(man))
				text += string.Format(" man%1 inside %2 y %3", k, SLB_Utils.IsIndoors(man.GetOrigin()), man.GetOrigin()[1]);
		}

		Print(string.Format("[SLB HOUSE] %1 |%2", m_iSecond, text));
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
		if (m_vHouse != vector.Zero)
			position = m_vHouse - forward * 24 + SLB_Utils.RightOf(forward) * 12 + "0 7 0";

		vector lookAt = m_vStart + forward * 3 + "0 1 0";
		if (m_vHouse != vector.Zero)
			lookAt = m_vHouse - forward * 8;

		Math3D.DirectionAndUpMatrix(vector.Direction(position, lookAt).Normalized(), vector.Up, transform);
		transform[3] = position;
		editor.GetCamera().SetWorldTransform(transform);
	}

	protected static const string PLACES = "$profile:SLB_places.txt";
	protected int m_iFrames;
	protected float m_fFrames_s;
	protected float m_fLongest_s;
	protected int m_iTracesWas;
	protected float m_fPhase_s;
	protected int m_iOnFrames;
	protected float m_fOn_s;
	protected int m_iOffFrames;
	protected float m_fOff_s;

	//------------------------------------------------------------------------------------------------
	//! The same for both kinds of AI: frames, shots and where the garrison stands
	protected void BeginMeasure()
	{
		SLB_Debug.s_bPaused = false;
		SetEventMask(EntityEvent.FRAME);
		if (!SLB_Debug.s_bBaseGame)
		{
			FileHandle write = FileIO.OpenFile(PLACES, FileMode.WRITE);
			if (!write)
				return;

			foreach (ChimeraCharacter enemy : m_aEnemies)
			{
				if (enemy)
					write.WriteLine(enemy.GetOrigin().ToString(false));
			}

			write.Close();
			return;
		}

		FileHandle read = FileIO.OpenFile(PLACES, FileMode.READ);
		string line;
		int next;
		while (read && next < m_aEnemies.Count() && read.ReadLine(line) > 0)
		{
			vector transform[4];
			m_aEnemies[next].GetWorldTransform(transform);
			transform[3] = line.ToVector();
			m_aEnemies[next].Teleport(transform);
			next++;
		}

		if (read)
			read.Close();

		// Its patrol stops in the yard. These have to go for the house, too.
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.MatrixIdentity4(params.Transform);
		params.Transform[3] = m_vHouse;
		AIWaypoint search = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(Resource.Load("{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et"), GetWorld(), params));
		if (search)
			m_Group.AddWaypoint(search);

		Print(string.Format("[SLB BASE] AI of the base game, %1 of the garrison placed, waypoint %2", next, search));
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnFrame(IEntity owner, float timeSlice)
	{
		m_iFrames++;
		m_fFrames_s += timeSlice;
		m_fLongest_s = Math.Max(m_fLongest_s, timeSlice);
		if (!SLB_Debug.s_bAlternate)
			return;

		// The first moment after a change does not count, neither do single long frames
		m_fPhase_s += timeSlice;
		if (m_fPhase_s > 0.25 && timeSlice < 0.08)
		{
			if (SLB_Debug.s_bPaused)
			{
				m_iOffFrames++;
				m_fOff_s += timeSlice;
			}
			else
			{
				m_iOnFrames++;
				m_fOn_s += timeSlice;
			}
		}

		if (m_fPhase_s > 1.5)
		{
			m_fPhase_s = 0;
			SLB_Debug.s_bPaused = !SLB_Debug.s_bPaused;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Microseconds for one of each
	protected void LogSpeed()
	{
		ChimeraCharacter man = m_aCharacters[0];
		vector eye = man.EyePosition();
		const int N = 3000;
		array<float> lengths = {1.5, 6, 25};
		foreach (float length : lengths)
		{
			int start = System.GetTickCount();
			for (int i = 0; i < N; i++)
				SLB_Utils.IsLineClear(eye, eye + SLB_Utils.RotateY(vector.Forward, i * 7) * length, man);

			Print(string.Format("[SLB SPEED] a look over %1 m: %2 us", length, System.GetTickCount(start) * 1000.0 / N));
		}

		int start = System.GetTickCount();
		for (int i = 0; i < N; i++)
			SLB_Utils.RotateY(vector.Forward, i * 7);

		Print(string.Format("[SLB SPEED] a turned direction: %1 us", System.GetTickCount(start) * 1000.0 / N));
		start = System.GetTickCount();
		for (int i = 0; i < N; i++)
			new TraceParam();

		Print(string.Format("[SLB SPEED] a new TraceParam: %1 us", System.GetTickCount(start) * 1000.0 / N));
		start = System.GetTickCount();
		for (int i = 0; i < N; i++)
			SLB_Utils.GetTime();

		Print(string.Format("[SLB SPEED] the clock: %1 us", System.GetTickCount(start) * 1000.0 / N));
		start = System.GetTickCount();
		for (int i = 0; i < N; i++)
			SLB_Utils.IsAlive(man);

		Print(string.Format("[SLB SPEED] is he alive: %1 us", System.GetTickCount(start) * 1000.0 / N));
		start = System.GetTickCount();
		for (int i = 0; i < N; i++)
			SLB_Perf.Stop("speed", SLB_Perf.Start());

		Print(string.Format("[SLB SPEED] measuring a part: %1 us", System.GetTickCount(start) * 1000.0 / N));
	}

	//------------------------------------------------------------------------------------------------
	protected void LogFrames()
	{
		if (m_iFrames == 0)
			return;

		vector camera[4];
		GetWorld().GetCurrentCamera(camera);
		int traces = SLB_Utils.GetTraceCount();
		Print(string.Format("[SLB FPS] %1 s: %2 fps, longest frame %3 ms, %4 traces/s, camera %5 looks %6", m_iSecond, Math.Round(m_iFrames / m_fFrames_s), Math.Round(m_fLongest_s * 1000), Math.Round((traces - m_iTracesWas) / m_fFrames_s), camera[3], camera[2]));
		if (m_iOnFrames > 0 && m_iOffFrames > 0 && m_iSecond % 20 > 14)
		{
			Print(string.Format("[SLB COST] up to %1 s: a frame takes %2 ms with the thinking, %3 ms without", m_iSecond, 1000 * m_fOn_s / m_iOnFrames, 1000 * m_fOff_s / m_iOffFrames));
			m_iOnFrames = 0;
			m_fOn_s = 0;
			m_iOffFrames = 0;
			m_fOff_s = 0;
		}

		m_iFrames = 0;
		m_fFrames_s = 0;
		m_fLongest_s = 0;
		m_iTracesWas = traces;
	}

	//------------------------------------------------------------------------------------------------
	protected void Step()
	{
		if ((m_iSecond + 1) % 5 == 0)
			LogFrames();

		RemoveLate(m_Group);
		RemoveLate(m_Enemy);
		m_iSecond++;
		SLB_Perf.s_bOn = SLB_Debug.s_bOn || SLB_Debug.s_bTimes;
		if (SLB_Debug.s_bTimes && m_iSecond == 6)
			LogSpeed();

		if (m_iSecond % 5 == 0)
		{
			int traces = SLB_Utils.GetTraceCount();
			Print(string.Format("[SLB PERF] %1 fps %2, %3 traces%4", m_iSecond, System.GetFPS(), traces - m_iTraces, SLB_Perf.Report()));
			m_iTraces = traces;
		}

		if (SLB_Debug.s_bOn && m_vHouse != vector.Zero && m_sPatrol == "")
			LogHouse();

		int alive;
		int enemies;
		foreach (ChimeraCharacter enemy : m_aEnemies)
		{
			if (!enemy || !SLB_Utils.IsAlive(enemy))
				continue;

			enemies++;
			if (SLB_Debug.s_bOn)
				LogEnemy(enemy);
		}

		foreach (int i, ChimeraCharacter man : m_aCharacters)
		{
			if (!man || !SLB_Utils.IsAlive(man))
				continue;

			alive++;
			if (!SLB_Debug.s_bOn)
				continue;

			int seen;
			float nearest = float.MAX;
			vector me = man.GetOrigin();
			float height = SLB_Utils.GetEyeHeight(man.GetCharacterController().GetStance());
			foreach (ChimeraCharacter enemy : m_aEnemies)
			{
				if (!enemy || !SLB_Utils.IsAlive(enemy))
					continue;

				nearest = Math.Min(nearest, vector.Distance(enemy.GetOrigin(), me));
				if (SLB_Utils.IsLineClear(enemy.GetOrigin() + Vector(0, SLB_Utils.GetEyeHeight(enemy.GetCharacterController().GetStance()), 0), me + Vector(0, 0.6 * height, 0), man))
					seen = 1;
			}

			SLB_Brain brain = m_aMen[i].m_SLB_Brain;
			if (!brain)
				continue;

			string contact = "knows nobody";
			if (brain.GetMain())
				contact = string.Format("visible %1 can hurt %2 age %3", brain.GetMain().m_bVisible, brain.GetMain().m_bCanHurt, Math.Round(brain.GetMain().GetAge()));

			Print(string.Format("[SLB FIGHT] %1 #%2 %3 | %4 | seen %5 | nearest %6 m | %7", GetName(), i, m_iSecond, brain.GetReport(), seen, Math.Round(nearest), contact)
				+ string.Format(" | wait '%1' ammo %2 stance %3 lean %4 speed %5 supp %6", brain.GetGun().m_sWait, brain.GetGun().GetAmmo(), man.GetCharacterController().GetStance(), brain.GetBody().m_fLean, man.GetCharacterController().GetVelocity().Length(), brain.GetKnowledge().m_fSuppression)
				+ string.Format(" at %1 dynamic %2 wanted %3", me, man.GetCharacterController().GetDynamicSpeed(), man.GetCharacterController().GetMovementSpeed()));
		}

		if (m_iRounds > 1)
		{
			if (alive == 0 || enemies == 0 || m_iSecond >= m_iRoundTime)
				EndRound(alive, enemies);

			return;
		}

		// How many of the house are left when the first one gets in
		if (m_vHouse != vector.Zero && !m_bEntered)
		{
			foreach (ChimeraCharacter first : m_aCharacters)
			{
				if (m_bEntered || !first || !SLB_Utils.IsAlive(first) || vector.Distance(first.GetOrigin(), m_vHouse) > 25 || !SLB_Utils.IsIndoors(first.GetOrigin()))
					continue;

				m_bEntered = true;
				Print(string.Format("[SLB FIGHT] %1 first man inside after %2 s: men %3, defenders %4 of %5", GetName(), m_iSecond, alive, enemies, m_iEnemies));
			}
		}

		if (alive > 0 && enemies > 0)
		{
			if (SLB_Debug.s_bOn && m_iSecond % 30 == 0)
				Print(string.Format("[SLB MAP] last visible spot on the way: found %1, none %2", SLB_Brain.m_iDangerFound, SLB_Brain.m_iDangerNone));

			if (SLB_Debug.s_bOn || m_iSecond % 5 == 0)
				Print(string.Format("[SLB FIGHT] %1 score after %2 s: men %3 of %4, enemies %5 of %6", GetName(), m_iSecond, alive, m_iMen, enemies, m_iEnemies));

			if (m_iSecond % 20 == 0)
				Print(string.Format("[SLB COUNT] friendly hits %1, looks while firing %2, let go %3, throws %4 (failed %5), up a floor %6 (failed %7)", SLB_Debug.s_iFriendlyHits, SLB_Gun.s_iGuardLooks, SLB_Gun.s_iGuardStops, SLB_Debug.s_iThrows, SLB_Debug.s_iThrowsFailed, SLB_Debug.s_iThrowsUp, SLB_Debug.s_iThrowsUpFailed));

			return;
		}

		Print(string.Format("[SLB FIGHT] %1 over after %2 s: men %3 of %4, enemies %5 of %6", GetName(), m_iSecond, alive, m_iMen, enemies, m_iEnemies));
		GetGame().GetCallqueue().Remove(Step);
	}
}
