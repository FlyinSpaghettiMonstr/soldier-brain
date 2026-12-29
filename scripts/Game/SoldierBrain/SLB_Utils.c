//! One place about which somebody has asked whether it is inside a house
class SLB_IndoorSpot : Managed
{
	vector m_vPosition;
	float m_fKnown_ms;
	bool m_bIndoors;
}

class SLB_Utils
{
	static const float EYE_HEIGHT_PRONE = 0.35;
	static const float EYE_HEIGHT_CROUCH = 1.19;	//!< Measured, the top of the helmet is about 13 cm above that
	static const float INDOORS_WALL_DISTANCE = 12;
	static const int INDOORS_WALLS = 6;
	protected static const float BARE_GROUND_HEIGHT = 0.15;
	static const float EYE_HEIGHT_STAND = 1.6;

	protected static const int MAX_GLASS_PANES = 3;
	protected static const float GRAVITY = 9.81;
	protected static const float THROW_SPEED_MAX = 24;	//!< What an arm can do [m/s]
	protected static const float THROW_DRAG = 0.026;	//!< Measured with the flight of the M67 [1/m]
	protected static const float THROW_TIME_MAX = 3.5;
	protected static const float THROW_STEP = 0.07;
	protected static const int THROW_STEPS_PER_TRACE = 3;
	protected static const int THROW_TRIES = 6;
	protected static const float THROW_SPEED_MIN = 3;
	protected static const float DIRECT_DISTANCE = 12;
	protected static ref array<float> s_aThrowAngles;
	protected static ref array<float> s_aDirectAngles;
	protected static ref array<float> s_aDownAngles;
	static bool s_bThroughGlass;	//!< Only while somebody looks for a place to throw from
	protected static const float GRENADE_CLEARANCE = 0.16;

	// Cost of the traces, only for the debug log
	protected static int s_iTraces;

	//------------------------------------------------------------------------------------------------
	static float GetTime()
	{
		return GetGame().GetWorld().GetWorldTime();
	}

	//------------------------------------------------------------------------------------------------
	//! Every trace of this mod goes through here, so that its cost can be measured and limited
	static float Trace(notnull TraceParam trace)
	{
		s_iTraces++;
		return GetGame().GetWorld().TraceMove(trace, null);
	}

	//------------------------------------------------------------------------------------------------
	//! Only ever goes up. Take the difference to see what something has cost.
	static int GetTraceCount()
	{
		return s_iTraces;
	}

	//------------------------------------------------------------------------------------------------
	static float GetEyeHeight(ECharacterStance stance)
	{
		if (stance == ECharacterStance.PRONE)
			return EYE_HEIGHT_PRONE;

		if (stance == ECharacterStance.CROUCH)
			return EYE_HEIGHT_CROUCH;

		return EYE_HEIGHT_STAND;
	}

	//------------------------------------------------------------------------------------------------
	//! The panes of the houses are entities of their own, and most of them have no material in the trace
	static bool IsGlass(notnull TraceParam trace)
	{
		string name = trace.TraceMaterial;
		name.ToLower();
		if (name.Contains("glass"))
			return true;

		// Frame and pane in one object: only the material tells them apart
		if (trace.SurfaceProps)
		{
			string material = trace.SurfaceProps.GetName();
			material.ToLower();
			if (material.Contains("glass"))
				return true;
		}

		if (!trace.TraceEnt || !trace.TraceEnt.GetVObject())
			return false;

		name = FilePath.StripPath(trace.TraceEnt.GetVObject().GetResourceName());
		name.ToLower();
		return name.Contains("glas") || name.StartsWith("plantroom") || name.StartsWith("curtain");
	}

	//------------------------------------------------------------------------------------------------
	//! Would a bullet get from one point to the other? Window glass does not count.
	static bool IsLineClear(vector from, vector to, IEntity exclude = null)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.Exclude = exclude;

