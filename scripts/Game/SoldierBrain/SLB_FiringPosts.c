//! A place inside a building from which one can shoot out in one direction
class SLB_Post : Managed
{
	vector m_vPosition;
	vector m_vDirection;
	ECharacterStance m_eFireStance;
	bool m_bHasParapet;		//!< There is something to duck behind
	float m_fScore;
	SLB_Brain m_Occupant;
	float m_fView = -1;		//!< How far one sees from it, -1: nobody has looked yet
	float m_fBadEnd_ms;		//!< Somebody was hit here, until then nobody goes to it
}

//! All firing posts of one entity. They are searched once and then shared by all groups.
class SLB_PostSet : Managed
{
	// Throws up or down the stairs which worked out before, from where and to where
	ref array<vector> m_aThrowFrom = {};
	ref array<vector> m_aThrowTo = {};

	IEntity m_Entity;
	ref array<ref SLB_Post> m_aPosts = {};
	ref array<vector> m_aPlaces = {};	//!< Somewhere to stand in every room, on the navmesh
	bool m_bReady;

	protected float m_fSpacing = 2.5;	//!< Least distance between two soldiers

	//------------------------------------------------------------------------------------------------
	void Process(int traces)
	{
		m_bReady = true;
	}

	//------------------------------------------------------------------------------------------------
	bool IsFree(notnull SLB_Post post, SLB_Brain forWhom)
	{
		if (post.m_Occupant && !post.m_Occupant.IsFit())
		{
			post.m_Occupant = null;
			post.m_fBadEnd_ms = SLB_Utils.GetTime() + 40000;
		}

		if (SLB_Utils.GetTime() < post.m_fBadEnd_ms)
			return false;

		if (post.m_Occupant && post.m_Occupant != forWhom)
			return false;

		foreach (SLB_Post other : m_aPosts)
		{
			if (other.m_Occupant && other.m_Occupant != forWhom && vector.Distance(other.m_vPosition, post.m_vPosition) < m_fSpacing)
				return false;
		}

		return true;
	}

	bool m_bReachKnown;		//!< Attics without a way up are taken out already
	protected ref SLB_WalkMap m_Reach;
	ref SLB_WalkMap m_Map;			//!< Of the whole house, for everybody
	ref array<ref SLB_Stair> m_aStairs = {};
	ref array<vector> m_aRoof = {};		//!< A few places on a roof with a ladder to it, near its edge
	protected bool m_bLadder;
	protected float m_fLadderTop;
	protected ref array<vector> m_aBegin;	//!< Rooms from which the way out is still to be looked for, lowest first
	protected int m_iTried;
	protected static const int TRIES_MAX = 6;
	protected float m_fReachSince_ms;
	protected static const float REACH_MAX_MS = 60000;

