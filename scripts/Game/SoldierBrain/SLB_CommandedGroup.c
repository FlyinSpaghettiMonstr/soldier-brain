enum SLB_EOrder
{
	NONE,				//!< Own waypoints
	STAND_TO,			//!< Alarm, man the positions
	HOLD,				//!< Keep the enemy busy until help arrives
	INVESTIGATE,		//!< Somebody heard something, go and look
	FRONTAL_ATTACK,
	FLANK_ATTACK,
	COUNTER_ATTACK,		//!< Defenders leave their positions to attack
	CLEARANCE_PATROL,	//!< Search the place where the enemy was last reported
	SUPPORT,			//!< Run to a friendly group which needs help, then attack
	FALL_BACK,			//!< Withdraw to a friendly group
	RETURN
}

//! One group as the high command sees it
class SLB_CommandedGroup : Managed
{
	SCR_AIGroup m_Group;
	SLB_ETask m_eTask;
	SLB_ERole m_eAlarmRole = SLB_ERole.GARRISON;
	bool m_bMayLeave = true;

	SLB_EOrder m_eOrder;
	SLB_KnownEnemy m_Target;
	float m_fOrder_ms;
	int m_iReviews;						//!< How often the commander told this group to keep holding
	SLB_CommandedGroup m_Friend;		//!< The group to support or to fall back to

	// Where the others believe this group is
	vector m_vKnownPosition;
	float m_fNextPositionReport_ms;

	// Reports
	float m_fNextReport_ms;
	vector m_vLastReported;
	int m_iLastReported;
	bool m_bReportPending;
	bool m_bLastSeen;

	// Radio check
	vector m_vLastPosition;
	bool m_bWasInContact;
	string m_sName;

	protected SLB_ERole m_eOwnRole;
	protected vector m_vHome;
	protected bool m_bStateSaved;
	protected vector m_vTargetPosition;
	protected ref array<AIWaypoint> m_aOwnWaypoints = {};
	protected ref array<AIWaypoint> m_aOrderWaypoints = {};
	protected SCR_AIWaypoint m_Approach;		//!< Way to the start line of an attack
	protected bool m_bHurry;
	protected float m_fHurryChanged_ms;
	protected Vehicle m_Transport;
	protected AIWaypoint m_Boarding;			//!< Everybody gets into the vehicle first
	protected float m_fBoarding_ms;
	protected static ref array<Vehicle> s_aTaken = {};

	protected static const ResourceName WAYPOINT_MOVE = "{750A8D1695BD6998}Prefabs/AI/Waypoints/AIWaypoint_Move.et";
	protected static const ResourceName WAYPOINT_SEARCH = "{B3E7B8DC2BAB8ACC}Prefabs/AI/Waypoints/AIWaypoint_SearchAndDestroy.et";
	protected static const ResourceName WAYPOINT_GET_IN = "{8AD8C82346156494}Prefabs/AI/Waypoints/AIWaypoint_GetInSelected.et";
	protected static const ResourceName WAYPOINT_GET_OUT = "{C40316EE26846CAB}Prefabs/AI/Waypoints/AIWaypoint_GetOut.et";
	protected static const float SEARCH_TIME_S = 90;
	protected static const float SEARCH_RADIUS = 35;
	protected static const float HOME_RADIUS = 25;
	protected static const float FLANK_ANGLE = 65;
	protected static const float FLANK_DISTANCE_MIN = 70;
	protected static const float FLANK_DISTANCE_MAX = 160;
	protected static const float ROAD_SEARCH_RADIUS = 80;
	protected static const float CONTACT_AGE_S = 12;
	protected static const float ENGAGED_DISTANCE = 200;
	protected static const float HURRY_PRIORITY_LEVEL = 1000;
	protected static const float START_LINE_DISTANCE = 120;
	protected static const float SPRINT_DISTANCE = 60;
	protected static const float SUPPORT_OFFSET = 20;
	protected static const float TRANSPORT_RADIUS = 60;
	protected static const float TRANSPORT_DISTANCE = 500;
	protected static const float ARRIVED_DISTANCE = 45;
	protected static const float BOARDING_TIMEOUT_MS = 120000;
	protected static const float ENGAGED_SUPPRESSION = 0.35;
	protected static const float PINNED_SUPPRESSION = 0.55;