		for (int i = 0; i < MAX_GLASS_PANES; i++)
		{
			float fraction = Trace(trace);
			if (fraction >= 1)
				return true;

			if (!IsGlass(trace))
				return false;

			vector direction = vector.Direction(trace.Start, trace.End).Normalized();
			vector next = vector.Lerp(trace.Start, trace.End, fraction) + direction * 0.1;
			if (vector.Distance(next, trace.End) < 0.2)
				return true;

			trace.Start = next;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! He himself, what he carries, or the grenade which has just left his hand
	protected static bool IsPartOf(IEntity entity, IEntity thrower)
	{
		if (!entity)
			return false;

		return entity == s_ThrownGrenade || (thrower && entity.GetRootParent() == thrower);
	}

	//------------------------------------------------------------------------------------------------
	//! Would a thrown grenade get there without hitting a frame, a wall, furniture, glass or a friend?
	static bool IsThrowClear(vector from, vector to, IEntity thrower)
	{
		vector velocity;
		return FindThrow(from, to, thrower, velocity);
	}

	//------------------------------------------------------------------------------------------------
	protected static const float INDOOR_ARC_MAX = 2;

	//! A throw which reaches the place. Straight and fast into a room, where the walls stop it, or at somebody near.
	//! Everywhere else a lob: the steeper it comes down, the less it rolls.
	static bool FindThrow(vector from, vector to, IEntity thrower, out vector velocity)
	{
		if (!s_aThrowAngles)
		{
			s_aThrowAngles = {45, 32, 57, 20, 68, 10, 0, 76, 82};
			s_aDirectAngles = {10, 5, 20, 0, 32, 45, 57, 68, 76};
			s_aDownAngles = {-15, 0, -28, 10, 20};
		}

		vector direction = DirectionXZ(from, to);
		float distance = vector.DistanceXZ(from, to);
		if (distance < 1)
			return false;

		array<float> angles = s_aThrowAngles;
		if ((distance < DIRECT_DISTANCE || IsIndoors(to)) && IsLineClear(from, to, thrower))
			angles = s_aDirectAngles;

		// Down a flight of stairs there is a ceiling right above
		if (from[1] - to[1] > 2.5 && distance < 9 && IsIndoors(to))
			angles = s_aDownAngles;

		// Up to another floor: a miss comes back down on them
		bool high = to[1] - from[1] > UPSTAIRS;
		if (high && !HasLanding(to, direction))
			return false;

		vector second;
		bool hasSecond;
		foreach (float angle : angles)
		{
			// Nearly straight up it falls on his own head, or over the roof
			if (to[1] - from[1] > 2.5 && angle > 70)
				continue;

			vector unit = direction * Math.Cos(angle * Math.DEG2RAD) + vector.Up * Math.Sin(angle * Math.DEG2RAD);
			float speed = FindThrowSpeed(unit, distance, to[1] - from[1]);
			if (speed <= 0)
				continue;

			velocity = unit * speed;

			// Into a house it goes through an opening and never over the roof
			float top = from[1] + Math.Max(velocity[1], 0) * velocity[1] / (2 * GRAVITY);
			if (top > Math.Max(from[1], to[1]) + INDOOR_ARC_MAX && IsIndoors(to))
				continue;

			if (!IsArcClear(from, velocity, distance, thrower))
				continue;

			// Bullets go through things a grenade bounces off, like a railing. With a pane still in there it would always hit.
			if (s_bThroughGlass || IsArcClear(from, velocity, distance, thrower, true))
				return true;

			s_iHiddenHits++;
			if (!hasSecond)
			{
				hasSecond = true;
				second = velocity;
			}
		}

		// On his own floor or down the stairs most of them got there all the same, up the stairs they came back
		if (!hasSecond || high)
			return false;

		velocity = second;
		return true;
	}

	static int s_iHiddenHits;				//!< For tests: arcs free for a bullet but not for a grenade
	static IEntity s_ThrownGrenade;			//!< Has just left the hand, not in its own way
	protected static const float UPSTAIRS = 1.2;		//!< Above the hand [m]
	protected static const float GRENADE_RADIUS = 0.05;

	//------------------------------------------------------------------------------------------------
	//! Is there a floor where it comes down, and a step further on? Otherwise it falls back out of the house.
	protected static bool HasLanding(vector place, vector direction)
	{
		if (IsLineClear(place, place - "0 1.3 0"))
			return false;

		vector further = place + direction * 0.9;
		return !IsLineClear(place, further) || !IsLineClear(further, further - "0 1.3 0");
	}

	//------------------------------------------------------------------------------------------------
	//! Walls close on both sides and free in front or behind: a doorway, or right before one
	//! \param[out] center middle of it
	//! \param[out] axis the way through
	static float s_fDoorHalf;	//!< Half the width of the one found last

	static bool FindDoorway(vector position, IEntity self, out vector center, out vector axis)
	{
		// Walls are thin: with bigger steps the frame is missed
		for (int step = 0; step < 25; step++)
		{
			vector place = position;
			if (step > 0)
				place = position + RotateY(vector.Forward, 45 * step) * (0.3 * (1 + (step - 1) / 8));

			vector chest = place + "0 1.1 0";
			if (step > 0 && !IsLineClear(position + "0 1.1 0", chest, self))
				continue;

			for (int turn = 0; turn < 4; turn++)
			{
				vector through = RotateY(vector.Forward, 45 * turn);
				vector right = RightOf(through);
				if (IsLineClear(chest, chest + right * 0.8, self) || IsLineClear(chest, chest - right * 0.8, self))
					continue;

				if (!IsLineClear(chest - through * 1.2, chest + through * 1.2, self))
					continue;

				// A window is open at the height of the chest as well, but nobody walks through it
				if (!IsLineClear(place + "0 0.45 0" - through * 1.2, place + "0 0.45 0" + through * 1.2, self))
					continue;

				// A hallway goes on like that, a doorway opens up
				bool wide = IsLineClear(chest + through * 1.2, chest + through * 1.2 + right * 1.2, self) || IsLineClear(chest + through * 1.2, chest + through * 1.2 - right * 1.2, self);
				if (!wide)
					wide = IsLineClear(chest - through * 1.2, chest - through * 1.2 + right * 1.2, self) || IsLineClear(chest - through * 1.2, chest - through * 1.2 - right * 1.2, self);

				if (!wide)
					continue;

				float toRight = GetClearDistance(chest, right, 1);
				float toLeft = GetClearDistance(chest, -right, 1);
				center = place + right * (0.5 * (toRight - toLeft));
				axis = through;
				s_fDoorHalf = 0.5 * (toRight + toLeft);
				return true;
			}
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! The air slows a grenade down a lot, so the speed is tried out
	//! \return 0 when no arm can do it
	protected static float FindThrowSpeed(vector unit, float distance, float height)
	{
		float cosine = Vector(unit[0], 0, unit[2]).Length();
		float drop = 2 * cosine * (distance * unit[1] - height * cosine);
		if (drop < 0.05)
			return 0;

		float speed = 1.1 * Math.Sqrt(GRAVITY * distance * distance / drop);
		for (int i = 0; i < THROW_TRIES; i++)
		{
			if (speed > THROW_SPEED_MAX || speed < THROW_SPEED_MIN)
				return 0;

			float range = GetThrowRange(cosine * speed, unit[1] * speed, height);
			if (range <= 0)
			{
				speed *= 1.15;
				continue;
			}

			if (Math.AbsFloat(range - distance) < 0.02 * distance)
				return speed;

			speed *= Math.Pow(distance / range, 0.6);
		}

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! How far it is when it comes down to this height, 0 when it never gets up there or takes longer than the fuse
	protected static float GetThrowRange(float forward, float up, float height)
	{
		float x, y;
		for (float time = 0; time < THROW_TIME_MAX; time += THROW_STEP)
		{
			float drag = 1 - THROW_DRAG * Math.Sqrt(forward * forward + up * up) * THROW_STEP;
			float nextUp = up * drag - GRAVITY * THROW_STEP;
			float nextForward = forward * drag;
			float stepX = 0.5 * (forward + nextForward) * THROW_STEP;
			float stepY = 0.5 * (up + nextUp) * THROW_STEP;
			if (stepY < 0 && y + stepY <= height)
			{
				if (y < height)
					return 0;

				return x + stepX * (y - height) / -stepY;
			}

			x += stepX;
			y += stepY;
			forward = nextForward;
			up = nextUp;
		}

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! \param asGrenade what stops a grenade, and not what stops a bullet
	protected static bool IsArcClear(vector from, vector velocity, float distance, IEntity thrower, bool asGrenade = false)
	{
		TraceSphere trace = new TraceSphere();
		trace.Radius = GRENADE_CLEARANCE;
		if (asGrenade)
		{
			trace.Radius = GRENADE_RADIUS;
			trace.LayerMask = EPhysicsLayerPresets.Projectile;
		}
		else
		{
			trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		}

		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.Exclude = thrower;
		vector position = from;
		vector previous = from;
		int steps;
		for (float time = 0; time < THROW_TIME_MAX; time += THROW_STEP)
		{
			vector next = velocity * (1 - THROW_DRAG * velocity.Length() * THROW_STEP) - vector.Up * (GRAVITY * THROW_STEP);
			vector end = position + (velocity + next) * (0.5 * THROW_STEP);
			float reached = vector.DistanceXZ(from, end);
			bool last = reached >= distance;
			if (last)
				end = vector.Lerp(position, end, Math.Clamp((distance - vector.DistanceXZ(from, position)) / Math.Max(vector.DistanceXZ(position, end), 0.01), 0, 1));

			position = end;
			velocity = next;
			steps++;
			if (!last && steps < THROW_STEPS_PER_TRACE)
				continue;

			steps = 0;
			trace.Start = previous;
			trace.End = position;
			if (Trace(trace) < 1 && !(asGrenade && IsPartOf(trace.TraceEnt, thrower)))
			{
				if (!s_bThroughGlass)
					return false;

				// A pane he shoots away first. What comes right behind it, a bar or a wall, still counts.
				if (!IsGlass(trace) || !IsLineClear(previous, position, thrower))
					return false;
			}

			if (last)
				return true;

			previous = position;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! A real wall between a grenade and a man, at every height. A step or a friend is none.
	static bool IsWallBetween(vector grenade, vector feet, IEntity ignore)
	{
		for (float height = 0.6; height < 1.7; height += 0.5)
		{
			TraceParam trace = new TraceParam();
			trace.Start = grenade + "0 0.3 0";
			trace.End = feet + Vector(0, height, 0);
			trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
			trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
			trace.Exclude = ignore;
			if (Trace(trace) >= 1 || ChimeraCharacter.Cast(trace.TraceEnt))
				return false;

			if (IsGlass(trace))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! For the log: the first thing of any kind, also what bullets go through
	static string FindAnythingBetween(vector from, vector to, IEntity exclude)
	{
		TraceSphere trace = new TraceSphere();
		trace.Radius = 0.06;
		trace.Start = from;
		trace.End = to;
		trace.LayerMask = -1;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.Exclude = exclude;
		float fraction = Trace(trace);
		if (fraction >= 1)
			return "nothing";

		string name = "ground";
		if (trace.TraceEnt)
		{
			name = trace.TraceEnt.ClassName();
			if (trace.TraceEnt.GetVObject())
				name += " [" + FilePath.StripPath(trace.TraceEnt.GetVObject().GetResourceName()) + "]";

			// Do bullets stop there as well?
			vector hit = vector.Lerp(from, to, fraction);
			vector ahead = vector.Direction(from, to).Normalized() * 0.15;
			TraceParam bullet = new TraceParam();
			bullet.Start = hit - ahead;
			bullet.End = hit + ahead;
			bullet.TargetLayers = EPhysicsLayerDefs.FireGeometry;
			bullet.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
			bullet.Exclude = exclude;
			name += string.Format(" bullet %1 '%2'", Trace(bullet), bullet.TraceMaterial);
			if (bullet.SurfaceProps)
				name += string.Format(" surface '%1' %2 %3", bullet.SurfaceProps.GetName(), bullet.SurfaceProps.GetClassName(), bullet.ColliderName);

			if (trace.TraceEnt.GetPrefabData())
				name += " " + FilePath.StripPath(trace.TraceEnt.GetPrefabData().GetPrefabName());
		}

		return string.Format("%1 after %2 m, %3", name, fraction * vector.Distance(from, to), trace.TraceMaterial);
	}

	//------------------------------------------------------------------------------------------------
	//! How far a bullet flies in this direction, at most the given distance
	static float GetClearDistance(vector from, vector direction, float distance, IEntity exclude = null)
	{
		TraceParam trace = new TraceParam();
		trace.Exclude = exclude;
		trace.Start = from;
		trace.End = from + direction * distance;
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		return distance * Trace(trace);
	}

	//------------------------------------------------------------------------------------------------
	//! A roof above and a building around it. Houses do not walk away: one answer serves everybody who asks about
	//! the same 25 centimetres for a while.
	static bool IsIndoors(vector position)
	{
		BaseWorld world = GetGame().GetWorld();
		float time = world.GetWorldTime();

		// The clock starts again with every game, and these outlive it
		if (world != s_IndoorWorld || time < s_fIndoorLast_ms || s_mIndoors.Count() >= INDOOR_SPOTS_MAX)
		{
			s_IndoorWorld = world;
			s_mIndoors.Clear();
		}

		s_fIndoorLast_ms = time;
		int x = Math.Floor(position[0] / INDOOR_CELL);
		int y = Math.Floor(position[1] / INDOOR_CELL);
		int z = Math.Floor(position[2] / INDOOR_CELL);
		int key = (x & 2047) + (z & 2047) * 2048 + (y & 255) * 4194304;
		SLB_IndoorSpot spot = s_mIndoors.Get(key);
		if (spot && time - spot.m_fKnown_ms < INDOOR_KEEP_MS && vector.Distance(spot.m_vPosition, position) < 2 * INDOOR_CELL)
			return spot.m_bIndoors;

		if (!spot)
		{
			spot = new SLB_IndoorSpot();
			s_mIndoors.Set(key, spot);
		}

		spot.m_vPosition = position;
		spot.m_fKnown_ms = time;
		spot.m_bIndoors = LookIndoors(position);
		return spot.m_bIndoors;
	}

	protected static ref map<int, ref SLB_IndoorSpot> s_mIndoors = new map<int, ref SLB_IndoorSpot>();
	protected static BaseWorld s_IndoorWorld;
	protected static float s_fIndoorLast_ms;
	protected static const float INDOOR_CELL = 0.25;
	protected static const float INDOOR_KEEP_MS = 5000;
	protected static const int INDOOR_SPOTS_MAX = 4000;

	//------------------------------------------------------------------------------------------------
	protected static bool LookIndoors(vector position)
	{
		// Above his own head
		if (IsLineClear(position + "0 1.95 0", position + "0 7 0"))
			return false;

		// Walls around him, at the height above doors and windows: glass breaks in the first seconds of a fight
		vector eye = position + "0 2.1 0";
		int walls;
		int needed = INDOORS_WALLS;

		// Houses have a floor. Bare ground under a roof is a porch, unless it is closed all around.
		if (position[1] - GetGame().GetWorld().GetSurfaceY(position[0], position[2]) < BARE_GROUND_HEIGHT)
			needed = 8;

		for (int i = 0; i < 8; i++)
		{
			if (GetClearDistance(eye, RotateY(vector.Forward, 45 * i), INDOORS_WALL_DISTANCE) < INDOORS_WALL_DISTANCE)
				walls++;

			if (walls >= needed)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Height of the first surface below the start position, or the end height when there is none
	static float FindSurfaceBelow(vector start, float endY)
	{
		TraceParam trace = new TraceParam();
		trace.Start = start;
		trace.End = Vector(start[0], endY, start[2]);
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		float fraction = Trace(trace);
		return Math.Lerp(start[1], endY, fraction);
	}

	//------------------------------------------------------------------------------------------------
	//! Over how much of the world around somebody could see him from far away: windows of a stairwell, an open side
	//! \param enough from so many on nobody wants to know how many there are
	static int CountFarViews(vector eye, float far = 14, float enough = 1000)
	{
		int count;
		for (int i = 0; i < 12; i++)
		{
			vector flat = RotateY(vector.Forward, 30 * i);
			for (int down = 0; down < 3; down++)
			{
				vector direction = flat;
				direction[1] = -0.25 * down;
				if (GetClearDistance(eye, direction.Normalized(), far) < far - 0.1)
					continue;

				count++;
				if (count >= enough)
					return count;
			}
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	//! What he would stand on there. In towns the pavement lies up to a few metres above the bare terrain.
	static vector SnapToGround(vector pos)
	{
		float terrain = GetGame().GetWorld().GetSurfaceY(pos[0], pos[2]);
		vector start = pos;
		start[1] = Math.Max(pos[1] + 0.5, terrain + 1.5);
		pos[1] = Math.Max(terrain, FindSurfaceBelow(start, terrain - 0.1));
		return pos;
	}

	//------------------------------------------------------------------------------------------------
	static vector DirectionXZ(vector from, vector to)
	{
		vector direction = to - from;
		direction[1] = 0;
		if (direction.LengthSq() < 0.0001)
			return vector.Forward;

		return direction.Normalized();
	}

	//------------------------------------------------------------------------------------------------
	static vector RightOf(vector direction)
	{
		return Vector(direction[2], 0, -direction[0]);
	}

	//------------------------------------------------------------------------------------------------
	static vector RotateY(vector direction, float degrees)
	{
		float s = Math.Sin(degrees * Math.DEG2RAD);
		float c = Math.Cos(degrees * Math.DEG2RAD);
		return Vector(direction[0] * c + direction[2] * s, direction[1], direction[2] * c - direction[0] * s);
	}

	//------------------------------------------------------------------------------------------------
	//! Standing there, and not one floor below it
	static bool IsAt(vector position, vector place, float tolerance)
	{
		return Math.AbsFloat(position[1] - place[1]) < 1.2 && vector.DistanceXZ(position, place) < tolerance;
	}

	//------------------------------------------------------------------------------------------------
	static bool IsAlive(IEntity entity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (!character || !character.GetCharacterController())
			return false;

		return character.GetCharacterController().GetLifeState() == ECharacterLifeState.ALIVE;
	}
}
