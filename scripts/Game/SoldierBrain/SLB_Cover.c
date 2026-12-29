//! What a soldier knows about the thing he hides behind: does it stop this enemy, how high is it, and where can he look past it?
//! Everything he does in cover follows from this. Without an edge there is nothing to lean around.
class SLB_Cover : Managed
{
	vector m_vPosition;
	vector m_vThreat;				//!< The place it protects from
	ECharacterStance m_eHide;		//!< The highest stance which cannot be seen from there
	bool m_bLeft;
	bool m_bRight;
	ECharacterStance m_eSideStance;	//!< For a look around the side
	bool m_bOver;
	ECharacterStance m_eOverStance;	//!< For a look over the top
	float m_fScore;
	string m_sObject;

	static const float LEAN_REACH = 0.45;		//!< How far the head comes out
	static const float ENEMY_EYE = 1.5;
	static const float ENEMY_CHEST = 1.2;
	protected static const float NEAR = 1.8;		//!< Further away it is somebody else's cover
	protected static const float SHOULDER = 0.17;
	protected static const float SHOULDER_WIDE = 0.32;
	protected static const float NARROW_PENALTY = 1.5;
	protected static const float THIN_PENALTY = 2;
	protected static const float THIN = 0.12;		//!< [m]
	protected static const float VIEW_PART = 0.92;
	protected static const float VIEW_MAX = 80;
	protected static const float EDGE_STEP = 0.3;
	protected static const float EDGE_MAX = 3;
	protected static const float EDGE_INSET = 0.3;
	protected static const float EDGE_INSET_NEAR = 0.15;

	//------------------------------------------------------------------------------------------------
	bool HasExit()
	{
		return m_bLeft || m_bRight || m_bOver;
	}

	//------------------------------------------------------------------------------------------------
	//! -1 left, 1 right, 0 over the top
	bool HasSide(int side)
	{
		if (side < 0)
			return m_bLeft;

		if (side > 0)
			return m_bRight;

		return m_bOver;
	}

	//------------------------------------------------------------------------------------------------
	ECharacterStance GetStance(int side)
	{
		if (side == 0)
			return m_eOverStance;

		return m_eSideStance;
	}

