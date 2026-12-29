//! A place where somebody could step into his view
class SLB_WayIn : Managed
{
	vector m_vPlace;			//!< The last of the way he sees, chest high
	vector m_vBeyond;			//!< On the ground behind it
	float m_fWay;				//!< From him to there on foot [m]
	float m_fEnemyWay = -1;		//!< From the enemy to there, -1: unknown
	float m_fScore;
}

//! Where one can walk around a place, found by spreading out over the walkable ground: through doors, up stairs, any building.
//! It answers one question: on the way to that place, which is the last spot he can see from here?
class SLB_WalkMap : Managed
{
	vector m_vCenter;
	bool m_bDone;
	float m_fUsed_ms;

	protected ref array<vector> m_aNodes = {};
	protected ref array<ref array<int>> m_aLinks = {};
	protected ref array<ref array<float>> m_aCosts = {};	//!< Of every link, as long as it is
	protected ref map<int, int> m_mBridges = new map<int, int>();
	protected ref map<int, int> m_mCells = new map<int, int>();
	protected int m_iNext;

	// Doorways without walking data, which a man fits through all the same: from, to
	protected int m_iGaps;
	protected ref map<int, bool> m_mBetween = new map<int, bool>();		//!< Places in the middle of a crossing
	protected static const int BRIDGE_BEGINS = 1;
	protected static const int BRIDGE_GOES_ON = 2;
	protected static const int BLOCKED = 3;
	protected static const float BLOCKED_COST = 25;
	protected int m_iSearch = -1;
	protected ref array<int> m_aGapFrom = {};
	protected ref array<vector> m_aGapTo = {};
	protected ref map<int, int> m_mGaps = new map<int, int>();	//!< Cell on the other side, and which gap leads there
	protected int m_iBestFrom;
	protected vector m_vBestTo;
	protected static const float GAP_MAX = 2.3;
	protected static const float FLIGHT_MAX = 4.4;
	protected static const int BRIDGES_MAX = 160;
	protected static const float BRIDGE_COST = 3;
	protected float m_fStep_ms;

	// Way to the last few places somebody asked for
	protected ref array<vector> m_aGoals = {};
	protected ref array<ref array<float>> m_aFields = {};

	protected static ref array<ref SLB_WalkMap> s_aMaps = {};

	protected static const float RADIUS = 24;
	protected float m_fSince_ms;
	protected static const float CELL = 0.8;
	protected static const int NODES_MAX = 9000;
	protected static const int QUERIES_PER_STEP = 40;	//!< Then it looks at the clock again, one of them may bring a dozen traces
	protected static const float STEP_MS = 40;
	protected static const int MAPS_MAX = 24;
	protected static const int GOALS_MAX = 5;
	protected static const int GOALS_MAX_HOUSE = 24;		//!< A whole garrison asks this one
	protected static const int BUILDING_MAX = 4;
	protected static const float WAY_MAX = 120;

	protected IEntity m_House;				//!< Only this house and the ground right around it
	protected float m_fReach = RADIUS;
	protected int m_iQueries = QUERIES_PER_STEP;

	//------------------------------------------------------------------------------------------------
	//! Everything one can walk to in a house when he begins outside of it
	static SLB_WalkMap CreateForHouse(notnull IEntity house, vector outside)
	{
		SLB_WalkMap fresh = new SLB_WalkMap();
		fresh.m_House = house;
		fresh.m_vCenter = outside;
		fresh.m_fReach = 49;
		return fresh;
	}

