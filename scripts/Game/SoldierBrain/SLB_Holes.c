//! A hole between the bars of a window: large enough for a grenade or a barrel, with or without its glass
class SLB_Hole : Managed
{
	vector m_vPosition;
	vector m_vOutward;
}

//! The holes of one house, found once from its panes. A pane which breaks later leaves its hole.
class SLB_Holes : Managed
{
	ref array<ref SLB_Hole> m_aHoles = {};

	protected int m_iPanes;

	protected static ref map<IEntity, ref SLB_Holes> s_mHouses = new map<IEntity, ref SLB_Holes>();
	protected static const float CLEAR = 0.14;		//!< Around a grenade [m]
	protected static const int HOLES_MAX = 80;

	//------------------------------------------------------------------------------------------------
	static SLB_Holes Get(SLB_PostSet house)
	{
		if (!house || !house.m_Entity || !house.m_bReady)
			return null;

		SLB_Holes known = s_mHouses.Get(house.m_Entity);
		if (known)
			return known;

		known = new SLB_Holes();
		s_mHouses.Set(house.m_Entity, known);
		known.Find(house.m_Entity);
		if (known.m_aHoles.IsEmpty())
			known.FindAtPosts(house);

		return known;
	}

	//------------------------------------------------------------------------------------------------
	protected void Find(notnull IEntity house)
	{
		vector min, max;
		house.GetWorldBounds(min, max);
		GetGame().GetWorld().QueryEntitiesBySphere((min + max) * 0.5, vector.Distance(min, max) * 0.5, OnEntity, null, EQueryEntitiesFlags.ALL);
		SLB_Debug.Say(string.Format("[SLB HOLES] %1 panes, %2 holes in the house at %3", m_iPanes, m_aHoles.Count(), house.GetOrigin()));
	}

	//------------------------------------------------------------------------------------------------
	//! A house without panes: its windows stand open
	protected void FindAtPosts(notnull SLB_PostSet house)
	{
		foreach (SLB_Post post : house.m_aPosts)
		{
			vector right = SLB_Utils.RightOf(post.m_vDirection);
			foreach (float height : HEIGHTS)
			{
				vector point = post.m_vPosition + post.m_vDirection * 0.6 + Vector(0, height, 0);
				if (!IsWideEnough(point, post.m_vDirection, right))
					continue;

				SLB_Hole hole = new SLB_Hole();
				hole.m_vPosition = point;
				hole.m_vOutward = post.m_vDirection;
				m_aHoles.Insert(hole);
				break;
			}
		}

		SLB_Debug.Say(string.Format("[SLB HOLES] no panes, %1 open windows and doors of %2", m_aHoles.Count(), house.m_aPosts.Count()));
	}

	protected static const ref array<float> HEIGHTS = {1.4, 1.6, 1.2};

	//------------------------------------------------------------------------------------------------
	protected bool OnEntity(IEntity entity)
	{
		if (!entity.GetVObject() || m_aHoles.Count() >= HOLES_MAX)
			return true;

		string name = FilePath.StripPath(entity.GetVObject().GetResourceName());
		name.ToLower();
		if (!name.Contains("glas"))
			return true;

		m_iPanes++;
		vector min, max;
		vector mat[4];
		entity.GetBounds(min, max);
		entity.GetWorldTransform(mat);
		vector size = max - min;
		int thin = 0;
		if (size[1] < size[thin])
			thin = 1;

		if (size[2] < size[thin])
			thin = 2;

		vector normal = mat[thin];
		if (Math.AbsFloat(normal[1]) > 0.4)
			return true;

		normal[1] = 0;
		normal.Normalize();
		float width, height;
		for (int axis = 0; axis < 3; axis++)
		{
			if (axis == thin)
				continue;

			vector along = mat[axis];
			if (Math.AbsFloat(along[1]) > 0.7)
				height = size[axis];
			else
				width = size[axis];
		}

		vector center = entity.CoordToParent((min + max) * 0.5);
		bool front = SLB_Utils.IsIndoors(center + normal * 1.1 - "0 1.3 0");
		bool back = SLB_Utils.IsIndoors(center - normal * 1.1 - "0 1.3 0");
		if (front == back)
			return true;

		if (front)
			normal = -normal;

		vector right = SLB_Utils.RightOf(normal);
		for (int u = -1; u <= 1; u++)
		{
			for (int v = -1; v <= 1; v++)
			{
				vector point = center + right * (0.25 * u * width) + vector.Up * (0.25 * v * height);
				if (!IsWideEnough(point, normal, right))
					continue;

				bool near;
				foreach (SLB_Hole other : m_aHoles)
				{
					if (vector.Distance(other.m_vPosition, point) < 0.25)
						near = true;
				}

				if (near)
					continue;

				SLB_Hole hole = new SLB_Hole();
				hole.m_vPosition = point;
				hole.m_vOutward = normal;
				m_aHoles.Insert(hole);
			}
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsWideEnough(vector point, vector normal, vector right)
	{
		array<vector> offsets = {vector.Zero, right * CLEAR, -right * CLEAR, vector.Up * CLEAR, -vector.Up * CLEAR};
		foreach (vector offset : offsets)
		{
			if (!SLB_Utils.IsLineClear(point + offset - normal * 0.45, point + offset + normal * 0.45))
				return false;
		}

		return true;
	}
}
