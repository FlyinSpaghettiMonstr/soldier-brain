[EntityEditorProps(category: "Soldier Brain", description: "One man per type of house, without enemies: does he find the way in?")]
class SLB_EntryTestClass : GenericEntityClass
{
}

//! One house of the test
class SLB_EntryCase : Managed
{
	IEntity m_House;
	string m_sName;
	vector m_vMin;
	vector m_vMax;
	vector m_vStart;
	ref array<vector> m_aGoals = {};
	int m_iGoal;
	int m_iSeconds;
	int m_iPath;
	vector m_vPathEnd;
	ref SLB_WalkMap m_Map;
	SCR_AIGroup m_Group;
	SCR_AIUtilityComponent m_Man;
	bool m_bDone;
	bool m_bReady;
	ref SLB_WalkMap m_Outside;
	bool m_bRebuilt;
	IEntity m_Door;
	int m_iDoorTry;
}

class SLB_EntryTest : GenericEntity
{
	[Attribute("1500", UIWidgets.EditBox, "[m]")]
	protected float m_fRadius;

	[Attribute("16", UIWidgets.EditBox)]
	protected int m_iHouses;

	[Attribute("", UIWidgets.EditBox, "Only houses with this in their name")]
	protected string m_sOnly;

	[Attribute("0", UIWidgets.CheckBox, "Every house, not one of each type")]
	protected bool m_bEvery;

	protected ref array<ref SLB_EntryCase> m_aCases = {};
	protected ref set<string> m_aNames = new set<string>();
	protected int m_iSecond;

	protected static const int GOAL_S = 60;