	//------------------------------------------------------------------------------------------------
	void SLB_CommandedGroup(notnull SCR_AIGroup group)
	{
		m_Group = group;
		m_vHome = GetPosition();
		m_vLastPosition = m_vHome;
		m_vKnownPosition = m_vHome;
		if (GetBrain().IsStationary())
			m_eOwnRole = SLB_ERole.GARRISON;

		m_sName = group.GetName();
		if (m_sName.IsEmpty())
			m_sName = FilePath.StripExtension(FilePath.StripPath(group.GetPrefabData().GetPrefabName()));

		SLB_CommandComponent component = SLB_CommandComponent.Cast(group.FindComponent(SLB_CommandComponent));
		if (component)
		{
			m_eTask = component.m_eTask;
			m_eAlarmRole = component.m_eAlarmRole;
			m_bMayLeave = component.m_bMayLeave;
		}

		if (m_eTask == SLB_ETask.AUTOMATIC)
		{
			m_eTask = SLB_ETask.PATROL;
			if (m_eOwnRole != SLB_ERole.MOBILE)
			{
				m_eTask = SLB_ETask.DEFEND;
				m_eAlarmRole = m_eOwnRole;
			}
			else if (SCR_DefendWaypoint.Cast(group.GetCurrentWaypoint()))
			{
				m_eTask = SLB_ETask.DEFEND;
			}
		}

	}

	//------------------------------------------------------------------------------------------------
	void ~SLB_CommandedGroup()
	{
		DeleteOrderWaypoints();
	}

	//------------------------------------------------------------------------------------------------
	bool IsAlive()
	{
		return m_Group && m_Group.GetAgentsCount() > 0;
	}

	//------------------------------------------------------------------------------------------------
	SLB_Squad GetBrain()
	{
		return m_Group.SLB_GetSquad();
	}

	//------------------------------------------------------------------------------------------------
	int GetStrength()
	{
		int count;
		foreach (SLB_Brain soldier : GetBrain().GetSoldiers())
		{
			if (soldier && soldier.IsFit())
				count++;
		}

		return count;
	}

	//------------------------------------------------------------------------------------------------
	vector GetPosition()
	{
		IEntity leader = m_Group.GetLeaderEntity();
		if (leader)
			return leader.GetOrigin();

		return m_Group.GetOrigin();
	}