	//------------------------------------------------------------------------------------------------
	//! Nobody belongs where no way leads: he cannot fight there, and nobody ever finds him.
	//! \return true when it is done
	bool UpdateReach(AIPathfindingComponent pathfinding)
	{
		if (m_bReachKnown || !m_Entity || !pathfinding)
			return m_bReachKnown;

		float time = SLB_Utils.GetTime();
		if (!m_aBegin)
		{
			m_fReachSince_ms = time;
			m_aBegin = {};
			foreach (vector room : m_aPlaces)
			{
				int index;
				while (index < m_aBegin.Count() && m_aBegin[index][1] <= room[1])
				{
					index++;
				}

				m_aBegin.InsertAt(room, index);
			}
		}

		if (time - m_fReachSince_ms > REACH_MAX_MS || (!m_Reach && (m_aBegin.IsEmpty() || m_iTried >= TRIES_MAX)))
		{
			// A small part of it is better than nothing
			if (m_Best)
			{
				m_Reach = m_Best;
				UseReach(pathfinding);
				return true;
			}

			Print(string.Format("[SLB HOME] %1: no way in found from outside, so nobody knows which rooms can be reached", m_Entity.GetPrefabData().GetPrefabName()), LogLevel.WARNING);
			m_bReachKnown = true;
			m_Reach = null;
			return true;
		}

		if (!m_Reach)
		{
			m_Reach = SLB_WalkMap.CreateForHouse(m_Entity, m_aBegin[0]);
			m_aBegin.RemoveOrdered(0);
			m_iTried++;
		}

		// One garrison per frame, however many of them wait
		if (s_fReachFrame_ms == time)
			return false;

		s_fReachFrame_ms = time;
		int measure = SLB_Perf.Start();
		int since = System.GetTickCount();
		while (!m_Reach.m_bDone && System.GetTickCount(since) < BUILD_MS)
			m_Reach.Build(pathfinding, true);

		SLB_Perf.Stop("house map", measure);
		if (!m_Reach.m_bDone)
			return false;

		// A room without a way out: neither are all the others which it leads to.
		// Or only the space under the porch, and the rest of the house has another way in.
		vector ground;
		int reached;
		foreach (vector room : m_aPlaces)
		{
			if (m_Reach.Snap(room, ground))
				reached++;
		}

		bool outside = m_Reach.LeadsOutside();
		if (!outside || reached < ENOUGH * m_aPlaces.Count())
		{
			if (SLB_Perf.s_bLog)
				SLB_Debug.Say(string.Format("[SLB HOME] from %1: %2 of %3 places, way out %4, lowest %5", m_Reach.m_vCenter, reached, m_aPlaces.Count(), outside, m_Reach.DescribeLowest(m_Entity)));
			if (outside && reached > m_iBest)
			{
				m_iBest = reached;
				m_Best = m_Reach;
			}

			for (int b = m_aBegin.Count() - 1; b >= 0; b--)
			{
				if (m_Reach.Snap(m_aBegin[b], ground))
					m_aBegin.RemoveOrdered(b);
			}

			m_Reach = null;
			return false;
		}

		UseReach(pathfinding);
		return true;
	}

	protected static float s_fReachFrame_ms = -1;
	protected ref SLB_WalkMap m_Best;
	protected int m_iBest;
	protected static const float ENOUGH = 0.45;
	protected static const int BUILD_MS = 28;	//!< In one go: the garrison waits for it, and nobody fights yet

	//------------------------------------------------------------------------------------------------
	protected void UseReach(AIPathfindingComponent pathfinding)
	{
		vector ground;
		int places = m_aPlaces.Count();
		int posts = m_aPosts.Count();
		for (int i = m_aPlaces.Count() - 1; i >= 0; i--)
		{
			if (!m_Reach.Snap(m_aPlaces[i], ground))
				m_aPlaces.RemoveOrdered(i);
		}

		for (int k = m_aPosts.Count() - 1; k >= 0; k--)
		{
			if (!m_Reach.Snap(m_aPosts[k].m_vPosition, ground))
				m_aPosts.RemoveOrdered(k);
		}

		SLB_Debug.Say(string.Format("[SLB HOME] %1: a way leads to %2 of %3 places and %4 of %5 windows and doors, known after %6 s", m_Entity.GetPrefabData().GetPrefabName(), m_aPlaces.Count(), places, m_aPosts.Count(), posts, 0.001 * (SLB_Utils.GetTime() - m_fReachSince_ms)));
		m_bReachKnown = true;
		m_Map = m_Reach;
		m_Map.Share();
		m_Reach = null;
		SLB_Stair.FindAll(this);
		FindRoof(pathfinding);
	}

	//------------------------------------------------------------------------------------------------
	protected void FindLadder(IEntity part)
	{
		while (part)
		{
			if (part.FindComponent(LadderComponent))
			{
				vector min, max;
				part.GetWorldBounds(min, max);
				m_bLadder = true;
				m_fLadderTop = Math.Max(m_fLadderTop, max[1]);
			}

			FindLadder(part.GetChildren());
			part = part.GetSibling();
		}
	}

	protected ref map<int, ref SLB_RoomWays> m_mRoomWays = new map<int, ref SLB_RoomWays>();

	//------------------------------------------------------------------------------------------------
	bool KnowsRoomWays(int index)
	{
		SLB_RoomWays ways = m_mRoomWays.Get(index);
		float age;
		if (ways)
			age = SLB_Utils.GetTime() - ways.m_fKnown_ms;

		return ways && age >= 0 && age < SLB_RoomWays.KEEP_MS;
	}