	//------------------------------------------------------------------------------------------------
	void SLB_EntryTest(IEntitySource src, IEntity parent)
	{
		SetEventMask(EntityEvent.INIT);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EOnInit(IEntity owner)
	{
		SLB_WalkMap.Reset();
		if (GetGame().InPlayMode() && Replication.IsServer())
			GetGame().GetCallqueue().CallLater(Begin, 5000);
	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_EntryTest()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(Begin);
		GetGame().GetCallqueue().Remove(Step);
		GetGame().GetCallqueue().Remove(BuildMaps);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnHouse(IEntity entity)
	{
		if (m_aCases.Count() >= m_iHouses || !BaseBuilding.Cast(entity) || !entity.GetPrefabData())
			return true;

		string name = entity.GetPrefabData().GetPrefabName();
		vector min, max;
		entity.GetWorldBounds(min, max);
		float area = (max[0] - min[0]) * (max[2] - min[2]);
		if (area < 40 || area > 900 || max[1] - min[1] < 2.5 || name.Contains("Ruin") || (m_sOnly != "" && !name.Contains(m_sOnly)) || (!m_bEvery && m_aNames.Contains(name)))
			return true;

		// Most houses can be entered and have doors of their own
		if (CountDoors(entity) == 0)
			return true;

		m_aNames.Insert(name);
		SLB_EntryCase one = new SLB_EntryCase();
		one.m_House = entity;
		one.m_sName = FilePath.StripPath(name);
		one.m_vMin = min;
		one.m_vMax = max;
		m_aCases.Insert(one);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected int CountDoors(notnull IEntity entity)
	{
		int doors;
		if (entity.FindComponent(BaseDoorComponent))
			doors++;

		IEntity child = entity.GetChildren();
		while (child)
		{
			doors += CountDoors(child);
			child = child.GetSibling();
		}

		return doors;
	}

	protected vector m_vStuck;

	//------------------------------------------------------------------------------------------------
	//! # walking data of the room, o other walking data, . a floor without any, blank a wall. Heights in the second picture.
	protected void DrawFloor(notnull SLB_EntryCase one)
	{
		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(one.m_Man.GetAIAgent().FindComponent(AIPathfindingComponent));
		float floor = one.m_aGoals[0][1];
		Print(string.Format("[SLB ENTRY] FLOOR of %1 from x %2 to %3, z from %4 down, steps of 0.4", one.m_sName, one.m_vMin[0] - 2.4, one.m_vMax[0] + 2.4, one.m_vMax[2] + 2.4));
		for (float z = one.m_vMax[2] + 2.4; z > one.m_vMin[2] - 2.4; z -= 0.4)
		{
			string line;
			string heights;
			for (float x = one.m_vMin[0] - 2.4; x < one.m_vMax[0] + 2.4; x += 0.4)
			{
				TraceParam trace = new TraceParam();
				trace.Start = Vector(x, floor + 1.2, z);
				trace.End = Vector(x, floor - 2.6, z);
				trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
				trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
				float fraction = GetWorld().TraceMove(trace, null);
				vector ground = vector.Lerp(trace.Start, trace.End, fraction);
				heights += string.Format("%1 ", Math.Round((ground[1] - floor) * 10));
				vector found;
				if (fraction < 0.02 || !SLB_Utils.IsLineClear(ground + "0 0.4 0", ground + "0 1.7 0"))
					line += " ";
				else if (!pathfinding.GetClosestPositionOnNavmesh(ground, "0.2 0.4 0.2", found))
					line += ".";
				else if (one.m_Map.Snap(found, ground))
					line += "#";
				else
					line += "o";
			}

			Print("[SLB ENTRY] F " + line + "|");
			Print("[SLB ENTRY] H " + heights);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DescribeGap(notnull SLB_EntryCase one)
	{
		vector inside, outside;
		float gap = one.m_Map.FindGap(one.m_Outside, inside, outside);
		Print(string.Format("[SLB ENTRY] GAP %1 rebuilt %2: %3 m between inside %4 and outside %5, places %6 and %7, way %8", one.m_sName, one.m_bRebuilt, gap, inside, outside, one.m_Map.CountPlaces(), one.m_Outside.CountPlaces(), one.m_Map.GetWay(one.m_vStart, one.m_aGoals[0])));
		if (gap >= 0)
			Print(string.Format("[SLB ENTRY] GAP %1 low: %2, chest: %3", one.m_sName, SLB_Utils.FindAnythingBetween(outside + "0 0.3 0", inside + "0 0.3 0", null), SLB_Utils.FindAnythingBetween(outside + "0 1.2 0", inside + "0 1.2 0", null)));

		if (gap < 0 && !one.m_bRebuilt)
			DrawFloor(one);

		if (one.m_bRebuilt)
			return;

		one.m_bRebuilt = true;
		one.m_iSeconds = 0;
		SCR_AIWorld aiWorld = SCR_AIWorld.Cast(GetGame().GetAIWorld());
		aiWorld.RequestNavmeshRebuild(one.m_vMin - "3 1 3", one.m_vMax + "3 0 3");
		GetGame().GetCallqueue().CallLater(MapAgain, 12000, false, one);
	}

	//------------------------------------------------------------------------------------------------
	protected void MapAgain(SLB_EntryCase one)
	{
		one.m_Map = new SLB_WalkMap();
		one.m_Map.m_vCenter = one.m_aGoals[0];
		one.m_Outside = new SLB_WalkMap();
		one.m_Outside.m_vCenter = one.m_vStart;
		one.m_iSeconds = 0;
		one.m_Man.m_SLB_Body.Stop();
		GetGame().GetCallqueue().CallLater(GoAgain, 1000, false, one);
	}

	//------------------------------------------------------------------------------------------------
	protected void GoAgain(SLB_EntryCase one)
	{
		one.m_Man.m_SLB_Body.MoveTo(one.m_aGoals[0], EMovementType.RUN);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnShutDoor(IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		if (door && !door.IsOpen())
			m_ShutDoor = entity;

		return true;
	}

	protected IEntity m_ShutDoor;

	//------------------------------------------------------------------------------------------------
	protected void DescribeDoors(notnull SLB_EntryCase one, vector me)
	{
		m_vStuck = me;
		Print(string.Format("[SLB ENTRY] %1 stuck at %2, in front of him %3", one.m_sName, me, SLB_Utils.FindAnythingBetween(me + "0 0.9 0", one.m_aGoals[one.m_iGoal] + "0 0.9 0", one.m_Man.GetAIAgent().GetControlledEntity())));
		GetWorld().QueryEntitiesBySphere(me, 3, OnDoor, null, EQueryEntitiesFlags.ALL);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnDoor(IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		if (door)
			Print(string.Format("[SLB ENTRY] door %1 m away at %2, open %3, navlink %4", vector.Distance(entity.GetOrigin(), m_vStuck), entity.GetOrigin(), door.IsOpen(), entity.FindComponent(NavmeshCustomLinkComponent) != null));

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin()
	{
		GetWorld().QueryEntitiesBySphere(GetOrigin(), m_fRadius, OnHouse, null, EQueryEntitiesFlags.ALL);
		Print(string.Format("[SLB ENTRY] %1 types of houses", m_aCases.Count()));
		foreach (SLB_EntryCase one : m_aCases)
		{
			vector center = (one.m_vMin + one.m_vMax) * 0.5;

			// The side of the house where the ground is highest: not a pit nobody gets out of
			array<vector> sides = {Vector(center[0], 0, one.m_vMax[2] + 9), Vector(center[0], 0, one.m_vMin[2] - 9), Vector(one.m_vMax[0] + 9, 0, center[2]), Vector(one.m_vMin[0] - 9, 0, center[2])};
			one.m_vStart = vector.Zero;
			foreach (vector side : sides)
			{
				vector ground = SLB_Utils.SnapToGround(side);
				if (!SLB_Utils.IsIndoors(ground) && (one.m_vStart == vector.Zero || ground[1] > one.m_vStart[1] + 0.3))
					one.m_vStart = ground;
			}

			EntitySpawnParams params = new EntitySpawnParams();
			params.TransformMode = ETransformMode.WORLD;
			Math3D.MatrixIdentity4(params.Transform);
			params.Transform[3] = one.m_vStart;
			one.m_Group = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(Resource.Load("{DDF3799FA1387848}Prefabs/Groups/BLUFOR/Group_US_RifleSquad.et"), GetWorld(), params));
		}

		GetGame().GetCallqueue().CallLater(Step, 1000, true);
		GetGame().GetCallqueue().CallLater(BuildMaps, 50, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void BuildMaps()
	{
		foreach (SLB_EntryCase one : m_aCases)
		{
			if (!one.m_Map || !one.m_Man)
				continue;

			if (one.m_Map.m_bDone)
			{
				if (one.m_Outside && !one.m_Outside.m_bDone)
				{
					one.m_Outside.Build(AIPathfindingComponent.Cast(one.m_Man.GetAIAgent().FindComponent(AIPathfindingComponent)));
					if (one.m_Outside.m_bDone)
						DescribeGap(one);

					return;
				}

				continue;
			}

			one.m_Map.Build(AIPathfindingComponent.Cast(one.m_Man.GetAIAgent().FindComponent(AIPathfindingComponent)));
			return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! In a room, not under a stairway or a porch
	protected bool HasWalls(vector place, IEntity house)
	{
		// Not the crawl space below the floor
		if (!SLB_Utils.IsLineClear(place + "0 0.3 0", place + "0 2 0"))
			return false;

		int walls;
		for (int turn = 0; turn < 8; turn++)
		{
			if (SLB_Utils.GetClearDistance(place + "0 1.9 0", SLB_Utils.RotateY(vector.Forward, 45 * turn), 9) < 8.9)
				walls++;
		}

		return walls >= 7;
	}

	//------------------------------------------------------------------------------------------------
	protected void Prepare(notnull SLB_EntryCase one)
	{
		array<AIAgent> agents = {};
		one.m_Group.GetAgents(agents);
		if (agents.IsEmpty())
			return;

		if (!one.m_Man)
		{
			one.m_Man = SCR_AIUtilityComponent.Cast(agents[0].FindComponent(SCR_AIUtilityComponent));
			agents[0].SetPermanentLOD(0);
			one.m_Man.SLB_TakeControl();
		}

		foreach (int i, AIAgent agent : agents)
		{
			if (agent != one.m_Man.GetAIAgent())
				SCR_EntityHelper.DeleteEntityAndChildren(agent.GetControlledEntity());
		}

		AIPathfindingComponent pathfinding = AIPathfindingComponent.Cast(one.m_Man.GetAIAgent().FindComponent(AIPathfindingComponent));
		vector center = (one.m_vMin + one.m_vMax) * 0.5;
		if (!SLB_Navmesh.Load(pathfinding, center, 26) && m_iSecond < 30)
			return;

		// One place on every floor, as near to the middle as it gets
		array<float> floors = {};
		for (float height = one.m_vMin[1] + 0.3; height < one.m_vMax[1] - 1.5; height += 0.6)
		{
			vector best;
			float bestDistance = float.MAX;
			for (float x = one.m_vMin[0] + 0.8; x < one.m_vMax[0]; x += 0.9)
			{
				for (float z = one.m_vMin[2] + 0.8; z < one.m_vMax[2]; z += 0.9)
				{
					vector found;
					if (!pathfinding.GetClosestPositionOnNavmesh(Vector(x, height, z), "0.2 0.3 0.2", found) || !SLB_Utils.IsIndoors(found) || !HasWalls(found, one.m_House) || !SLB_Utils.IsLineClear(found + "0 0.3 0", found + "0 1.8 0"))
						continue;

					float distance = vector.DistanceXZ(found, center);
					if (distance >= bestDistance)
						continue;

					best = found;
					bestDistance = distance;
				}
			}

			if (bestDistance > 6)
				continue;

			bool known;
			foreach (float level : floors)
			{
				if (Math.AbsFloat(level - best[1]) < 1.5)
					known = true;
			}

			if (known)
				continue;

			floors.Insert(best[1]);
			one.m_aGoals.Insert(best);
		}

		one.m_bReady = true;
		if (one.m_aGoals.IsEmpty())
		{
			one.m_bDone = true;
			Print(string.Format("[SLB ENTRY] %1 at %2: nowhere to stand in it", one.m_sName, center));
			return;
		}

		one.m_Map = new SLB_WalkMap();
		one.m_Map.m_vCenter = one.m_aGoals[0];

		one.m_Man.m_SLB_Body.MoveTo(one.m_aGoals[0], EMovementType.RUN);
	}

	//------------------------------------------------------------------------------------------------
	protected void LogWay(notnull SLB_EntryCase one)
	{
		array<vector> path = {};
		one.m_Man.m_SLB_Body.GetPath(path);
		vector end;
		if (!path.IsEmpty())
			end = path[path.Count() - 1];

		Print(string.Format("[SLB ENTRY] WAY %1 second %2 at %3, wants to %4, path of %5 ends at %6", one.m_sName, one.m_iSeconds, one.m_Man.GetAIAgent().GetControlledEntity().GetOrigin(), one.m_Man.m_SLB_Body.GetMoveTarget(), path.Count(), end));
	}

	//------------------------------------------------------------------------------------------------
	protected void Step()
	{
		m_iSecond++;
		bool all = true;
		foreach (SLB_EntryCase one : m_aCases)
		{
			if (one.m_bDone)
				continue;

			all = false;
			if (!one.m_bReady)
			{
				if (one.m_Group && m_iSecond > 4)
					Prepare(one);

				continue;
			}

			one.m_iSeconds++;
			if (one.m_iGoal == 0 && one.m_iSeconds > 14)
				LogWay(one);

			vector goal = one.m_aGoals[one.m_iGoal];
			vector me = one.m_Man.GetAIAgent().GetControlledEntity().GetOrigin();
			if (one.m_iSeconds == 3)
			{
				array<vector> path = {};
				one.m_Man.m_SLB_Body.GetPath(path);
				one.m_iPath = path.Count();
				string text;
				foreach (vector point : path)
				{
					one.m_vPathEnd = point;
					text += string.Format("%1 %2 %3, ", Math.Round(point[0] * 10) * 0.1, Math.Round(point[1] * 10) * 0.1, Math.Round(point[2] * 10) * 0.1);
				}

				Print(string.Format("[SLB ENTRY] %1 goal %2: path %3", one.m_sName, goal, text));
			}

			bool there = vector.Distance(me, goal) < 1;
			if (!there && one.m_iSeconds < GOAL_S)
				continue;

			float way = -2;
			if (one.m_Map && one.m_Map.m_bDone)
				way = one.m_Map.GetWay(one.m_vStart, goal);

			Print(string.Format("[SLB ENTRY] RESULT %1 at %2 floor %3 of %4: arrived %5 after %6 s", one.m_sName, one.m_House.GetOrigin(), one.m_iGoal + 1, one.m_aGoals.Count(), there, one.m_iSeconds)
				+ string.Format(" | goal %1, stands at %2 indoors %3", goal, me, SLB_Utils.IsIndoors(me))
				+ string.Format(" | path of %1 points ends %2 m from it at %3 | way on the map %4", one.m_iPath, vector.Distance(one.m_vPathEnd, goal), one.m_vPathEnd, way));
			if (!there)
			{
				DescribeDoors(one, me);
				array<vector> rest = {};
				one.m_Man.m_SLB_Body.GetPath(rest);
				string left;
				foreach (vector point : rest)
					left += point.ToString() + " ";

				Print(string.Format("[SLB ENTRY] %1 stuck, path now %2", one.m_sName, left));
			}

			one.m_iSeconds = 0;
			one.m_iGoal++;
			if (one.m_iGoal >= one.m_aGoals.Count())
			{
				one.m_bDone = true;
				continue;
			}

			one.m_Man.m_SLB_Body.MoveTo(one.m_aGoals[one.m_iGoal], EMovementType.RUN);
		}

		if (!all)
			return;

		Print("[SLB ENTRY] all done");
		GetGame().GetCallqueue().Remove(Step);
		GetGame().GetCallqueue().Remove(BuildMaps);
	}
}