	//------------------------------------------------------------------------------------------------
	//! Contacts the group knows about from its own eyes and ears, grouped around the nearest one
	bool GetOwnContact(out vector position, out int strength, out bool seen)
	{
		array<ref SLB_Contact> contacts = GetBrain().GetContacts();
		vector origin = GetPosition();
		SLB_Contact nearest;
		foreach (SLB_Contact contact : contacts)
		{
			if (contact.GetTrueAge() > CONTACT_AGE_S || !contact.m_Enemy || !SLB_Utils.IsAlive(contact.m_Enemy))
				continue;

			if (!nearest || vector.DistanceSqXZ(origin, contact.m_vPosition) < vector.DistanceSqXZ(origin, nearest.m_vPosition))
				nearest = contact;
		}

		if (!nearest)
			return false;

		vector sum;
		strength = 0;
		seen = false;
		foreach (SLB_Contact contact : contacts)
		{
			if (contact.GetTrueAge() > CONTACT_AGE_S || vector.DistanceXZ(nearest.m_vPosition, contact.m_vPosition) > SLB_KnownEnemy.MERGE_DISTANCE || !SLB_Utils.IsAlive(contact.m_Enemy))
				continue;

			sum += contact.m_vPosition;
			strength++;
			if (contact.WasSeenWithin(5))
				seen = true;
		}

		position = sum / strength;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool IsInContact()
	{
		vector position;
		int strength;
		bool seen;
		return GetOwnContact(position, strength, seen);
	}

	//------------------------------------------------------------------------------------------------
	//! In a fight of its own. Shots in the distance do not keep anybody from following an order.
	bool IsEngaged()
	{
		if (GetBrain().IsAsleep())
			return false;

		foreach (SLB_Brain soldier : GetBrain().GetSoldiers())
		{
			if (soldier.GetKnowledge().m_fSuppression > ENGAGED_SUPPRESSION)
				return true;
		}

		vector position;
		int strength;
		bool seen;
		return GetOwnContact(position, strength, seen) && seen && vector.DistanceXZ(GetPosition(), position) < ENGAGED_DISTANCE;
	}

	//------------------------------------------------------------------------------------------------
	//! Most soldiers have their heads down. Nobody attacks like that, somebody else has to.
	bool IsPinned()
	{
		return GetSuppression() > PINNED_SUPPRESSION;
	}

	//------------------------------------------------------------------------------------------------
	//! Average of all soldiers
	float GetSuppression()
	{
		array<SLB_Brain> soldiers = GetBrain().GetSoldiers();
		if (soldiers.IsEmpty())
			return 0;

		float sum;
		foreach (SLB_Brain soldier : soldiers)
		{
			sum += soldier.GetKnowledge().m_fSuppression;
		}

		return sum / soldiers.Count();
	}

	//------------------------------------------------------------------------------------------------
	//! Defends, but has no position of its own to man on alarm: the first to be sent
	bool IsAlarmReserve()
	{
		return m_eTask == SLB_ETask.DEFEND && m_eAlarmRole == SLB_ERole.MOBILE;
	}

	//------------------------------------------------------------------------------------------------
	bool IsMounted()
	{
		ChimeraCharacter leader = ChimeraCharacter.Cast(m_Group.GetLeaderEntity());
		return leader && leader.IsInVehicle();
	}

	//------------------------------------------------------------------------------------------------
	bool IsAttacking()
	{
		return m_eOrder == SLB_EOrder.FRONTAL_ATTACK || m_eOrder == SLB_EOrder.FLANK_ATTACK || m_eOrder == SLB_EOrder.COUNTER_ATTACK || m_eOrder == SLB_EOrder.INVESTIGATE || m_eOrder == SLB_EOrder.CLEARANCE_PATROL || m_eOrder == SLB_EOrder.SUPPORT;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody has given this group anything to do and nobody is shooting at it
	bool IsFree()
	{
		if (m_eOrder != SLB_EOrder.NONE && m_eOrder != SLB_EOrder.STAND_TO && m_eOrder != SLB_EOrder.RETURN)
			return false;

		return !IsEngaged();
	}

	//------------------------------------------------------------------------------------------------
	// Orders

	//------------------------------------------------------------------------------------------------
	//! Man windows and bunkers instead of standing around
	void StandTo()
	{
		SetOrder(SLB_EOrder.STAND_TO, null);
		SaveState();
		GetBrain().SetHold(false);
		if (m_eAlarmRole == SLB_ERole.MOBILE)
			GetBrain().SetMobile();
		else
			GetBrain().SetDefend(m_vHome);

	}

	//------------------------------------------------------------------------------------------------
	//! Too weak to attack alone
	void Hold(SLB_KnownEnemy enemy)
	{
		SetOrder(SLB_EOrder.HOLD, enemy);
		GetBrain().SetHold(true);
	}

	//------------------------------------------------------------------------------------------------
	void Attack(SLB_EOrder order, notnull SLB_KnownEnemy enemy, float dismountDistance, SLB_CommandedGroup friendly = null)
	{
		SetOrder(order, enemy);
		m_Friend = friendly;
		SaveState();
		GetBrain().SetMobile();
		GetBrain().SetHold(false);

		GiveAttackWaypoints(dismountDistance);
	}

	//------------------------------------------------------------------------------------------------
	//! "Stay there, we are coming"
	void Support(notnull SLB_CommandedGroup friendly, notnull SLB_KnownEnemy enemy, float dismountDistance)
	{
		Attack(SLB_EOrder.SUPPORT, enemy, dismountDistance, friendly);
	}

	//------------------------------------------------------------------------------------------------
	//! "Fall back to us"
	void FallBack(notnull SLB_CommandedGroup friendly, notnull SLB_KnownEnemy enemy)
	{
		SetOrder(SLB_EOrder.FALL_BACK, enemy);
		m_Friend = friendly;
		SaveState();
		DeleteOrderWaypoints();
		GetBrain().SetHold(false);
		GetBrain().SetMobile();
		GetBrain().StartFallBack(m_Friend.m_vKnownPosition);
	}

	//------------------------------------------------------------------------------------------------
	//! Bounds while the enemy sees the group, runs when he has lost it
	void UpdateFallBack()
	{
		if (!m_Friend)
			return;

		GetBrain().StartFallBack(m_Friend.m_vKnownPosition);
		bool broken = GetBrain().GetFallBack().IsContactBroken();
		if (broken && m_aOrderWaypoints.IsEmpty())
			AddOrderWaypoint(WAYPOINT_MOVE, m_Friend.m_vKnownPosition, true);
		else if (!broken && !m_aOrderWaypoints.IsEmpty())
			DeleteOrderWaypoints();
	}

	//------------------------------------------------------------------------------------------------
	bool IsAtFriend()
	{
		return m_Friend && vector.DistanceXZ(GetPosition(), m_Friend.m_vKnownPosition) < ARRIVED_DISTANCE;
	}

	//------------------------------------------------------------------------------------------------
	//! Join the defence of the friendly group and wait there for new orders
	void Rally()
	{
		SLB_CommandedGroup friendly = m_Friend;
		vector position = GetPosition();
		SetOrder(SLB_EOrder.STAND_TO, null);
		DeleteOrderWaypoints();
		if (friendly && friendly.m_eTask == SLB_ETask.DEFEND)
			GetBrain().SetDefend(position);
	}

	//------------------------------------------------------------------------------------------------
	//! The group keeps it as its own waypoint
	void AdvanceTo(vector position)
	{
		AddOrderWaypoint(WAYPOINT_SEARCH, position);
	}

	//------------------------------------------------------------------------------------------------
	//! New coordinates came in over the radio
	void UpdateTarget(float dismountDistance, float tolerance)
	{
		// A new place for the enemy is no reason to stop the truck and get out
		if (m_bDriving)
		{
			if (m_Target)
				m_vTargetPosition = m_Target.m_vPosition;
			return;
		}

		if (!m_Target || !IsAttacking() || IsEngaged() || IsBoarding() || vector.DistanceXZ(m_vTargetPosition, m_Target.m_vPosition) < tolerance)
			return;

		GiveAttackWaypoints(dismountDistance);
	}

	//------------------------------------------------------------------------------------------------
	bool IsBoarding()
	{
		return m_Boarding && m_Group.GetCurrentWaypoint() == m_Boarding;
	}

	//------------------------------------------------------------------------------------------------
	//! Somebody cannot reach his seat: leave without him instead of waiting forever
	void UpdateBoarding()
	{
		if (IsBoarding() && SLB_Utils.GetTime() - m_fBoarding_ms > BOARDING_TIMEOUT_MS)
			m_Group.CompleteWaypoint(m_Boarding);
	}

	//------------------------------------------------------------------------------------------------
	//! They stay in the truck until it is near. A drive which was given up halfway goes on.
	void UpdateDrive(float dismountDistance)
	{
		if (!m_bDriving)
			return;

		if (!IsAttacking() || !m_Target)
		{
			m_bDriving = false;
			return;
		}

		if (IsBoarding())
			return;

		float time = SLB_Utils.GetTime();
		vector position = GetPosition();
		if (m_fDriveMoved_ms == 0 || vector.DistanceXZ(position, m_vDrive) > DRIVE_STEP)
		{
			m_vDrive = position;
			m_fDriveMoved_ms = time;
		}

		bool isNear = vector.DistanceXZ(position, m_vDismount) < DISMOUNT_TOLERANCE;
		if (m_Group.GetCurrentWaypoint())
		{
			if (time - m_fDriveMoved_ms > DRIVE_STUCK_MS && IsMounted())
			{
				m_fDriveMoved_ms = time;
				LogDrive(position, false);
			}

			return;
		}

		if (!isNear && IsMounted() && m_iDriveRetries < DRIVE_RETRIES_MAX)
		{
			m_iDriveRetries++;
			LogDrive(position, true);
			AddOrderWaypoint(WAYPOINT_MOVE, m_vDismount);
			return;
		}

		m_bDriving = false;
		SLB_Debug.Say(string.Format("[SLB HQ] %1 gets out at %2, %3 m from the enemy", m_sName, position, Math.Round(vector.DistanceXZ(position, m_vTargetPosition))));
		if (IsMounted())
			AddOrderWaypoint(WAYPOINT_GET_OUT, position);

		GiveFootWaypoints(position);
	}

	//------------------------------------------------------------------------------------------------
	protected void LogDrive(vector position, bool gaveUp)
	{
		if (!m_Group.GetLeaderEntity())
			return;

		IEntity vehicle = m_Group.GetLeaderEntity().GetRootParent();
		vector mat[4];
		vehicle.GetWorldTransform(mat);
		string ahead;
		for (int side = -1; side <= 1; side++)
		{
			vector from = mat[3] + mat[1] * 1.0 + mat[0] * (side * 1.1);
			ahead += " " + SLB_Utils.FindAnythingBetween(from, from + mat[2] * 14, vehicle) + ",";
		}

		SLB_Debug.Say(string.Format("[SLB HQ] %1 stands at %2, gave up %3, try %4, in front:%5", m_sName, position, gaveUp, m_iDriveRetries, ahead));
	}

	protected bool m_bDriving;
	protected vector m_vDismount;
	protected vector m_vDrive;
	protected float m_fDriveMoved_ms;
	protected int m_iDriveRetries;
	protected static const float DISMOUNT_TOLERANCE = 120;
	protected static const float DRIVE_STEP = 5;
	protected static const float DRIVE_STUCK_MS = 25000;
	protected static const int DRIVE_RETRIES_MAX = 12;

	//------------------------------------------------------------------------------------------------
	void Return()
	{
		SetOrder(SLB_EOrder.RETURN, null);
		DeleteOrderWaypoints();
		if (!IsAtHome())
			AddOrderWaypoint(WAYPOINT_MOVE, m_vHome);
	}

	//------------------------------------------------------------------------------------------------
	//! Back to what the group did before the commander needed it
	void Resume()
	{
		SetOrder(SLB_EOrder.NONE, null);
		DeleteOrderWaypoints();
		GetBrain().SetHold(false);
		if (m_eOwnRole == SLB_ERole.MOBILE)
			GetBrain().SetMobile();
		else
			GetBrain().SetDefend(m_vHome);

		if (!m_bStateSaved)
			return;

		m_bStateSaved = false;
		foreach (AIWaypoint waypoint : m_aOwnWaypoints)
		{
			if (waypoint)
				m_Group.AddWaypoint(waypoint);
		}

		m_aOwnWaypoints.Clear();
	}

	//------------------------------------------------------------------------------------------------
	bool IsAtHome()
	{
		return vector.DistanceXZ(GetPosition(), m_vHome) < HOME_RADIUS;
	}

	//------------------------------------------------------------------------------------------------
	//! All waypoints of the order have been completed
	bool IsOrderCompleted()
	{
		if (m_bDriving || SLB_Utils.GetTime() - m_fOrder_ms < 5000 || IsEngaged())
			return false;

		array<AIWaypoint> waypoints = {};
		m_Group.GetWaypoints(waypoints);
		return waypoints.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected void SetOrder(SLB_EOrder order, SLB_KnownEnemy target)
	{
		m_eOrder = order;
		m_Friend = null;
		m_iReviews = 0;
		if (order != SLB_EOrder.FALL_BACK)
			GetBrain().StopFallBack();

		m_Target = target;
		m_fOrder_ms = SLB_Utils.GetTime();
	}

	//------------------------------------------------------------------------------------------------
	protected void SaveState()
	{
		if (m_bStateSaved)
			return;

		m_bStateSaved = true;
		if (m_eTask != SLB_ETask.DEFEND)
			m_vHome = GetPosition();

		m_aOwnWaypoints.Clear();
		m_Group.GetWaypoints(m_aOwnWaypoints);
		foreach (AIWaypoint waypoint : m_aOwnWaypoints)
		{
			m_Group.RemoveWaypoint(waypoint);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void DeleteOrderWaypoints()
	{
		foreach (AIWaypoint waypoint : m_aOrderWaypoints)
		{
			if (!waypoint)
				continue;

			if (m_Group)
				m_Group.RemoveWaypoint(waypoint);

			SCR_EntityHelper.DeleteEntityAndChildren(waypoint);
		}

		m_aOrderWaypoints.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected AIWaypoint AddOrderWaypoint(ResourceName prefab, vector position, bool hurry = false)
	{
		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		params.Transform[3] = SLB_Utils.SnapToGround(position);
		AIWaypoint waypoint = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(Resource.Load(prefab), GetGame().GetWorld(), params));
		if (!waypoint)
			return null;

		SCR_AIWaypoint approach = SCR_AIWaypoint.Cast(waypoint);
		if (approach && hurry)
		{
			approach.SetPriorityLevel(HURRY_PRIORITY_LEVEL);
			if ((m_eOrder == SLB_EOrder.SUPPORT || m_eOrder == SLB_EOrder.FALL_BACK) && vector.DistanceXZ(GetPosition(), position) > SPRINT_DISTANCE)
				approach.AddSetting(SCR_AIGroupCharactersMovementSpeedSetting.Create(SCR_EAISettingOrigin.WAYPOINT, EMovementType.SPRINT));

			m_Approach = approach;
			m_bHurry = true;
			m_fHurryChanged_ms = SLB_Utils.GetTime();
		}

		m_aOrderWaypoints.Insert(waypoint);
		m_Group.AddWaypoint(waypoint);
		return waypoint;
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveAttackWaypoints(float dismountDistance)
	{
		DeleteOrderWaypoints();
		m_vTargetPosition = m_Target.m_vPosition;
		vector start = GetPosition();
		bool mounted = IsMounted();
		if (!mounted && m_eTask == SLB_ETask.RESERVE && vector.DistanceXZ(start, m_vTargetPosition) > TRANSPORT_DISTANCE && FindTransport())
		{
			m_Boarding = AddOrderWaypoint(WAYPOINT_GET_IN, m_Transport.GetOrigin());
			m_fBoarding_ms = SLB_Utils.GetTime();
			SCR_BoardingEntityWaypoint boarding = SCR_BoardingEntityWaypoint.Cast(m_Boarding);
			if (boarding)
			{
				boarding.SetEntity(m_Transport);
				// Nobody can walk to the middle of a truck: that move fails and the group would leave on foot
				boarding.SetCompletionRadius(TRANSPORT_RADIUS * 1.5);
			}

			mounted = true;
		}

		if (mounted)
		{
			m_vDismount = FindDismountPoint(start, dismountDistance);
			if (vector.DistanceXZ(start, m_vDismount) > 40)
				AddOrderWaypoint(WAYPOINT_MOVE, m_vDismount);

			m_bDriving = true;
			m_iDriveRetries = 0;
			m_fDriveMoved_ms = 0;
			return;
		}

		m_bDriving = false;
		GiveFootWaypoints(start);
	}

	//------------------------------------------------------------------------------------------------
	protected void GiveFootWaypoints(vector start)
	{

		if (m_eOrder == SLB_EOrder.SUPPORT && m_Friend)
			AddOrderWaypoint(WAYPOINT_MOVE, m_Friend.m_vKnownPosition + SLB_Utils.DirectionXZ(m_vTargetPosition, m_Friend.m_vKnownPosition) * SUPPORT_OFFSET, true);
		else if (m_eOrder == SLB_EOrder.FLANK_ATTACK)
			AddOrderWaypoint(WAYPOINT_MOVE, FindFlankPoint(start), true);
		else if (vector.DistanceXZ(start, m_vTargetPosition) > START_LINE_DISTANCE + 30)
			AddOrderWaypoint(WAYPOINT_MOVE, m_vTargetPosition + SLB_Utils.DirectionXZ(m_vTargetPosition, start) * START_LINE_DISTANCE, true);

		AIWaypoint search = AddOrderWaypoint(WAYPOINT_SEARCH, m_vTargetPosition);
		if (search)
			search.SetCompletionRadius(SEARCH_RADIUS);

		SCR_TimedWaypoint timed = SCR_TimedWaypoint.Cast(search);
		if (timed)
			timed.SetHoldingTime(SEARCH_TIME_S);
	}

	//------------------------------------------------------------------------------------------------
	//! The reserve waits next to its vehicle and boards when it is called
	protected bool FindTransport()
	{
		if (m_Transport)
			s_aTaken.RemoveItem(m_Transport);

		m_Transport = null;
		GetGame().GetWorld().QueryEntitiesBySphere(GetPosition(), TRANSPORT_RADIUS, OnTransportCandidate, null, EQueryEntitiesFlags.DYNAMIC);
		if (!m_Transport)
			return false;

		s_aTaken.Insert(m_Transport);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnTransportCandidate(IEntity entity)
	{
		Vehicle vehicle = Vehicle.Cast(entity);
		if (!vehicle || s_aTaken.Contains(vehicle))
			return true;

		SCR_AIVehicleUsageComponent usage = SCR_AIVehicleUsageComponent.Cast(vehicle.FindComponent(SCR_AIVehicleUsageComponent));
		if (!usage || !usage.CanBePiloted() || !SCR_AIVehicleUsability.VehicleCanMove(vehicle) || SCR_AICompartmentHandling.GetAvailableCompartmentCount(vehicle) < GetStrength())
			return true;

		if (!m_Transport || vector.DistanceXZ(vehicle.GetOrigin(), GetPosition()) < vector.DistanceXZ(m_Transport.GetOrigin(), GetPosition()))
			m_Transport = vehicle;

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Get out before the enemy can shoot at the vehicle
	protected vector FindDismountPoint(vector start, float dismountDistance)
	{
		float distance = vector.DistanceXZ(start, m_vTargetPosition);
		if (distance <= dismountDistance)
			return start;

		vector point = m_vTargetPosition + SLB_Utils.DirectionXZ(m_vTargetPosition, start) * dismountDistance;
		SCR_AIWorld aiWorld = SCR_AIWorld.Cast(GetGame().GetAIWorld());
		vector onRoad;
		if (aiWorld && aiWorld.GetRoadNetworkManager() && aiWorld.GetRoadNetworkManager().GetReachableWaypointInRoad(start, point, ROAD_SEARCH_RADIUS, onRoad))
			return onRoad;

		return point;
	}

	//------------------------------------------------------------------------------------------------
	//! Of both sides, the one with more cover from view
	protected vector FindFlankPoint(vector start)
	{
		vector toGroup = SLB_Utils.DirectionXZ(m_vTargetPosition, start);
		float distance = Math.Clamp(0.6 * vector.DistanceXZ(start, m_vTargetPosition), FLANK_DISTANCE_MIN, FLANK_DISTANCE_MAX);
		vector enemyEyes = SLB_Utils.SnapToGround(m_vTargetPosition) + Vector(0, SLB_Utils.EYE_HEIGHT_STAND, 0);
		vector best;
		float bestScore = -1;
		for (int side = -1; side <= 1; side += 2)
		{
			vector point = SLB_Utils.SnapToGround(m_vTargetPosition + SLB_Utils.RotateY(toGroup, side * FLANK_ANGLE) * distance);
			if (point[1] < 1)
				continue;

			float score = Math.RandomFloat(0, 0.9);
			for (int i = 1; i <= 4; i++)
			{
				vector sample = SLB_Utils.SnapToGround(vector.Lerp(start, point, i * 0.25)) + Vector(0, SLB_Utils.EYE_HEIGHT_CROUCH, 0);
				if (!SLB_Utils.IsLineClear(enemyEyes, sample))
					score += 1;
			}

			if (score > bestScore)
			{
				best = point;
				bestScore = score;
			}
		}

		if (bestScore < 0)
			return start;

		return best;
	}
}