	//------------------------------------------------------------------------------------------------
	//! Which ways in are in sight from this place. The walls stay, only doors change: one look serves all of them for a while.
	SLB_RoomWays GetRoomWays(int index, notnull SLB_Brain looker)
	{
		float time = SLB_Utils.GetTime();
		SLB_RoomWays ways = m_mRoomWays.Get(index);
		if (ways && time - ways.m_fKnown_ms < SLB_RoomWays.KEEP_MS && time >= ways.m_fKnown_ms)
			return ways;

		if (!ways)
		{
			ways = new SLB_RoomWays();
			m_mRoomWays.Set(index, ways);
		}

		vector room = m_aPlaces[index];
		vector eye = room + "0 1.4 0";
		ways.m_fKnown_ms = time;
		ways.m_bDoorway = looker.IsInDoorway(room);
		ways.m_aWays.Clear();
		foreach (SLB_Post way : m_aPosts)
		{
			float distance = vector.Distance(way.m_vPosition, room);
			// What is a floor higher or lower is no way into this room
			if (!way.m_bHasParapet && Math.AbsFloat(way.m_vPosition[1] - room[1]) < 2.5 && distance >= 3 && distance <= 11 && SLB_Utils.IsLineClear(eye, way.m_vPosition + "0 1.3 0", looker.GetEntity()))
				ways.m_aWays.Insert(way);
		}

		return ways;
	}

	//------------------------------------------------------------------------------------------------
	//! Men do not use ladders, but players do: whoever begins up there stays, and can be found
	protected void FindRoof(AIPathfindingComponent pathfinding)
	{
		FindLadder(m_Entity.GetChildren());
		if (!m_bLadder)
			return;

		vector min, max;
		m_Entity.GetBounds(min, max);
		vector center = m_Entity.CoordToParent((min + max) * 0.5);
		for (int x = 0; x < 4; x++)
		{
			for (int z = 0; z < 4; z++)
			{
				if (x > 0 && x < 3 && z > 0 && z < 3)
					continue;

				vector place = m_Entity.CoordToParent(Vector(Math.Lerp(min[0] + 1.5, max[0] - 1.5, x / 3.0), max[1] + 1, Math.Lerp(min[2] + 1.5, max[2] - 1.5, z / 3.0)));
				place[1] = SLB_Utils.FindSurfaceBelow(place, place[1] - 8);
				vector ground;
				if (Math.AbsFloat(place[1] - m_fLadderTop) > 2.5 || !pathfinding.GetClosestPositionOnNavmesh(place, "1 0.6 1", ground) || SLB_Utils.IsIndoors(ground))
					continue;

				m_aRoof.Insert(ground);
			}
		}

		SLB_Debug.Say(string.Format("[SLB HOME] a ladder up to %1, %2 places on the roof", m_fLadderTop, m_aRoof.Count()));
	}

	//------------------------------------------------------------------------------------------------
	bool Contains(vector position)
	{
		if (!m_Entity)
			return false;

		// In the frame of the house: around a house which stands at an angle the other box covers half of its neighbour
		vector min, max;
		m_Entity.GetBounds(min, max);
		position = m_Entity.CoordToLocal(position);
		return position[0] > min[0] && position[0] < max[0] && position[1] > min[1] - 1 && position[1] < max[1] && position[2] > min[2] && position[2] < max[2];
	}

	//------------------------------------------------------------------------------------------------
	//! The soldier whose navmesh was used may have died since
	bool NeedsPathfinding()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false while the walking data of this house is still on its way
	bool IsNavmeshReady(float time)
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void SetPathfinding(AIPathfindingComponent pathfinding)
	{
	}
}

//! Posts which the makers of the base game or of a mission placed on an entity, for example behind sandbags or in bunkers
class SLB_PreparedPosts : SLB_PostSet
{
	protected static const float SCORE = 7;
	protected static const float SPACING = 0.8;