	//------------------------------------------------------------------------------------------------
	//! From now on everybody around this house uses this one, instead of a new one for each place he asks about
	void Share()
	{
		if (!s_aMaps.Contains(this))
			s_aMaps.InsertAt(this, 0);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsInReach(vector position)
	{
		if (vector.DistanceXZ(position, m_vCenter) > m_fReach)
			return false;

		if (!m_House)
			return true;

		vector min, max;
		m_House.GetBounds(min, max);
		position = m_House.CoordToLocal(position);
		return position[0] > min[0] - 4 && position[0] < max[0] + 4 && position[2] > min[2] - 4 && position[2] < max[2] + 4;
	}

	//------------------------------------------------------------------------------------------------
	//! The map with both places on it. Begins one when there is none, it is ready a few seconds later.
	static SLB_WalkMap Find(vector from, vector goal, bool goalToo = true)
	{
		bool tried;
		float time = SLB_Utils.GetTime();

		// One that is ready before one that is still being made
		SLB_WalkMap ready = FindReady(from, goal);
		if (ready && goalToo)
		{
			ready.m_fUsed_ms = time;
			return ready;
		}

		// The house has been gone through from top to bottom. What is not on that map is not on the next one either.
		foreach (SLB_WalkMap house : s_aMaps)
		{
			if (house.m_House && house.m_bDone && house.IsInReach(from) && house.IsInReach(goal))
			{
				house.m_fUsed_ms = time;
				return house;
			}
		}

		foreach (SLB_WalkMap known : s_aMaps)
		{
			if (time < known.m_fUsed_ms)
				known.m_fUsed_ms = 0;

			// Of a whole house
			if (known.m_House)
			{
				if (known.FindNearest(from) < 0 || (goalToo && known.FindNearest(goal) < 0))
					continue;

				known.m_fUsed_ms = time;
				return known;
			}

			// Ready, but one of the two is not on it: a wall is all around the place it began at
			if (known.m_bDone && (known.FindNearest(from) < 0 || (goalToo && known.FindNearest(goal) < 0)))
			{
				if (vector.Distance(known.m_vCenter, goal) < 3)
					tried = true;

				continue;
			}

			if (vector.DistanceXZ(known.m_vCenter, goal) > RADIUS - 6 || vector.DistanceXZ(known.m_vCenter, from) > RADIUS - 1 || Math.AbsFloat(known.m_vCenter[1] - goal[1]) > 12)
				continue;

			known.m_fUsed_ms = time;
			return known;
		}

		if (vector.DistanceXZ(from, goal) > RADIUS - 1)
			return null;

		// From the other end
		vector center = goal;
		if (tried)
		{
			center = from;
			foreach (SLB_WalkMap near : s_aMaps)
			{
				if (vector.Distance(near.m_vCenter, from) < 4)
					return null;
			}
		}

		// Not too many at a time
		int building;
		foreach (SLB_WalkMap other : s_aMaps)
		{
			if (!other.m_bDone && time - other.m_fUsed_ms < 5000)
				building++;
		}

		if (building >= BUILDING_MAX)
			return null;

		if (s_aMaps.Count() >= MAPS_MAX)
		{
			int oldest = s_aMaps.Count() - 1;
			for (int i = 0; i < s_aMaps.Count(); i++)
			{
				if (!s_aMaps[i].m_House && (s_aMaps[oldest].m_House || s_aMaps[i].m_fUsed_ms < s_aMaps[oldest].m_fUsed_ms))
					oldest = i;
			}

			s_aMaps.Remove(oldest);
		}

		SLB_WalkMap fresh = new SLB_WalkMap();
		fresh.m_vCenter = center;
		fresh.m_fUsed_ms = time;
		s_aMaps.Insert(fresh);
		return fresh;
	}

	//------------------------------------------------------------------------------------------------
	//! Only one that is there already, for questions which cannot wait
	static SLB_WalkMap FindReady(vector from, vector goal)
	{
		foreach (SLB_WalkMap known : s_aMaps)
		{
			if (known.m_bDone && known.IsConnected(from, goal))
				return known;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! Is there any way at all? Costs nothing, the parts of the map are numbered once.
	bool IsConnected(vector from, vector goal)
	{
		// Most maps are of another place altogether
		float far = m_fReach + FAR_MARGIN;
		if (vector.DistanceXZ(from, m_vCenter) > far || vector.DistanceXZ(goal, m_vCenter) > far)
			return false;

		int a = FindNearest(from);
		if (a < 0)
			return false;

		int b = FindNearest(goal);
		if (b < 0)
			return false;

		if (m_aParts.Count() != m_aNodes.Count())
			NumberParts();

		return m_aParts[a] == m_aParts[b];
	}

	//------------------------------------------------------------------------------------------------
	protected void NumberParts()
	{
		m_aParts.Clear();
		m_aParts.Resize(m_aNodes.Count());
		for (int n = 0; n < m_aParts.Count(); n++)
			m_aParts[n] = -1;

		int part;
		for (int start = 0; start < m_aParts.Count(); start++)
		{
			if (m_aParts[start] >= 0)
				continue;

			array<int> open = {start};
			m_aParts[start] = part;
			for (int next = 0; next < open.Count(); next++)
			{
				foreach (int link : m_aLinks[open[next]])
				{
					if (m_aParts[link] >= 0)
						continue;

					m_aParts[link] = part;
					open.Insert(link);
				}
			}

			part++;
		}
	}

	protected ref array<int> m_aParts = {};
	protected static const float FAR_MARGIN = 8;	//!< A crossing may end a little outside of the reach [m]

	//------------------------------------------------------------------------------------------------
	//! A new game begins
	static void Reset()
	{
		s_aMaps.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected int GetKey(vector position, int up = 0)
	{
		int x = Math.Round((position[0] - m_vCenter[0]) / CELL) + 64;
		int z = Math.Round((position[2] - m_vCenter[2]) / CELL) + 64;
		int y = Math.Floor(position[1] - m_vCenter[1]) + 32 + up;
		return x + z * 128 + y * 16384;
	}

	//------------------------------------------------------------------------------------------------
	protected int GetNode(vector position, float height)
	{
		for (int up = -1; up <= 1; up++)
		{
			int node;
			if (m_mCells.Find(GetKey(position, up), node) && Math.AbsFloat(m_aNodes[node][1] - position[1]) < height)
				return node;
		}

		return -1;
	}

	//------------------------------------------------------------------------------------------------
	protected int AddNode(vector position)
	{
		m_aNodes.Insert(position);
		m_aLinks.Insert(new array<int>());
		m_aCosts.Insert(new array<float>());
		m_mCells.Set(GetKey(position), m_aNodes.Count() - 1);
		return m_aNodes.Count() - 1;
	}

	//------------------------------------------------------------------------------------------------
	protected void Link(int from, int to, float extra = 0)
	{
		float cost = vector.Distance(m_aNodes[from], m_aNodes[to]) + extra;
		m_aLinks[from].Insert(to);
		m_aCosts[from].Insert(cost);
		if (m_aLinks[to].Contains(from))
			return;

		m_aLinks[to].Insert(from);
		m_aCosts[to].Insert(cost);
	}

	//------------------------------------------------------------------------------------------------
	//! A little in every call, so that nobody notices it
	void Build(AIPathfindingComponent pathfinding, bool hurry = false)
	{
		float time = SLB_Utils.GetTime();
		if (m_bDone || !pathfinding || (!hurry && time - m_fStep_ms < STEP_MS))
			return;

		m_fStep_ms = time;

		// A garrison stands in the open until its house is known
		int budget = STEP_WORK_MS;
		if (m_House)
			budget = STEP_WORK_HOUSE_MS;

		int start = System.GetTickCount();
		while (!m_bDone && System.GetTickCount(start) < budget)
		{
			if (!BuildStep(pathfinding, time))
				return;
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return false when it has to wait for something
	protected bool BuildStep(AIPathfindingComponent pathfinding, float time)
	{
		if (m_aNodes.IsEmpty())
		{
			if (m_fSince_ms == 0)
				m_fSince_ms = time;

			if (!SLB_Navmesh.Load(pathfinding, m_vCenter, Math.Min(m_fReach, 45)) && time - m_fSince_ms < 15000)
				return false;

			vector start;
			if (!pathfinding.GetClosestPositionOnNavmesh(m_vCenter, "2 1.5 2", start))
			{
				m_bDone = true;
				return true;
			}

			AddNode(start);
		}

		int queries;
		while (m_iNext < m_aNodes.Count() && queries < m_iQueries)
		{
			vector from = m_aNodes[m_iNext];
			for (int x = -1; x <= 1; x++)
			{
				for (int z = -1; z <= 1; z++)
				{
					if (x == 0 && z == 0)
						continue;

					vector side = from + Vector(x * CELL, 0, z * CELL);
					if (!IsInReach(side))
						continue;

					int node = GetNode(side, 0.75);
					vector ground;
					if (node < 0)
					{
						queries++;
						if (m_aNodes.Count() >= NODES_MAX || !pathfinding.GetClosestPositionOnNavmesh(side, "0.3 0.7 0.3", ground))
							continue;

						// It may lie in the cell of one that is known already
						node = GetNode(ground, 0.75);
					}

					if (node == m_iNext || (node >= 0 && m_aLinks[m_iNext].Contains(node)))
						continue;

					vector goal = ground;
					if (node >= 0)
						goal = m_aNodes[node];

					// A wall between them has no walkable ground in it, an open or shut door has
					vector middle;
					queries++;
					if (!pathfinding.GetClosestPositionOnNavmesh(vector.Lerp(from, goal, 0.5), "0.08 0.5 0.08", middle))
						continue;

					// Not up the side of a stairway or a porch
					float climbs = Math.AbsFloat(goal[1] - from[1]);
					if (climbs > 0.35 && !IsFloorSteady(from, goal))
						continue;

					// Onto the first steps from beside them neither, there is a banister or its post
					if (m_House && climbs > 0.12 && !IsPassable(from, goal))
						continue;

					// Nor over the banister beside it: the walking data goes right through a thin one
					if (!IsLineClearButDoors(from + "0 0.6 0", goal + "0 0.6 0"))
						continue;

					if (node < 0)
						node = AddNode(goal);

					Link(m_iNext, node);
				}
			}

			m_iNext++;
		}

		if (m_iNext < m_aNodes.Count())
			return true;

		if (m_iGaps < BRIDGES_MAX && SearchGap(pathfinding, m_iQueries - queries))
			return true;

		m_bDone = true;
		float low = float.MAX;
		float high = -float.MAX;
		foreach (vector place : m_aNodes)
		{
			low = Math.Min(low, place[1]);
			high = Math.Max(high, place[1]);
		}

		SLB_Debug.Say(string.Format("[SLB MAP] walking map around %1: %2 places, height %3 to %4, %5 gaps crossed", m_vCenter, m_aNodes.Count(), low, high, m_iGaps));
		return true;
	}

	protected static const int STEP_WORK_MS = 2;
	protected static const int STEP_WORK_HOUSE_MS = 12;

	//------------------------------------------------------------------------------------------------
	//! Everything the walking data connects is known. Is there more behind a doorway? The narrowest gap first.
	//! \return false when there is nothing more
	protected bool SearchGap(AIPathfindingComponent pathfinding, int queries)
	{
		m_iSearch = Math.Max(m_iSearch, 0);
		while (m_iSearch < m_aNodes.Count())
		{
			if (queries <= 0)
				return true;

			vector from = m_aNodes[m_iSearch];
			int number = m_iSearch;
			m_iSearch++;
			if (m_mBetween.Contains(number))
				continue;

			queries--;

			// Only around houses, and only at the edge of what is known
			if (m_aLinks[number].Count() > 7)
				continue;

			// Only asked when it matters, it takes several looks
			int inside = -1;
			for (int turn = 0; turn < 16; turn++)
			{
				vector direction = SLB_Utils.RotateY(vector.Forward, 22.5 * turn);
				bool nothing = false;
				for (float way = 0.9; way < FLIGHT_MAX; way += 0.45)
				{
					// So wide a hole is only crossed where a whole flight of stairs has no walking data
					bool flight = way >= GAP_MAX;
					if (flight && inside < 0)
					{
						inside = 0;
						if (SLB_Utils.IsIndoors(from))
							inside = 1;
					}

					if (flight && (inside == 0 || !IsFlight(from, direction)))
						break;

					// The floor goes on this way, but above it there may be a stairway
					vector to = from + direction * way;
					if (nothing || GetNode(to, 1) >= 0)
						nothing = true;

					if (nothing && !flight)
						continue;

					// On a stairway the other side is as much higher or lower as it is away
					bool found;
					for (int climb = 0; climb < 3 && !found; climb++)
					{
						if (flight && climb == 0)
							continue;

						vector there = to;
						if (climb == 1)
							there[1] = there[1] + way * 0.9;
						else if (climb == 2)
							there[1] = there[1] - way * 0.9;

						vector ground;
						queries--;
						if (!pathfinding.GetClosestPositionOnNavmesh(there, "0.2 0.6 0.2", ground) || GetNode(ground, 1) >= 0)
							continue;

						// Another one gets there already, and it is no longer than this
						int key = GetKey(ground);
						float width = vector.Distance(from, ground);
						int same = -1;
						if (m_mGaps.Find(key, same) && vector.Distance(m_aNodes[m_aGapFrom[same]], m_aGapTo[same]) <= width + 0.1)
						{
							found = true;
							continue;
						}

						if (inside < 0)
						{
							inside = 0;
							if (SLB_Utils.IsIndoors(from))
								inside = 1;
						}

						queries -= 4;

						// Out there only the steps up to a door
						bool steps = m_House && Math.AbsFloat(ground[1] - from[1]) > 0.25;
						if ((inside == 0 && !steps && !SLB_Utils.IsIndoors(ground)) || !IsPassable(from, ground))
							continue;

						m_mGaps.Set(key, m_aGapFrom.Count());
						m_aGapFrom.Insert(number);
						m_aGapTo.Insert(ground);
						found = true;
					}

					if (found)
						break;
				}
			}
		}

		int chosen = -1;
		float narrowest = float.MAX;
		for (int i = m_aGapTo.Count() - 1; i >= 0; i--)
		{
			// The other side is known by now
			if (GetNode(m_aGapTo[i], 1) >= 0)
			{
				m_mGaps.Remove(GetKey(m_aGapTo[i]));
				int last = m_aGapTo.Count() - 1;
				if (i != last)
					m_mGaps.Set(GetKey(m_aGapTo[last]), i);

				m_aGapTo.Remove(i);
				m_aGapFrom.Remove(i);
				if (chosen == last)
					chosen = i;

				continue;
			}

			// Another floor of the house before one more corner of the same room
			float gap = vector.Distance(m_aNodes[m_aGapFrom[i]], m_aGapTo[i]) - 2 * Math.Min(1, Math.AbsFloat(m_aNodes[m_aGapFrom[i]][1] - m_aGapTo[i][1]));
			if (gap >= narrowest)
				continue;

			narrowest = gap;
			chosen = i;
		}

		if (chosen < 0)
			return false;

		m_iBestFrom = m_aGapFrom[chosen];
		m_vBestTo = m_aGapTo[chosen];

		// Whoever is in the middle of a flight has to find himself on the map, or he turns around there
		vector start = m_aNodes[m_iBestFrom];
		int steps = Math.Ceil(vector.Distance(start, m_vBestTo) / CELL);
		int previous = m_iBestFrom;
		int kind = BRIDGE_BEGINS;
		for (int s = 1; s < steps; s++)
		{
			vector place = vector.Lerp(start, m_vBestTo, s * 1.0 / steps);
			if (GetNode(place, 0.6) >= 0)
				continue;

			int between = AddNode(place);
			m_mBetween.Set(between, true);
			Bridge(previous, between, kind);
			previous = between;
			kind = BRIDGE_GOES_ON;
		}

		Bridge(previous, AddNode(m_vBestTo), kind);
		m_iGaps++;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Two steps on the floor is clearly higher or lower
	protected static bool IsFlight(vector from, vector direction)
	{
		vector place = from + direction * FLIGHT_CHECK;
		TraceParam trace = new TraceParam();
		trace.Start = place + "0 1.9 0";
		trace.End = place - "0 1.9 0";
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		float fraction = GetGame().GetWorld().TraceMove(trace, null);
		if (fraction <= 0 || fraction >= 1)
			return false;

		float climbs = Math.AbsFloat(1.9 - 3.8 * fraction);
		return climbs > 0.5 && climbs < 1.7;
	}

	protected static const float FLIGHT_CHECK = 1.6;

	//------------------------------------------------------------------------------------------------
	protected void Bridge(int from, int to, int kind)
	{
		float extra;
		if (kind == BRIDGE_BEGINS)
			extra = BRIDGE_COST;

		Link(from, to, extra);
		m_mBridges.Set(GetPair(from, to), kind);
	}

	//------------------------------------------------------------------------------------------------
	//! Body and shoulders fit, there is a floor all the way, and a door can be opened
	protected static bool IsPassable(vector from, vector to)
	{
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(from, to));
		for (float height = 0.45; height < 1.8; height += 0.42)
		{
			for (int side = -1; side <= 1; side++)
			{
				vector offset = right * (0.17 * side) + vector.Up * height;
				if (!IsLineClearButDoors(from + offset, to + offset))
					return false;
			}
		}

		return IsFloorSteady(from, to);
	}

	//------------------------------------------------------------------------------------------------
	//! No step higher than a leg
	protected static bool IsFloorSteady(vector from, vector to)
	{
		float length = vector.Distance(from, to);
		float was = from[1];
		for (float along = 0.25; along < length; along += 0.25)
		{
			vector place = vector.Lerp(from, to, along / length);
			TraceParam trace = new TraceParam();
			trace.Start = place + "0 0.5 0";
			trace.End = place - "0 0.7 0";
			trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
			trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
			float fraction = GetGame().GetWorld().TraceMove(trace, null);
			float ground = trace.Start[1] - 1.2 * fraction;
			if (fraction >= 1 || Math.AbsFloat(ground - was) > 0.42)
				return false;

			was = ground;
		}

		return Math.AbsFloat(was - to[1]) < 0.42;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsLineClearButDoors(vector from, vector to)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		for (int i = 0; i < 3; i++)
		{
			if (GetGame().GetWorld().TraceMove(trace, null) >= 1)
				return true;

			IEntity hit = trace.TraceEnt;
			if (!hit)
				return false;

			if (!ChimeraCharacter.Cast(hit) && !hit.FindComponent(BaseDoorComponent) && !(hit.GetParent() && hit.GetParent().FindComponent(BaseDoorComponent)))
				return false;

			trace.Exclude = hit;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected int GetPair(int from, int to)
	{
		return Math.Min(from, to) * 16384 + Math.Max(from, to);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsBridge(int from, int to)
	{
		int kind;
		return m_mBridges.Find(GetPair(from, to), kind) && kind != BLOCKED;
	}

	protected ref map<int, int> m_mHindered = new map<int, int>();
	protected static const float HINDER_COST = 1.5;		//!< [m] as if it was so much longer
	protected static const int HINDER_MAX = 3;

	//------------------------------------------------------------------------------------------------
	//! Somebody hangs there, on the edge of a step, a post or a dead man: from now on the piece beside it comes first
	void Hinder(vector place, vector next)
	{
		int node = FindNearest(place);
		int ahead = FindNearest(next);
		if (node < 0 || ahead < 0)
			return;

		vector direction = SLB_Utils.DirectionXZ(place, next);
		bool changed;
		foreach (int i, int link : m_aLinks[node])
		{
			if (link != ahead && vector.Dot(SLB_Utils.DirectionXZ(m_aNodes[node], m_aNodes[link]), direction) < 0.8)
				continue;

			int count;
			if (!m_mHindered.Find(GetPair(node, link), count))
				count = 0;

			if (count >= HINDER_MAX)
				continue;

			m_mHindered.Set(GetPair(node, link), count + 1);
			m_aCosts[node][i] = m_aCosts[node][i] + HINDER_COST;
			int back = m_aLinks[link].Find(node);
			if (back >= 0)
				m_aCosts[link][back] = m_aCosts[link][back] + HINDER_COST;

			changed = true;
		}

		if (!changed)
			return;

		m_aGoals.Clear();
		m_aFields.Clear();
		if (SLB_Perf.s_bLog)
			Print(string.Format("[SLB MAP] somebody hangs at %1 on the way to %2, the way beside it comes first now", place, next));
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody tried it more than once and did not get through: from now on everybody looks for another way first
	void Block(vector place, vector next)
	{
		int node = FindNearest(place);
		int ahead = FindNearest(next);
		if (node < 0 || ahead < 0)
			return;

		// The links which lead on in that direction
		vector direction = SLB_Utils.DirectionXZ(place, next);
		int count;
		foreach (int i, int link : m_aLinks[node])
		{
			int kind;
			if (link != ahead && vector.Dot(SLB_Utils.DirectionXZ(m_aNodes[node], m_aNodes[link]), direction) < 0.6)
				continue;

			if (m_mBridges.Find(GetPair(node, link), kind) && kind == BLOCKED)
				continue;

			m_mBridges.Set(GetPair(node, link), BLOCKED);
			m_aCosts[node][i] = m_aCosts[node][i] + BLOCKED_COST;
			int back = m_aLinks[link].Find(node);
			if (back >= 0)
				m_aCosts[link][back] = m_aCosts[link][back] + BLOCKED_COST;

			count++;
		}

		m_aGoals.Clear();
		m_aFields.Clear();
		SLB_Debug.Say(string.Format("[SLB MAP] nobody gets through at %1 towards %2, %3 links are avoided now", place, next, count)
			+ string.Format(" | low %1 | left %2 | right %3", SLB_Utils.FindAnythingBetween(place + "0 0.65 0", next + "0 0.65 0", null), SLB_Utils.FindAnythingBetween(place + "0 1.2 0" - SLB_Utils.RightOf(direction) * 0.28, next + "0 1.2 0" - SLB_Utils.RightOf(direction) * 0.28, null), SLB_Utils.FindAnythingBetween(place + "0 1.2 0" + SLB_Utils.RightOf(direction) * 0.28, next + "0 1.2 0" + SLB_Utils.RightOf(direction) * 0.28, null)));
	}

	//------------------------------------------------------------------------------------------------
	//! The first gap on the way to that place
	//! \return false when the game knows the whole way itself, or there is none
	bool FindFirstBridge(vector from, vector goal, out vector near, out vector far)
	{
		if (!m_bDone || m_iGaps == 0)
			return false;

		int node = FindNearest(from);
		array<float> field = GetField(goal);
		if (node < 0 || !field || field[node] == float.MAX)
			return false;

		for (int step = 0; step < 200 && field[node] > 0.1; step++)
		{
			int best = node;
			float bestWay = float.MAX;
			foreach (int link : m_aLinks[node])
			{
				if (field[link] >= field[node])
					continue;

				float way = field[link] + GetCost(node, link);
				if (way >= bestWay)
					continue;

				best = link;
				bestWay = way;
			}

			if (best == node)
				return false;

			if (IsBridge(node, best))
			{
				near = m_aNodes[node];
				far = m_aNodes[best];
				return true;
			}

			node = best;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The way in on foot: the first narrow passage with a roof over it on the way from out there to a place inside
	//! \param position the floor in the middle of the doorway
	bool FindEntrance(vector from, vector goal, out vector position, out vector outward)
	{
		if (!m_bDone)
			return false;

		int node = FindNearest(from);
		array<float> field = GetField(goal);
		if (node < 0 || !field || field[node] == float.MAX)
			return false;

		for (int step = 0; step < 200 && field[node] > 0.1; step++)
		{
			int best = node;
			float bestWay = float.MAX;
			array<float> costs = m_aCosts[node];
			foreach (int l, int link : m_aLinks[node])
			{
				float way = field[link] + costs[l];
				if (field[link] >= field[node] || way >= bestWay)
					continue;

				best = link;
				bestWay = way;
			}

			if (best == node)
				return false;

			vector a = m_aNodes[node];
			vector b = m_aNodes[best];
			node = best;
			if (!SLB_Utils.IsIndoors(b))
				continue;

			vector direction = SLB_Utils.DirectionXZ(a, b);
			float length = vector.Distance(a, b);
			for (float along = 0; along <= length; along += 0.15)
			{
				vector place = vector.Lerp(a, b, along / length);

				// The frame need not stand square to his way
				for (int turn = -1; turn <= 1; turn++)
				{
					vector ahead = SLB_Utils.RotateY(direction, 45 * turn);
					vector side = SLB_Utils.RightOf(ahead);
					vector eye = place + "0 1.4 0";
					float right = SLB_Utils.GetClearDistance(eye, side, 1.3);
					float left = SLB_Utils.GetClearDistance(eye, -side, 1.3);
					if (right + left > 1.5 || right + left < 0.5)
						continue;

					// Free to both sides, or it is a corner
					vector middle = place + side * (0.5 * (right - left));
					if (!IsLineClearButDoors(middle + "0 1.4 0" - ahead * 0.8, middle + "0 1.4 0" + ahead * 0.8))
						continue;

					position = middle;
					outward = -ahead;
					return true;
				}
			}
		}

		return false;
	}

	protected static const float LINE_UP = 0.7;

	//------------------------------------------------------------------------------------------------
	//! He pushes against a frame because he comes at an angle: straight in front of the opening first
	protected bool FindLineUp(vector from, notnull array<float> field, out vector next, out float left)
	{
		int node = FindNearest(from);
		if (node < 0 || field[node] == float.MAX)
			return false;

		left = field[node];
		for (int step = 0; step < 4 && field[node] > 0.1; step++)
		{
			int best = node;
			float bestWay = float.MAX;
			array<float> costs = m_aCosts[node];
			foreach (int l, int link : m_aLinks[node])
			{
				float way = field[link] + costs[l];
				if (field[link] >= field[node] || way >= bestWay)
					continue;

				best = link;
				bestWay = way;
			}

			if (best == node)
				return false;

			// The first piece of his way on which a shoulder catches
			if (Math.AbsFloat(m_aNodes[best][1] - from[1]) < 0.15 && !AreShouldersFree(from, m_aNodes[best]))
			{
				vector place = m_aNodes[node] - SLB_Utils.DirectionXZ(m_aNodes[node], m_aNodes[best]) * LINE_UP;
				place[1] = from[1];
				float distance = vector.Distance(place, from);
				if (distance > 0.15 && distance < 1.6 && IsPassable(from, place) && AreShouldersFree(place, m_aNodes[best]))
				{
					next = place;
					return true;
				}
			}

			node = best;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! For walking by hand: the next point on the way, one step ahead
	//! \param left how far it still is
	//! \param stands he does not get on like this: go on to the next place, even past the edge of a door frame
	//! \param back he hangs on a frame or a corner: to the nearest free place first, whatever lies ahead
	bool GetNextOnWay(vector from, vector goal, out vector next, out float left, bool stands = false, bool back = false)
	{
		if (!m_bDone)
			return false;

		array<float> field = GetField(goal);
		if (!field)
			return false;

		if (stands && !back && FindLineUp(from, field, next, left))
			return true;

		// The one with the shortest way in all, no wall in between. The nearest one could lie behind him, then he went to and fro.
		array<int> starts = {};
		array<float> ways = {};
		for (int x = -2; x <= 2; x++)
		{
			for (int z = -2; z <= 2; z++)
			{
				int near = GetNode(from + Vector(x * CELL, 0, z * CELL), 0.8);
				if (near < 0 || field[near] == float.MAX)
					continue;

				float distance = vector.Distance(m_aNodes[near], from);
				if (distance >= 1.8)
					continue;

				float start = field[near] + 1.5 * distance;
				if (back)
				{
					if (distance < 0.2)
						continue;

					start = distance;
				}

				int index;
				while (index < ways.Count() && ways[index] <= start)
				{
					index++;
				}

				starts.InsertAt(near, index);
				ways.InsertAt(start, index);
			}
		}

		// Not over the side of a flight of stairs or a railing either
		int node = -1;
		foreach (int candidate : starts)
		{
			bool free;
			if (vector.Distance(m_aNodes[candidate], from) < 0.4)
				free = IsLineClearButDoors(from + "0 0.8 0", m_aNodes[candidate] + "0 0.8 0");
			else
				free = IsPassable(from, m_aNodes[candidate]);

			if (!free)
				continue;

			node = candidate;
			break;
		}

		// Pressed into a corner he does not fit anywhere: then any one which he sees
		// Up onto the steps from beside them is no way out of a corner. But whoever finds nothing on his own
		// height stands on the edge of a step himself: back to the middle of the flight.
		float height = 0.1;
		for (int pass = 0; pass < 2 && node < 0; pass++)
		{
			float nearest = float.MAX;
			foreach (int seen : starts)
			{
				float gap = vector.Distance(m_aNodes[seen], from);
				if (gap >= nearest)
					continue;

				if (Math.AbsFloat(m_aNodes[seen][1] - from[1]) > height || !IsLineClearButDoors(from + "0 0.8 0", m_aNodes[seen] + "0 0.8 0"))
					continue;

				node = seen;
				nearest = gap;
			}

			height = 0.6;
		}

		if (node < 0)
			return false;

		left = field[node];
		if (back)
		{
			next = m_aNodes[node];
			return true;
		}

		for (int step = 0; step < 4 && field[node] > 0.1; step++)
		{
			int best = node;
			float bestWay = float.MAX;
			array<float> costs = m_aCosts[node];
			foreach (int l, int link : m_aLinks[node])
			{
				float way = field[link] + costs[l];
				if (field[link] >= field[node] || way >= bestWay)
					continue;

				best = link;
				bestWay = way;
			}

			if (best == node)
				break;

			// Not past the frame of a door at an angle: first in front of the opening
			float to = vector.DistanceXZ(m_aNodes[node], from);
			if (to > 0.25 && (!stands || to > 0.6) && !AreShouldersFree(from, m_aNodes[best]))
				break;

			// Onto the stairs from the front, not over their side
			if (to > 0.3 && Math.AbsFloat(m_aNodes[best][1] - from[1]) > 0.25 && !IsPassable(from, m_aNodes[best]))
				break;

			node = best;
			if (vector.DistanceXZ(m_aNodes[node], from) > 0.6)
				break;
		}

		next = m_aNodes[node];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The whole way in words, to find out why somebody did not get there
	string DescribeWay(vector from, vector goal)
	{
		array<float> field = GetField(goal);
		int node = FindNearest(from);
		if (!field || node < 0)
			return "not on the map";

		string way = string.Format("%1 m:", field[node]);
		for (int step = 0; step < 40 && field[node] > 0.1; step++)
		{
			int best = node;
			float bestWay = float.MAX;
			array<float> costs = m_aCosts[node];
			foreach (int l, int link : m_aLinks[node])
			{
				float length = field[link] + costs[l];
				if (field[link] >= field[node] || length >= bestWay)
					continue;

				best = link;
				bestWay = length;
			}

			if (best == node)
				return way + " no further";

			node = best;
			way += " " + m_aNodes[node].ToString();
		}

		return way;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool AreShouldersFree(vector from, vector to)
	{
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(from, to)) * 0.25;
		return IsLineClearButDoors(from + right + "0 1 0", to + right + "0 1 0") && IsLineClearButDoors(from - right + "0 1 0", to - right + "0 1 0");
	}

	//------------------------------------------------------------------------------------------------
	protected float GetCost(int from, int to)
	{
		float cost = vector.Distance(m_aNodes[from], m_aNodes[to]);
		int kind;
		if (m_mBridges.Find(GetPair(from, to), kind) && kind == BRIDGE_BEGINS)
			cost += BRIDGE_COST;
		else if (kind == BLOCKED)
			cost += BLOCKED_COST;

		int hindered;
		if (m_mHindered.Find(GetPair(from, to), hindered))
			cost += hindered * HINDER_COST;

		return cost;
	}

	//------------------------------------------------------------------------------------------------
	//! It reaches the rooms of this house, so what is not on it cannot be reached
	bool KnowsHouse(notnull IEntity house)
	{
		vector min, max;
		house.GetWorldBounds(min, max);
		int inside;
		foreach (vector node : m_aNodes)
		{
			if (node[0] < min[0] || node[0] > max[0] || node[2] < min[2] || node[2] > max[2] || node[1] < min[1] || node[1] > max[1] || !SLB_Utils.IsIndoors(node))
				continue;

			inside++;
			if (inside > 8)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected int FindNearest(vector position)
	{
		int best = -1;
		float bestDistance = 2.2;
		for (int ring = 0; ring <= 2; ring++)
		{
			// Whatever lies in the outer ring is at least one cell away
			if (ring == 2 && bestDistance <= CELL)
				break;

			for (int x = -ring; x <= ring; x++)
			{
				for (int z = -ring; z <= ring; z++)
				{
					if (Math.AbsInt(x) != ring && Math.AbsInt(z) != ring)
						continue;

					int node = GetNode(position + Vector(x * CELL, 0, z * CELL), 1.2);
					if (node < 0)
						continue;

					float distance = vector.Distance(m_aNodes[node], position);
					if (distance >= bestDistance)
						continue;

					best = node;
					bestDistance = distance;
				}
			}
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! The nearest one on his side of the wall, when there is one
	protected int FindGoalNode(vector goal)
	{
		int best = -1;
		float bestDistance = 2.2;
		for (int x = -2; x <= 2; x++)
		{
			for (int z = -2; z <= 2; z++)
			{
				int node = GetNode(goal + Vector(x * CELL, 0, z * CELL), 1.2);
				if (node < 0)
					continue;

				float distance = vector.Distance(m_aNodes[node], goal);
				if (distance >= bestDistance || !IsLineClearButDoors(goal + "0 0.8 0", m_aNodes[node] + "0 0.8 0"))
					continue;

				best = node;
				bestDistance = distance;
			}
		}

		if (best < 0)
			return FindNearest(goal);

		return best;
	}

	//------------------------------------------------------------------------------------------------
	//! How far it is from everywhere to that place, on foot
	protected array<float> GetField(vector goal)
	{
		foreach (int i, vector known : m_aGoals)
		{
			if (vector.Distance(known, goal) < 0.3)
				return m_aFields[i];
		}

		int start = FindGoalNode(goal);
		if (start < 0)
			return null;

		// The way to the place beside it will do, but not to one behind the wall
		foreach (int f, array<float> other : m_aFields)
		{
			if (other[start] < 0.1 || (other[start] < 1.2 && vector.Distance(m_aGoals[f], goal) < 1.2))
				return other;
		}

		array<float> field = {};
		field.Resize(m_aNodes.Count());
		for (int n = 0; n < field.Count(); n++)
			field[n] = float.MAX;

		field[start] = 0;
		array<int> open = {start};
		int next;
		int measure = SLB_Perf.Start();
		while (next < open.Count() && next < 4 * NODES_MAX)
		{
			int node = open[next];
			next++;
			float here = field[node];
			array<float> costs = m_aCosts[node];
			foreach (int l, int link : m_aLinks[node])
			{
				float way = here + costs[l];
				if (way > field[link] - 0.05 || way > WAY_MAX)
					continue;

				field[link] = way;
				open.Insert(link);
			}
		}

		SLB_Perf.Stop("way field", measure);
		int goals = GOALS_MAX;
		if (m_House)
			goals = GOALS_MAX_HOUSE;

		if (m_aGoals.Count() >= goals)
		{
			m_aGoals.RemoveOrdered(0);
			m_aFields.RemoveOrdered(0);
		}

		m_aGoals.Insert(goal);
		m_aFields.Insert(field);
		return field;
	}

	//------------------------------------------------------------------------------------------------
	//! \return length of the way on foot, negative when there is none on this map
	float GetWay(vector from, vector goal)
	{
		if (!m_bDone)
			return -1;

		int node = FindNearest(from);
		array<float> field = GetField(goal);
		if (node < 0 || !field || field[node] == float.MAX)
			return -1;

		return field[node];
	}

	//------------------------------------------------------------------------------------------------
	//! Where this map and another one come nearest to each other: a hole in the walking data of the game
	//! \return how wide it is, negative when they do not come near
	float FindGap(notnull SLB_WalkMap other, out vector mine, out vector theirs)
	{
		float best = 9;
		foreach (vector a : m_aNodes)
		{
			foreach (vector b : other.m_aNodes)
			{
				float x = a[0] - b[0];
				if (x > 3 || x < -3)
					continue;

				float z = a[2] - b[2];
				float y = a[1] - b[1];
				float distance = x * x + z * z + y * y;
				if (distance >= best || !SLB_Utils.IsLineClear(a + "0 1 0", b + "0 1 0"))
					continue;

				best = distance;
				mine = a;
				theirs = b;
			}
		}

		if (best >= 9)
			return -1;

		return Math.Sqrt(best);
	}

	//------------------------------------------------------------------------------------------------
	//! For the log: where it stops on the way out
	string DescribeLowest(notnull IEntity house)
	{
		vector min, max;
		house.GetBounds(min, max);
		string text;
		float height = float.MAX;
		vector lowest;
		int outdoors;
		foreach (vector node : m_aNodes)
		{
			vector local = house.CoordToLocal(node);
			if (local[0] < min[0] || local[0] > max[0] || local[2] < min[2] || local[2] > max[2])
			{
				outdoors++;
				if (outdoors < 6)
					text += node.ToString() + " ";
			}

			if (node[1] >= height)
				continue;

			height = node[1];
			lowest = node;
		}

		return string.Format("%1, %2 beside the house: %3, ground there %4, local %5 to %6", lowest, outdoors, text, GetGame().GetWorld().GetSurfaceY(lowest[0], lowest[2]), min, max);
	}

	//------------------------------------------------------------------------------------------------
	//! Is there a way from in here to the ground outside of the house?
	bool LeadsOutside()
	{
		vector min, max;
		m_House.GetBounds(min, max);
		foreach (vector node : m_aNodes)
		{
			vector place = m_House.CoordToLocal(node);
			if (place[0] > min[0] - 2.2 && place[0] < max[0] + 2.2 && place[2] > min[2] - 2.2 && place[2] < max[2] + 2.2)
				continue;

			// Farther out than any balcony
			return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Flights of stairs, each one with the place at its top and the one at its foot
	void FindStairs(notnull array<vector> tops, notnull array<vector> feet)
	{
		foreach (int number, vector top : m_aNodes)
		{
			// Flat ground around him, and from here it goes down
			int down = GetLower(number, 0.3);
			if (down < 0 || GetHigher(number) >= 0 || !SLB_Utils.IsIndoors(top))
				continue;

			int foot = down;
			for (int step = 0; step < 14; step++)
			{
				int lower = GetLower(foot, 0.12);
				if (lower < 0)
					break;

				foot = lower;
			}

			vector end = m_aNodes[foot];
			if (top[1] - end[1] < 1.3 || vector.DistanceXZ(top, end) < 1.2)
				continue;

			bool known;
			foreach (int i, vector other : tops)
			{
				if (vector.Distance(other, top) < 1.3 && vector.Distance(feet[i], end) < 2)
					known = true;
			}

			if (known)
				continue;

			tops.Insert(top);
			feet.Insert(end);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! The steepest way down from there
	protected int GetLower(int node, float least)
	{
		int best = -1;
		float bestDrop = least;
		foreach (int link : m_aLinks[node])
		{
			float drop = m_aNodes[node][1] - m_aNodes[link][1];
			if (drop < bestDrop)
				continue;

			best = link;
			bestDrop = drop;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected int GetHigher(int node)
	{
		foreach (int link : m_aLinks[node])
		{
			if (m_aNodes[link][1] - m_aNodes[node][1] > 0.25)
				return link;
		}

		return -1;
	}

	int CountPlaces() { return m_aNodes.Count(); }

	//------------------------------------------------------------------------------------------------
	//! It reaches the rooms around that place on the same floor, so a hole in it is a real one
	bool IsWide(vector position)
	{
		int near;
		foreach (vector node : m_aNodes)
		{
			if (Math.AbsFloat(node[1] - position[1]) < 0.5 && vector.DistanceXZ(node, position) < 6 && SLB_Utils.IsIndoors(node))
				near++;

			if (near > 20)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Where one can really stand next to that place
	bool Snap(vector position, out vector ground)
	{
		int node = FindNearest(position);
		if (node < 0 || vector.DistanceXZ(m_aNodes[node], position) > 1.3)
			return false;

		ground = m_aNodes[node];
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Where could anybody walk in on him? Outwards from him along all ways: wherever it goes on out of his sight is an
	//! opening. Doors, corners, stairs and gaps all come out of that, nobody has to name them.
	void FindOpenings(vector from, vector eye, IEntity self, vector enemy, notnull array<ref SLB_WayIn> openings)
	{
		openings.Clear();
		if (!m_bDone)
			return;

		int start = FindNearest(from);
		if (start < 0)
			return;

		array<float> field;
		if (enemy != vector.Zero)
			field = GetField(enemy);

		array<int> open = {start};
		array<int> hidden = {0};		// So many steps out of his sight
		array<int> parents = {-1};
		array<float> ways = {0};
		map<int, bool> known = new map<int, bool>();
		known.Set(start, true);
		int next;
		while (next < open.Count() && next < OPENING_NODES)
		{
			int node = open[next];
			int depth = hidden[next];
			float way = ways[next];
			int index = next;
			next++;
			if (depth > 0)
			{
				// Two steps on, so that a table is no opening
				if (depth >= 3)
				{
					int last = parents[parents[parents[index]]];
					AddOpening(openings, m_aNodes[open[last]] + "0 1.25 0", m_aNodes[node], way, node, field);
					continue;
				}
			}

			if (way > OPENING_REACH)
				continue;

			array<float> costs = m_aCosts[node];
			foreach (int l, int link : m_aLinks[node])
			{
				if (known.Contains(link) || costs[l] > 5)
					continue;

				known.Set(link, true);
				int steps = 0;
				if (depth > 0 || !SLB_Utils.IsLineClear(eye, m_aNodes[link] + "0 1.25 0", self))
				{
					steps = depth + 1;
					if (depth > 0 && SLB_Utils.IsLineClear(eye, m_aNodes[link] + "0 1.25 0", self))
						steps = 0;
				}

				open.Insert(link);
				hidden.Insert(steps);
				parents.Insert(index);
				ways.Insert(way + costs[l]);
			}
		}
	}

	protected static const int OPENING_NODES = 140;
	protected static const float OPENING_REACH = 13;	//!< [m] on foot

	//------------------------------------------------------------------------------------------------
	protected void AddOpening(notnull array<ref SLB_WayIn> openings, vector place, vector beyond, float way, int node, array<float> field)
	{
		float enemy = -1;
		if (field && field[node] < float.MAX)
			enemy = field[node];

		foreach (SLB_WayIn other : openings)
		{
			if (vector.Distance(other.m_vPlace, place) > 1.7)
				continue;

			if (enemy >= 0 && (other.m_fEnemyWay < 0 || enemy < other.m_fEnemyWay))
			{
				other.m_fEnemyWay = enemy;
				other.m_vBeyond = beyond;
				other.m_vPlace = place;
			}

			return;
		}

		SLB_WayIn opening = new SLB_WayIn();
		opening.m_vPlace = place;
		opening.m_vBeyond = beyond;
		opening.m_fWay = way;
		opening.m_fEnemyWay = enemy;
		openings.Insert(opening);
	}

	//------------------------------------------------------------------------------------------------
	//! Places for a line of men who wait for something at the foot of the stairs, a door, anything: spread out along the
	//! floor, the nearest first, out of sight of the given eye as far as there is room.
	void FindQueue(vector from, vector eye, int count, float spacing, float reach, notnull array<vector> places)
	{
		places.Clear();
		int start = FindNearest(from);
		if (!m_bDone || start < 0)
			return;

		array<int> open = {start};
		array<float> ways = {0};
		map<int, bool> known = new map<int, bool>();
		known.Set(start, true);
		array<vector> seen = {};
		int looks;
		for (int next = 0; next < open.Count() && next < QUEUE_NODES && places.Count() < count; next++)
		{
			vector place = m_aNodes[open[next]];
			float way = ways[next];
			if (way >= 1 && looks < QUEUE_LOOKS && IsApart(place, places, spacing) && IsApart(place, seen, 0.7))
			{
				looks++;
				if (SLB_Utils.IsLineClear(eye, place + "0 1.3 0"))
					seen.Insert(place);
				else
					places.Insert(place);
			}

			array<float> costs = m_aCosts[open[next]];
			foreach (int l, int link : m_aLinks[open[next]])
			{
				if (known.Contains(link) || costs[l] > 5 || way + costs[l] > reach || Math.AbsFloat(m_aNodes[link][1] - from[1]) > 0.5)
					continue;

				known.Set(link, true);
				open.Insert(link);
				ways.Insert(way + costs[l]);
			}
		}

		// No room out of sight for all of them: the rest at least does not stand on top of each other
		foreach (vector other : seen)
		{
			if (places.Count() < count && IsApart(other, places, spacing))
				places.Insert(other);
		}
	}

	protected static const int QUEUE_NODES = 260;
	protected static const int QUEUE_LOOKS = 40;

	//------------------------------------------------------------------------------------------------
	protected bool IsApart(vector place, notnull array<vector> others, float distance)
	{
		foreach (vector other : others)
		{
			if (vector.Distance(place, other) < distance)
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! The way somebody at the goal would walk to him, chest high, the nearest points first
	bool GetWayTo(vector from, vector goal, notnull array<vector> points, int count)
	{
		points.Clear();
		if (!m_bDone)
			return false;

		int node = FindNearest(from);
		array<float> field = GetField(goal);
		if (node < 0 || !field || field[node] == float.MAX)
			return false;

		vector last = from;
		for (int step = 0; step < 200 && field[node] > 0.1 && points.Count() < count; step++)
		{
			int best = node;
			foreach (int link : m_aLinks[node])
			{
				if (field[link] < field[best])
					best = link;
			}

			if (best == node)
				break;

			node = best;
			if (vector.Distance(m_aNodes[node], last) < 1.1)
				continue;

			last = m_aNodes[node];
			points.Insert(last + "0 1.25 0");
		}

		return !points.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	//! The last spot on the way to the goal that can be seen from the eye
	bool FindDangerPoint(vector from, vector eye, vector goal, IEntity self, out vector point)
	{
		if (!m_bDone)
			return false;

		int node = FindNearest(from);
		array<float> field = GetField(goal);
		if (node < 0 || !field || field[node] == float.MAX)
			return false;

		bool found;
		int hidden;
		for (int step = 0; step < 200 && field[node] > 0.1; step++)
		{
			int best = node;
			foreach (int link : m_aLinks[node])
			{
				if (field[link] < field[best])
					best = link;
			}

			if (best == node)
				break;

			node = best;
			if (vector.DistanceXZ(m_aNodes[node], from) < 1.2)
				continue;

			vector place = m_aNodes[node] + "0 1.25 0";
			if (SLB_Utils.IsLineClear(eye, place, self))
			{
				point = place;
				found = true;
				hidden = 0;
				continue;
			}

			hidden++;
			if (hidden > 4)
				break;
		}

		return found;
	}
}
