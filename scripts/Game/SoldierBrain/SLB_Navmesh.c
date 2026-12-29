//! The game keeps the walking data in tiles and loads them when asked. Without the tile a house has no floor to stand on.
class SLB_Navmesh
{
	protected static const float STEP = 8;

	//------------------------------------------------------------------------------------------------
	//! Asks for everything around that place which is not there yet
	//! \return true when nothing is missing any more
	static bool Load(AIPathfindingComponent pathfinding, vector center, float radius)
	{
		if (!pathfinding)
			return false;

		NavmeshWorldComponent navmesh = pathfinding.GetNavmeshComponent();
		if (!navmesh)
			return true;

		bool ready = true;
		int steps = Math.Ceil(radius / STEP);
		for (int x = -steps; x <= steps; x++)
		{
			for (int z = -steps; z <= steps; z++)
			{
				vector place = center + Vector(x * STEP, 0, z * STEP);
				if (navmesh.IsTileLoaded(place))
					continue;

				if (navmesh.IsTileRequested(place) || navmesh.LoadTileIn(place))
					ready = false;
			}
		}

		return ready;
	}

	//------------------------------------------------------------------------------------------------
	static string Describe(AIPathfindingComponent pathfinding, vector place)
	{
		if (!pathfinding)
			return "no pathfinding";

		NavmeshWorldComponent navmesh = pathfinding.GetNavmeshComponent();
		if (!navmesh)
			return "no navmesh";

		return string.Format("loaded %1, valid %2, requested %3", navmesh.IsTileLoaded(place), navmesh.IsTileValid(place), navmesh.IsTileRequested(place));
	}
}