	//------------------------------------------------------------------------------------------------
	void SLB_PreparedPosts(notnull IEntity entity, notnull array<Managed> smartActions)
	{
		m_Entity = entity;
		m_fSpacing = SPACING;
		foreach (Managed smartAction : smartActions)
		{
			SCR_AISmartActionSentinelComponent sentinel = SCR_AISmartActionSentinelComponent.Cast(smartAction);
			if (!sentinel || !IsFightingPost(sentinel))
				continue;

			SLB_Post post = new SLB_Post();
			post.m_vPosition = entity.CoordToParent(sentinel.GetActionOffset());
			if (sentinel.GetLookPosition() == vector.Zero)
				post.m_vDirection = SLB_Utils.DirectionXZ(vector.Zero, entity.VectorToParent(vector.Forward));
			else
				post.m_vDirection = SLB_Utils.DirectionXZ(post.m_vPosition, entity.CoordToParent(sentinel.GetLookPosition()));

			post.m_eFireStance = ECharacterStance.CROUCH;
			if (sentinel.GetDesiredStance() == ECharacterStance.STAND)
				post.m_eFireStance = ECharacterStance.STAND;
			post.m_bHasParapet = true;
			post.m_fScore = SCORE;
			m_aPosts.Insert(post);
		}

		m_bReady = true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsFightingPost(notnull SCR_AISmartActionSentinelComponent sentinel)
	{
		array<string> tags = {};
		sentinel.GetTags(tags);
		return tags.Contains("CoverPost") || tags.Contains("ObservationPost");
	}
}

//! Windows, doors and holes of one building, found by looking out in all directions, a few points at a time
class SLB_BuildingPosts : SLB_PostSet
{
	protected ref array<vector> m_aColumns = {};
	protected int m_iFloors;
	protected int m_iNoHeadroom;
	protected int m_iNoCeiling;
	protected int m_iNoNavmesh;
	protected int m_iNoWalls;
	protected string m_sFloors;
	protected int m_iNextColumn;
	protected vector m_vMin;
	protected vector m_vMax;
	protected AIPathfindingComponent m_Pathfinding;

	protected static const float GRID_SIZE = 1.25;
	protected static const float GRID_SIZE_LARGE = 2.0;
	protected static const float LARGE_BUILDING_AREA = 250;
	protected static const int MAX_COLUMNS = 220;
	protected static const float HEADROOM = 1.8;
	protected static const float CEILING_MAX = 6;
	protected static const float VIEW_DISTANCE = 12;
	protected static const float PARAPET_DISTANCE = 1.3;
	protected static const int DIRECTIONS = 8;
	protected static const int MAX_OPEN_DIRECTIONS = 4;
	protected static const float WALL_DISTANCE = 10;
	protected static const int WALLS_MIN = 5;