	//------------------------------------------------------------------------------------------------
	string Describe()
	{
		string text = m_sObject + ", hidden " + typename.EnumToString(ECharacterStance, m_eHide) + ", can look";
		if (m_bLeft)
			text += " left";

		if (m_bRight)
			text += " right";

		if (m_bOver)
			text += " over";

		if (!HasExit())
			text += " nowhere";

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! Null when nothing there protects from this enemy
	static SLB_Cover Judge(vector position, vector threat, IEntity soldier)
	{
		// Something right in front of him, and not a friend
		vector direction = SLB_Utils.DirectionXZ(position, threat);
		TraceParam trace = new TraceParam();
		trace.Start = position + "0 0.55 0";
		trace.End = trace.Start + direction * NEAR;
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.Exclude = soldier;
		if (SLB_Utils.Trace(trace) >= 1)
			return null;

		// A man is no cover, and neither is the vest he wears
		if (trace.TraceEnt && (ChimeraCharacter.Cast(trace.TraceEnt) || ChimeraCharacter.Cast(trace.TraceEnt.GetRootParent())))
			return null;

		vector enemyEye = threat + Vector(0, ENEMY_EYE, 0);
		// Nobody stops on the centimetre: wide enough to be a little off, or only a trunk
		float shoulder = SHOULDER_WIDE;
		if (!IsHidden(enemyEye, position, 0.4, direction, soldier, shoulder))
		{
			shoulder = SHOULDER;
			if (!IsHidden(enemyEye, position, 0.4, direction, soldier, shoulder))
				return null;
		}

		SLB_Cover cover = new SLB_Cover();
		cover.m_vPosition = position;
		cover.m_vThreat = threat;
		cover.m_sObject = "ground";
		if (trace.TraceEnt)
		{
			cover.m_sObject = trace.TraceEnt.ClassName();
			EntityPrefabData prefab = trace.TraceEnt.GetPrefabData();
			if (prefab && prefab.GetPrefabName() != "")
				cover.m_sObject = FilePath.StripExtension(FilePath.StripPath(prefab.GetPrefabName()));
		}

		// Bullets and looks go through a net
		if (cover.m_sObject.Contains("NetFence") || cover.m_sObject.Contains("PoleFence") || cover.m_sObject.Contains("Wire"))
			return null;

		bool thin = IsThinWood(position + "0 0.55 0", direction, soldier);
		cover.m_eHide = ECharacterStance.PRONE;
		cover.m_fScore = 0.5;
		if (IsHidden(enemyEye, position, 0.95, direction, soldier, shoulder))
		{
			cover.m_eHide = ECharacterStance.CROUCH;
			cover.m_fScore = 3;
			if (IsHidden(enemyEye, position, 1.6, direction, soldier, shoulder))
				cover.m_eHide = ECharacterStance.STAND;
		}

		// Something far away is in the line, but what he crouches behind would not stop a bullet
		vector low = position + "0 0.8 0";
		if (cover.m_eHide == ECharacterStance.PRONE)
			low = position + "0 0.35 0";

		vector near = low + (enemyEye - low).Normalized() * 2.5;
		if (SLB_Utils.IsLineClear(low, near, soldier))
			cover.m_fScore = Math.Min(cover.m_fScore, 1);

		cover.FindExits(soldier);
		if (cover.HasExit())
		{
			// Flat on the ground he only gets out of the way
			if (cover.m_eHide == ECharacterStance.PRONE)
				cover.m_fScore += 1;
			else
				cover.m_fScore += 3;
		}

		// More than one way out means that nobody can wait for his head
		if ((cover.m_bLeft && cover.m_bRight) || (cover.m_bOver && (cover.m_bLeft || cover.m_bRight)))
			cover.m_fScore += 0.7;

		if (shoulder < SHOULDER_WIDE)
			cover.m_fScore -= NARROW_PENALTY;

		// Better than nothing, but anything solid a few steps on is worth the way
		if (thin)
		{
			cover.m_fScore -= THIN_PENALTY;
			cover.m_sObject += " (only planks)";
		}

		return cover;
	}

	//------------------------------------------------------------------------------------------------
	//! A plank fence hides him, but the bullets go through. A trunk or a wall is thicker.
	protected static bool IsThinWood(vector from, vector direction, IEntity soldier)
	{
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = from + direction * NEAR;
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.Exclude = soldier;
		float fraction = SLB_Utils.Trace(trace);
		if (fraction >= 1 || !trace.SurfaceProps)
			return false;

		string material = trace.SurfaceProps.GetName();
		material.ToLower();
		if (!material.Contains("wood") && !material.Contains("plank"))
			return false;

		vector front = from + direction * (fraction * NEAR);
		trace.Start = front + direction * 0.6;
		trace.End = front;
		fraction = SLB_Utils.Trace(trace);
		return fraction < 1 && 0.6 * (1 - fraction) < THIN;
	}

	//------------------------------------------------------------------------------------------------
	//! For somebody who is already there: an elbow which sticks out is no reason to run
	static bool StillHides(vector position, vector threat, IEntity soldier, ECharacterStance stance)
	{
		vector enemyEye = threat + Vector(0, ENEMY_EYE, 0);
		if (stance == ECharacterStance.PRONE)
			return !SLB_Utils.IsLineClear(enemyEye, position + "0 0.3 0", soldier);

		if (SLB_Utils.IsLineClear(enemyEye, position + "0 0.4 0", soldier) || SLB_Utils.IsLineClear(enemyEye, position + "0 0.8 0", soldier))
			return false;

		return stance != ECharacterStance.STAND || !SLB_Utils.IsLineClear(enemyEye, position + "0 1.3 0", soldier);
	}

	//------------------------------------------------------------------------------------------------
	//! Both shoulders, a pole does not hide anybody
	protected static bool IsHidden(vector enemyEye, vector position, float height, vector direction, IEntity soldier, float width)
	{
		vector middle = position + Vector(0, height, 0);
		if (SLB_Utils.IsLineClear(enemyEye, middle, soldier))
			return false;

		vector shoulder = SLB_Utils.RightOf(direction) * width;
		return !SLB_Utils.IsLineClear(enemyEye, middle + shoulder, soldier) && !SLB_Utils.IsLineClear(enemyEye, middle - shoulder, soldier);
	}

	//------------------------------------------------------------------------------------------------
	protected void FindExits(IEntity soldier)
	{
		if (m_eHide == ECharacterStance.PRONE)
		{
			m_eSideStance = ECharacterStance.CROUCH;
			m_eOverStance = ECharacterStance.CROUCH;
			m_bOver = SeesFrom(SLB_Utils.EYE_HEIGHT_CROUCH, 0, soldier);
			return;
		}

		m_eOverStance = ECharacterStance.STAND;
		m_bOver = m_eHide == ECharacterStance.CROUCH && SeesFrom(SLB_Utils.EYE_HEIGHT_STAND, 0, soldier);
		m_eSideStance = ECharacterStance.CROUCH;
		if (m_eHide == ECharacterStance.STAND)
			m_eSideStance = ECharacterStance.STAND;

		m_bLeft = SeesFrom(SLB_Utils.GetEyeHeight(m_eSideStance), -LEAN_REACH, soldier);
		m_bRight = SeesFrom(SLB_Utils.GetEyeHeight(m_eSideStance), LEAN_REACH, soldier);
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody in a house shows up in a window or a door: a clear view of the house is enough
	protected static float GetViewNeeded(float distance, vector threat)
	{
		float needed = Math.Min(VIEW_PART * distance, VIEW_MAX);
		if (distance > 10 && SLB_Utils.IsIndoors(threat))
			needed = Math.Min(needed, Math.Max(distance - HOUSE_DEPTH, 0.6 * distance));

		return needed;
	}

	protected static const float HOUSE_DEPTH = 8;

	//------------------------------------------------------------------------------------------------
	protected bool SeesFrom(float height, float aside, IEntity soldier)
	{
		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(m_vPosition, m_vThreat));
		vector head = m_vPosition + right * aside + Vector(0, height, 0);
		vector aim = m_vThreat + Vector(0, ENEMY_CHEST, 0) - head;
		return SLB_Utils.IsLineClear(head, head + aim.Normalized() * GetViewNeeded(aim.Length(), m_vThreat), soldier);
	}

	//------------------------------------------------------------------------------------------------
	//! The same cover, but from its nearest edge, where he can see and shoot past it
	static SLB_Cover JudgeEdge(vector position, vector threat, IEntity soldier)
	{
		SLB_Cover cover = Judge(position, threat, soldier);
		if (!cover || cover.HasExit())
			return cover;

		vector right = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(position, threat));
		vector enemyChest = threat + Vector(0, ENEMY_CHEST, 0);
		bool leftOpen = true;
		bool rightOpen = true;
		for (float distance = EDGE_STEP; distance <= EDGE_MAX; distance += EDGE_STEP)
		{
			for (int side = -1; side <= 1; side += 2)
			{
				if ((side < 0 && !leftOpen) || (side > 0 && !rightOpen))
					continue;

				vector point = position + right * (side * distance);
				point[1] = SLB_Utils.FindSurfaceBelow(Vector(point[0], position[1] + 1, point[2]), position[1] - 1);
				if (Math.AbsFloat(point[1] - position[1]) > 0.5 || !SLB_Utils.IsLineClear(position + "0 0.8 0", point + "0 0.8 0", soldier))
				{
					if (side < 0)
						leftOpen = false;
					else
						rightOpen = false;
					continue;
				}

				vector head = point + Vector(0, SLB_Utils.GetEyeHeight(cover.m_eSideStance), 0);
				vector aim = enemyChest - head;
				if (!SLB_Utils.IsLineClear(head, head + aim.Normalized() * GetViewNeeded(aim.Length(), threat), soldier))
					continue;

				// As near to the edge as it still hides him: walks end a little early
				SLB_Cover edge = Judge(point - right * (side * EDGE_INSET_NEAR), threat, soldier);
				if (!edge || !edge.HasExit())
					edge = Judge(point - right * (side * EDGE_INSET), threat, soldier);

				if (edge && edge.HasExit())
					return edge;

				if (side < 0)
					leftOpen = false;
				else
					rightOpen = false;
			}
		}

		return cover;
	}
}