	//------------------------------------------------------------------------------------------------
	void SLB_BuildingPosts(notnull IEntity building)
	{
		m_Entity = building;
		building.GetWorldBounds(m_vMin, m_vMax);

		float grid = GRID_SIZE;
		if ((m_vMax[0] - m_vMin[0]) * (m_vMax[2] - m_vMin[2]) > LARGE_BUILDING_AREA)
			grid = GRID_SIZE_LARGE;

		for (float x = m_vMin[0] + 0.5 * grid; x < m_vMax[0]; x += grid)
		{
			for (float z = m_vMin[2] + 0.5 * grid; z < m_vMax[2]; z += grid)
			{
				if (m_aColumns.Count() < MAX_COLUMNS)
					m_aColumns.Insert(Vector(x, 0, z));
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	override bool NeedsPathfinding()
	{
		return !m_Pathfinding;
	}

	//------------------------------------------------------------------------------------------------
	override void SetPathfinding(AIPathfindingComponent pathfinding)
	{
		m_Pathfinding = pathfinding;
	}

	protected float m_fNavmeshSince_ms = -1;
	protected bool m_bNavmesh;
	protected static const float NAVMESH_WAIT_MS = 20000;

	//------------------------------------------------------------------------------------------------
	override bool IsNavmeshReady(float time)
	{
		if (m_bNavmesh)
			return true;

		if (m_fNavmeshSince_ms < 0)
			m_fNavmeshSince_ms = time;

		vector center = (m_vMin + m_vMax) * 0.5;
		m_bNavmesh = SLB_Navmesh.Load(m_Pathfinding, center, 0.5 * vector.DistanceXZ(m_vMin, m_vMax) + 4) || time - m_fNavmeshSince_ms > NAVMESH_WAIT_MS;
		if (m_bNavmesh && time - m_fNavmeshSince_ms > 50)
			SLB_Debug.Say(string.Format("[SLB HOME] waited %1 s for the walking data at %2: %3", (time - m_fNavmeshSince_ms) * 0.001, center, SLB_Navmesh.Describe(m_Pathfinding, center)));

		return m_bNavmesh;
	}

	//------------------------------------------------------------------------------------------------
	override void Process(int traces)
	{
		if (m_bReady)
			return;

		if (!m_Entity)
		{
			m_bReady = true;
			return;
		}

		int start = SLB_Utils.GetTraceCount();
		while (SLB_Utils.GetTraceCount() - start < traces)
		{
			if (m_iNextColumn >= m_aColumns.Count())
			{
				m_bReady = true;
				SLB_Debug.Say(string.Format("[SLB HOME] %1: %2 places, %3 posts at windows and doors", m_Entity.GetPrefabData().GetPrefabName(), m_aPlaces.Count(), m_aPosts.Count()));
				if (m_aPosts.IsEmpty())
				{
					foreach (string name, int count : m_mBlocked)
						SLB_Debug.Say(string.Format("[SLB HOME] view blocked %1 times by %2", count, name));
				}

				if (m_aPlaces.IsEmpty())
					SLB_Debug.Say(string.Format("[SLB HOME] no place inside %1: %2 floor points, no headroom %3, no ceiling %4, not walkable %5, not indoors %6, for example %7", m_Entity.GetPrefabData().GetPrefabName(), m_iFloors, m_iNoHeadroom, m_iNoCeiling, m_iNoNavmesh, m_iNoWalls, m_sFloors));

				m_aColumns.Clear();
				return;
			}

			ProcessColumn(m_aColumns[m_iNextColumn]);
			m_iNextColumn++;
		}
	}

	protected static const int FLOORS_MAX = 16;		//!< With the roof and what stands on it

	//------------------------------------------------------------------------------------------------
	protected void ProcessColumn(vector column)
	{
		float groundY = GetGame().GetWorld().GetSurfaceY(column[0], column[2]);
		float y = m_vMax[1] + 0.5;

		// Roof first, then every floor below it
		for (int level = 0; level < FLOORS_MAX; level++)
		{
			float floorY = SLB_Utils.FindSurfaceBelow(Vector(column[0], y, column[2]), groundY - 1);
			if (level > 0)
				ProcessFloor(Vector(column[0], floorY, column[2]));

			if (floorY <= groundY + 0.3)
				return;

			y = floorY - 0.35;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ProcessFloor(vector floor)
	{
		m_iFloors++;
		if (m_iFloors < 9)
			m_sFloors += floor.ToString() + " ";

		if (!SLB_Utils.IsLineClear(floor + "0 0.25 0", floor + Vector(0, HEADROOM, 0)))
		{
			m_iNoHeadroom++;
			return;
		}

		// Without a ceiling this is not indoors
		if (SLB_Utils.IsLineClear(floor + "0 0.25 0", floor + Vector(0, CEILING_MAX, 0)))
		{
			m_iNoCeiling++;
			return;
		}

		if (m_Pathfinding)
		{
			vector onNavmesh;
			if (!m_Pathfinding.GetClosestPositionOnNavmesh(floor, "0.5 0.6 0.5", onNavmesh))
			{
				m_iNoNavmesh++;
				return;
			}

			floor = onNavmesh;
		}

		// Under the eaves there is a roof as well, but only one wall
		vector chest = floor + "0 1.2 0";
		int walls;
		for (int i = 0; i < DIRECTIONS; i++)
		{
			vector direction = SLB_Utils.RotateY(vector.Forward, i * 360 / DIRECTIONS);
			if (!SLB_Utils.IsLineClear(chest, chest + direction * WALL_DISTANCE))
				walls++;
		}

		if (walls < WALLS_MIN || !SLB_Utils.IsIndoors(floor))
		{
			m_iNoWalls++;
			return;
		}

		m_aPlaces.Insert(floor);
		int first = m_aPosts.Count();
		for (int i = 0; i < DIRECTIONS; i++)
		{
			// Straight out of the windows, whichever way the house stands
			ProcessDirection(floor, SLB_Utils.RotateY(SLB_Utils.DirectionXZ(vector.Zero, m_Entity.VectorToParent(vector.Forward)), i * 360 / DIRECTIONS));
		}

		// The fewer sides are open, the better this place protects. A roof on pillars is no cover at all.
		int open = m_aPosts.Count() - first;
		for (int i = m_aPosts.Count() - 1; i >= first; i--)
		{
			if (open > MAX_OPEN_DIRECTIONS)
				m_aPosts.Remove(i);
			else
				m_aPosts[i].m_fScore += 0.4 * (MAX_OPEN_DIRECTIONS - open);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! A part of the house which is no door, and behind it the way out is free
	protected IEntity FindWindow(vector eye, vector direction)
	{
		TraceParam trace = new TraceParam();
		trace.Start = eye;
		trace.End = eye + direction * VIEW_DISTANCE;
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		float fraction = SLB_Utils.Trace(trace);
		IEntity hit = trace.TraceEnt;
		if (fraction >= 1 || !hit || hit == m_Entity || fraction * VIEW_DISTANCE > WINDOW_DISTANCE || hit.GetRootParent() != m_Entity.GetRootParent() || hit.FindComponent(BaseDoorComponent))
			return null;

		if (!SLB_Utils.IsLineClear(eye, eye + direction * VIEW_DISTANCE, hit) || SLB_Utils.IsIndoors(eye + direction * (fraction * VIEW_DISTANCE + 1.5) - Vector(0, SLB_Utils.EYE_HEIGHT_STAND, 0)))
			return null;

		return hit;
	}

	protected static const float WINDOW_DISTANCE = 1.8;
	protected ref map<string, int> m_mBlocked = new map<string, int>();

	//------------------------------------------------------------------------------------------------
	//! What stands between him and the outside, to see why a house has no windows for us
	protected void NoteBlocked(vector eye, vector direction)
	{
		TraceParam trace = new TraceParam();
		trace.Start = eye;
		trace.End = eye + direction * VIEW_DISTANCE;
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		float fraction = SLB_Utils.Trace(trace);
		string name = "ground";
		if (trace.TraceEnt)
		{
			name = trace.TraceEnt.ClassName();
			if (trace.TraceEnt.GetPrefabData())
				name = FilePath.StripPath(trace.TraceEnt.GetPrefabData().GetPrefabName());
		}

		if (!SLB_Utils.IsIndoors(eye + direction * (fraction * VIEW_DISTANCE + 0.6) - "0 1.5 0"))
			name += " (outer)";

		m_mBlocked.Set(name, m_mBlocked.Get(name) + 1);
	}

	//------------------------------------------------------------------------------------------------
	protected void ProcessDirection(vector floor, vector direction)
	{
		vector crouch = floor + Vector(0, SLB_Utils.EYE_HEIGHT_CROUCH, 0);
		vector stand = floor + Vector(0, SLB_Utils.EYE_HEIGHT_STAND, 0);
		bool crouchView = SLB_Utils.IsLineClear(crouch, crouch + direction * VIEW_DISTANCE);
		bool standView = crouchView || SLB_Utils.IsLineClear(stand, stand + direction * VIEW_DISTANCE);
		if (!standView)
		{
			// Glass and window bars stop the look here, but no bullet later
			IEntity window = FindWindow(stand, direction);
			if (!window)
			{
				NoteBlocked(stand, direction);
				return;
			}

			standView = true;
			crouchView = SLB_Utils.IsLineClear(crouch, crouch + direction * VIEW_DISTANCE, window);
		}

		SLB_Post post = new SLB_Post();
		post.m_vPosition = floor;
		post.m_vDirection = direction;
		if (crouchView)
		{
			post.m_eFireStance = ECharacterStance.CROUCH;
			vector low = floor + "0 0.5 0";
			post.m_bHasParapet = !SLB_Utils.IsLineClear(low, low + direction * PARAPET_DISTANCE);
			post.m_fScore = 1;
		}
		else
		{
			post.m_eFireStance = ECharacterStance.STAND;
			post.m_bHasParapet = !SLB_Utils.IsLineClear(crouch, crouch + direction * PARAPET_DISTANCE);
			post.m_fScore = 1.5;
		}

		if (post.m_bHasParapet)
			post.m_fScore += 3;

		// Prefer to see out from the middle of a room over standing in an open door
		post.m_fScore += Math.RandomFloat(0, 0.5);
		m_aPosts.Insert(post);
	}
}

//! Knows the firing posts of all buildings which were of interest so far
class SLB_RoomWays : Managed
{
	static const float KEEP_MS = 45000;

	bool m_bDoorway;
	float m_fKnown_ms;
	ref array<SLB_Post> m_aWays = {};
}

//------------------------------------------------------------------------------------------------
class SLB_HouseList : Managed
{
	ref array<IEntity> m_aHouses = {};
	protected vector m_vCenter;
	protected float m_fRadius = -1;
	protected float m_fKnown_ms;

	protected static const float MOVED = 10;
	protected static const float KEEP_MS = 60000;

	//------------------------------------------------------------------------------------------------
	bool IsValid(vector center, float radius, float time)
	{
		return radius == m_fRadius && time >= m_fKnown_ms && time - m_fKnown_ms < KEEP_MS && vector.Distance(center, m_vCenter) < MOVED;
	}

	//------------------------------------------------------------------------------------------------
	void Set(notnull array<IEntity> houses, vector center, float radius, float time)
	{
		m_aHouses.Copy(houses);
		m_vCenter = center;
		m_fRadius = radius;
		m_fKnown_ms = time;
	}
}

//------------------------------------------------------------------------------------------------
class SLB_PostRegistry
{
	protected static ref map<IEntity, ref SLB_PostSet> s_mBuildings = new map<IEntity, ref SLB_PostSet>();
	protected static ref array<SLB_PostSet> s_aQueue = {};	//!< Still to be searched, nearest first
	protected static ref array<IEntity> s_aQueryResult = {};
	protected static float s_fNextWork_ms;
	protected static BaseWorld s_World;

	protected static const float WORK_INTERVAL_MS = 100;
	protected static const int TRACES_PER_STEP = 200;
	protected static const int TRACES_PER_STEP_START = 1500;
	protected static const float MIN_BUILDING_SIZE = 2.5;

	//------------------------------------------------------------------------------------------------
	static void Update(SLB_Squad group)
	{
		if (s_World != GetGame().GetWorld())
		{
			s_World = GetGame().GetWorld();
			s_mBuildings.Clear();
			s_aQueue.Clear();
			s_fNextWork_ms = 0;
		}

		float time = SLB_Utils.GetTime();

		// The clock starts again with every game, but the address of the world may be the same
		if (time < s_fNextWork_ms - 2 * WORK_INTERVAL_MS)
		{
			s_mBuildings.Clear();
			s_aQueue.Clear();
			s_fNextWork_ms = 0;
		}

		if (time < s_fNextWork_ms)
			return;

		s_fNextWork_ms = time + WORK_INTERVAL_MS;
		if (s_aQueue.IsEmpty())
			return;

		// Without it places would be found which nobody can walk to
		if (s_aQueue[0].NeedsPathfinding())
		{
			AIPathfindingComponent pathfinding = group.FindPathfinding();
			if (!pathfinding)
				return;

			s_aQueue[0].SetPathfinding(pathfinding);
		}

		if (!s_aQueue[0].IsNavmeshReady(time))
			return;

		// Somebody waits outside until this is done
		int traces = TRACES_PER_STEP;
		if (group.IsStartingInside())
			traces = TRACES_PER_STEP_START;

		s_aQueue[0].Process(traces);
		if (s_aQueue[0].m_bReady)
			s_aQueue.RemoveOrdered(0);
	}

	//------------------------------------------------------------------------------------------------
	//! Houses do not walk away: whoever keeps a list only looks again when he has moved, or after a while
	static void FindBuildings(vector center, float radius, AIPathfindingComponent pathfinding, notnull array<SLB_PostSet> result, int maxNew = 1000, SLB_HouseList known = null)
	{
		result.Clear();
		float time = SLB_Utils.GetTime();
		if (known && known.IsValid(center, radius, time))
		{
			s_aQueryResult.Copy(known.m_aHouses);
		}
		else
		{
			s_aQueryResult.Clear();
			GetGame().GetWorld().QueryEntitiesBySphere(center, radius, OnEntityFound, null, EQueryEntitiesFlags.ALL);
			SortByDistance(center);
			if (known)
				known.Set(s_aQueryResult, center, radius, time);
		}

		int added;
		foreach (IEntity building : s_aQueryResult)
		{
			if (!building)
				continue;

			SLB_PostSet posts = s_mBuildings.Get(building);
			if (!posts)
			{
				if (added >= maxNew)
					continue;

				added++;
				posts = CreatePosts(building, pathfinding);
				s_mBuildings.Set(building, posts);
				if (!posts.m_bReady)
					s_aQueue.Insert(posts);
			}

			if (!posts.m_bReady || !posts.m_aPosts.IsEmpty() || !posts.m_aPlaces.IsEmpty())
				result.Insert(posts);
		}

		s_aQueryResult.Clear();
	}

	//------------------------------------------------------------------------------------------------
	//! To the walls, 0 inside. The origin of a large building can be far away from where somebody stands in it.
	protected static float GetDistance(notnull IEntity building, vector position)
	{
		vector min, max;
		building.GetWorldBounds(min, max);
		vector nearest = Vector(Math.Clamp(position[0], min[0], max[0]), position[1], Math.Clamp(position[2], min[2], max[2]));
		return vector.DistanceXZ(nearest, position);
	}

	//------------------------------------------------------------------------------------------------
	protected static void SortByDistance(vector center)
	{
		array<IEntity> sorted = {};
		array<float> distances = {};
		foreach (IEntity building : s_aQueryResult)
		{
			float distance = GetDistance(building, center);
			int index = 0;
			while (index < distances.Count() && distances[index] < distance)
			{
				index++;
			}

			sorted.InsertAt(building, index);
			distances.InsertAt(distance, index);
		}

		s_aQueryResult.Copy(sorted);
	}

	//------------------------------------------------------------------------------------------------
	protected static SLB_PostSet CreatePosts(notnull IEntity entity, AIPathfindingComponent pathfinding)
	{
		array<Managed> smartActions = {};
		entity.FindComponents(SCR_AISmartActionSentinelComponent, smartActions);
		SLB_PreparedPosts prepared;
		if (!smartActions.IsEmpty())
		{
			prepared = new SLB_PreparedPosts(entity, smartActions);
			if (!BaseBuilding.Cast(entity))
				return prepared;
		}

		SLB_BuildingPosts building = new SLB_BuildingPosts(entity);
		building.SetPathfinding(pathfinding);

		// The few places its makers thought of, and all other windows and rooms
		if (prepared)
		{
			foreach (SLB_Post post : prepared.m_aPosts)
			{
				building.m_aPosts.Insert(post);
			}
		}

		return building;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool OnEntityFound(IEntity entity)
	{
		if (s_aQueryResult.Contains(entity))
			return true;

		if (entity.FindComponent(SCR_AISmartActionSentinelComponent))
		{
			s_aQueryResult.Insert(entity);
			return true;
		}

		if (!BaseBuilding.Cast(entity))
			return true;

		vector min, max;
		entity.GetWorldBounds(min, max);
		vector size = max - min;
		if (entity.GetPrefabData() && entity.GetPrefabData().GetPrefabName().Contains("/Walls/"))
			return true;

		if (size[0] > MIN_BUILDING_SIZE && size[1] > 2 && size[2] > MIN_BUILDING_SIZE)
			s_aQueryResult.Insert(entity);

		return true;
	}
}
