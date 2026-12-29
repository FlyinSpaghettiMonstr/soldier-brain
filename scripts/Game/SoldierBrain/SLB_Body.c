//! What a soldier is doing with his body right now. The brain writes it, SLB_ActTask carries it out.
class SLB_Body : Managed
{
	protected SCR_AIUtilityComponent m_Utility;
	protected SCR_CharacterControllerComponent m_Controller;
	protected AICharacterMovementComponent m_Movement;

	bool m_bMove;
	vector m_vMove;
	EMovementType m_eSpeed = EMovementType.RUN;
	bool m_bAim;
	vector m_vAim;
	bool m_bFire;
	ECharacterStance m_eStance = ECharacterStance.STAND;
	float m_fLean;			//!< -1 left, 1 right
	SLB_EArmPose m_ePose;	//!< Arms out of the cover

	float m_fHeight = -1;	//!< In between crouched (0.5) and upright (1), -1: one of the three stances
	protected bool m_bHeightSet;
	bool m_bLow;			//!< Upright he would be seen from outside, so he is not

	protected bool m_bRestartMove;

	// Through a doorway for which the game has no walking data
	protected bool m_bVia;
	protected bool m_bCross;
	bool m_bDirect;			//!< Straight there by hand, whoever orders it has looked at the ground
	protected vector m_vNear;
	protected vector m_vFar;
	protected float m_fNextRoute_ms;
	protected float m_fCross_ms;
	protected float m_fNoRoute_ms;
	protected vector m_vWas;
	protected float m_fWas_ms;
	int m_iTicks;	//!< How often the tree asked, for tests

	//------------------------------------------------------------------------------------------------
	void SLB_Body(notnull SCR_AIUtilityComponent utility, notnull SCR_CharacterControllerComponent controller, AICharacterMovementComponent movement)
	{
		m_Utility = utility;
		m_Controller = controller;
		m_Movement = movement;
	}

	//------------------------------------------------------------------------------------------------
	void MoveTo(vector position, EMovementType speed)
	{
		SLB_Brain brain = m_Utility.m_SLB_Brain;
		if (brain && brain.GetSquad() && !brain.GetKnowledge().m_Grenade && !(m_bMove && vector.Distance(position, m_vMove) < 0.1) && brain.GetSquad().IsForbidden(brain.GetPosition(), position))
		{
			if (brain.GetSquad().m_bDebug)
				brain.GetSquad().Log(string.Format("%1 stays in his house, refused %2 for %3", brain.GetName(), position, brain.GetReport()));
			return;
		}

		// There is a hatch up there, and he would fall into it
		if (brain && brain.m_bOnRoof && vector.Distance(brain.GetPosition(), position) > 0.3 && !SLB_RoofMan.IsRoofBetween(brain.GetPosition(), position, brain.GetEntity()))
			return;

		m_eSpeed = speed;
		if (m_bMove && vector.Distance(position, m_vMove) < 0.1)
			return;

		EndShift();

		// The move node reads its goal once, it has to start again for a new one
		m_bRestartMove = m_bMove;
		m_bMove = true;
		m_bDirect = false;
		m_vMove = position;
		m_fNextRoute_ms = 0;
		m_fNextPath_ms = 0;
		m_fNextStep_ms = 0;
	}

	protected float m_fNextStep_ms;		//!< By hand: when he looks for the next piece of his way again
	protected bool m_bStepKnown;
	protected vector m_vStep;
	protected float m_fStepLeft;
	protected int m_iBeside;			//!< The side he keeps to: -1 left, 1 right
	protected float m_fNextBeside_ms;
	protected static const float STEP_MS = 100;
	protected static const float STEP_NEAR = 0.3;
	protected static const float BESIDE_MS = 80;

	//------------------------------------------------------------------------------------------------
	//! Where the game has to bring him now: the place itself, or the doorway on the way there
	vector GetMoveTarget()
	{
		if (m_bVia)
			return m_vNear;

		return m_vMove;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true while he walks by hand
	protected bool UpdateRoute()
	{
		IEntity self = m_Utility.GetAIAgent().GetControlledEntity();
		if (m_bShift && UpdateShift(self))
			return true;

		if (!self || (!m_bMove && !m_bBack && SLB_Utils.GetTime() > m_fBackEnd_ms))
		{
			m_bVia = false;
			m_fMoved_ms = SLB_Utils.GetTime();
			EndCross();
			return false;
		}

		float time = SLB_Utils.GetTime();
		vector me = self.GetOrigin();
		if (time < m_fBackEnd_ms)
		{
			m_bBack = true;
			m_fMoved_ms = time;
			Steer(self, me, m_vBack);
			return true;
		}

		if (m_bBack)
		{
			m_bBack = false;
			Release();
			m_bRestartMove = true;
		}

		if (!m_bMove)
		{
			m_bVia = false;
			m_fMoved_ms = time;
			EndCross();
			return false;
		}

		// The game knows no ways up there
		if (m_bDirect)
		{
			m_bVia = false;
			EndCross();
			if (SLB_Utils.IsAt(me, m_vMove, 0.35))
			{
				Release();
				m_bMove = false;
				return false;
			}

			Steer(self, me, m_vMove);
			return true;
		}

		if (vector.Distance(me, m_vWas) > 0.2)
		{
			m_vWas = me;
			m_fWas_ms = time;
			m_fMoved_ms = time;
		}
		else if (time - m_fWas_ms > 700 && !SLB_Utils.IsAt(me, m_vMove, 0.5))
		{
			// People open doors, the path does not
			m_fWas_ms = time - 300;
			vector ahead = GetMoveTarget();
			if (m_bCross)
				ahead = m_vFar;

			OpenDoor(me + "0 1 0" + SLB_Utils.DirectionXZ(me, ahead) * 0.6);
		}

		SLB_WalkMap walk;
		if (!SLB_Utils.IsAt(me, m_vMove, 0.8))
			walk = GetWalkMap(me, time);

		if (walk && !walk.m_bDone)
		{
			walk.Build(AIPathfindingComponent.Cast(m_Utility.GetAIAgent().FindComponent(AIPathfindingComponent)));

			// Ready now: is he on it at all?
			if (walk.m_bDone)
				m_fNextWalkMap_ms = 0;

			walk = null;
		}

		vector next;
		float left;
		if (m_bCross)
		{
			// A door which held up somebody before does not hold up the next one as long
			float wait = 1500;
			if (time - m_fMoved_ms > 400 && SLB_DoorLeaf.IsHardNear(me))
				wait = 400;

			if (time - m_fMoved_ms > wait && time > m_fNextSqueeze_ms)
			{
				m_fNextSqueeze_ms = time + wait;
				Squeeze(self, me, m_vFar);
			}

			float stands = time - m_fMoved_ms;

			// He takes that long for the piece ahead of him anyway
			if (time >= m_fNextStep_ms || vector.DistanceXZ(me, m_vFar) < STEP_NEAR)
			{
				m_fNextStep_ms = time + STEP_MS;
				m_bStepKnown = walk && walk.GetNextOnWay(me, m_vMove, next, left, stands > 700, stands > 1600 && stands < 2600);
				m_fStepLeft = left;
				if (m_bStepKnown)
					m_vStep = next;
			}

			next = m_vStep;
			left = m_fStepLeft;
			bool known = walk && m_bStepKnown;

			// He moves his feet and gets no nearer
			if (known && left < m_fLeast - 0.25)
			{
				m_fLeast = left;
				m_fNearer_ms = time;
			}
			else if (known && time - m_fNearer_ms > HANGS_MS)
			{
				m_fNearer_ms = time;
				if (!IsMateAt(me + SLB_Utils.DirectionXZ(me, next) * 0.7))
				{
					walk.Hinder(me, next);
					m_fLeast = float.MAX;
					m_fNextStep_ms = 0;
				}
			}

			// All the way: the game would only bring him back to the wall
			if (known && left > 0.5 && time - m_fCross_ms < 25000 && time - m_fMoved_ms < 3500 && vector.Distance(m_vMove, m_vCrossGoal) < 3)
			{
				m_vFar = next;

				Steer(self, me, m_vFar);
				return true;
			}

			if (SLB_Perf.s_bLog)
				Print(string.Format("[SLB CROSS] by hand from %1 to %2 in %3 s, still %4 m on foot to %5", m_vFrom, me, (time - m_fCross_ms) * 0.001, left, m_vMove));
			if (vector.Distance(me, m_vFrom) < 0.6)
				m_fNoRoute_ms = time + 3000;

			// The map says there is a way, but there is none
			if (known && left > 0.5 && time - m_fMoved_ms >= 3500)
			{
				if (vector.Distance(me, m_vJam) < 1.2)
					walk.Block(me, m_vFar);

				m_vJam = me;
			}

			EndCross();
			m_bVia = false;
			m_bRestartMove = true;
			m_fNextRoute_ms = time + 300;
			m_fMoved_ms = time;
			return false;
		}

		if (!walk || time < m_fNoRoute_ms)
		{
			m_bVia = false;
			return false;
		}

		// At the gap, or the game has brought him as far as it can
		// The way of the game is copied out of it, so not in every frame
		array<vector> path = m_aRoute;
		if (time >= m_fNextPath_ms || time >= m_fNextRoute_ms)
		{
			m_fNextPath_ms = time + PATH_MS;
			path.Clear();
			GetPath(path);
			m_bPathEnds = path.Count() < 2 || vector.Distance(path[path.Count() - 1], m_vMove) < 1.3;
		}

		bool atGap = m_bVia && vector.DistanceXZ(me, m_vNear) < 0.5 && Math.AbsFloat(me[1] - m_vNear[1]) < 0.9;
		if (m_bPathEnds)
			m_fKnown_ms = time;
		else if (time - m_fKnown_ms > 500)
			atGap = true;

		if ((atGap || time - m_fMoved_ms > 500) && walk.GetNextOnWay(me, m_vMove, next, left) && left > 0.7)
		{
			m_bCross = true;
			m_fLeast = float.MAX;
			m_fNearer_ms = time;
			m_fCross_ms = time;
			m_fMoved_ms = time;
			m_vFrom = me;
			m_vFar = next;
			m_vCrossGoal = m_vMove;
			m_fNextStep_ms = 0;
			return true;
		}

		if (time < m_fNextRoute_ms)
			return false;

		m_fNextRoute_ms = time + 500;

		// The game knows a way of its own, through doors for example
		if (!m_bVia && (path.IsEmpty() || vector.Distance(path[path.Count() - 1], m_vMove) < 1))
			return false;

		bool via;
		vector near, far;
		via = walk.FindFirstBridge(me, m_vMove, near, far);
		if (via != m_bVia || (via && vector.Distance(near, m_vNear) > 0.1))
		{
			m_bRestartMove = true;
			if (via && SLB_Perf.s_bLog)
				Print(string.Format("[SLB CROSS] on the way to %1 he has to cross from %2 to %3, he is at %4", m_vMove, near, far, me));
		}

		m_bVia = via;
		m_vNear = near;
		m_vFar = far;
		return false;
	}

	protected SLB_WalkMap m_WalkMap;		//!< The one for this way, the list of all maps keeps it
	protected vector m_vWalkMapFor;
	protected float m_fNextWalkMap_ms;
	protected ref array<vector> m_aRoute = {};
	protected static const float WALK_MAP_MS = 220;
	protected bool m_bPathEnds;			//!< The way of the game gets to where he wants to go, or there is none yet
	protected float m_fNextPath_ms;
	protected static const float PATH_MS = 100;

	//------------------------------------------------------------------------------------------------
	//! Which map he needs does not change from one frame to the next, and to find it costs a lot
	protected SLB_WalkMap GetWalkMap(vector me, float time)
	{
		if (time < m_fNextWalkMap_ms && vector.Distance(m_vMove, m_vWalkMapFor) < 1)
			return m_WalkMap;

		m_fNextWalkMap_ms = time + WALK_MAP_MS;
		m_vWalkMapFor = m_vMove;
		m_WalkMap = null;
		if (SLB_Utils.IsIndoors(m_vMove) || SLB_Utils.IsIndoors(me))
			m_WalkMap = SLB_WalkMap.Find(me, m_vMove);

		return m_WalkMap;
	}

	// Some centimetres to the side, weapon up, without the walking of the game: that stops far too roughly
	protected bool m_bShift;
	protected vector m_vShift;
	protected vector m_vShiftWay;
	protected float m_fShiftEnd_ms;
	static float s_fShiftPower = 0.5;	//!< How far the stick is pushed, 0..1
	static float s_fShiftBrake = 0.02;	//!< Lets go so much earlier [m]

	//------------------------------------------------------------------------------------------------
	//! Whoever orders it has looked at the ground and at what is in between
	void Shift(vector place)
	{
		IEntity self = m_Utility.GetAIAgent().GetControlledEntity();
		if (!self || m_bMove)
			return;

		m_bShift = true;
		m_vShift = place;
		m_vShiftWay = SLB_Utils.DirectionXZ(self.GetOrigin(), place);
		m_fShiftEnd_ms = SLB_Utils.GetTime() + 400 + 2500 * vector.DistanceXZ(self.GetOrigin(), place);
	}

	//------------------------------------------------------------------------------------------------
	bool IsShifting()
	{
		return m_bShift;
	}

	//------------------------------------------------------------------------------------------------
	protected void EndShift()
	{
		if (!m_bShift)
			return;

		m_bShift = false;
		Release();
	}

	//------------------------------------------------------------------------------------------------
	//! \return true while he is on it
	protected bool UpdateShift(IEntity self)
	{
		float time = SLB_Utils.GetTime();
		if (!self || m_bMove || m_bBack || time < m_fBackEnd_ms || time > m_fShiftEnd_ms || vector.Dot(m_vShift - self.GetOrigin(), m_vShiftWay) < s_fShiftBrake)
		{
			EndShift();
			return false;
		}

		AIAgent agent = m_Utility.GetAIAgent();
		if (!agent.GetActionManager())
			return false;

		vector local = self.VectorToLocal(SLB_Utils.DirectionXZ(self.GetOrigin(), m_vShift));
		agent.GetActionManager().SetActionValue("CharacterForward", local[2] * s_fShiftPower);
		agent.GetActionManager().SetActionValue("CharacterRight", local[0] * s_fShiftPower);
		return true;
	}

	protected vector m_vFrom;
	protected vector m_vCrossGoal;
	protected vector m_vJam;
	protected float m_fKnown_ms;	//!< When the game last had a way of its own
	protected float m_fMoved_ms;

	//------------------------------------------------------------------------------------------------
	protected void Steer(notnull IEntity self, vector me, vector goal)
	{
		vector direction = SLB_Utils.DirectionXZ(me, goal);
		if (!m_bBack)
			direction = PassBeside(self, me, goal, direction);

		m_vSteer = direction;
		vector local = self.VectorToLocal(direction);
		AIAgent agent = m_Utility.GetAIAgent();
		if (!agent || !agent.GetActionManager())
			return;

		agent.GetActionManager().SetActionValue("CharacterForward", local[2]);
		agent.GetActionManager().SetActionValue("CharacterRight", local[0]);
	}

	//------------------------------------------------------------------------------------------------
	//! One shoulder would catch on a door frame, a rail or a friend: he keeps to the other side
	protected vector PassBeside(notnull IEntity self, vector me, vector goal, vector direction)
	{
		vector right = SLB_Utils.RightOf(direction);
		float time = SLB_Utils.GetTime();
		if (time >= m_fNextBeside_ms)
		{
			m_fNextBeside_ms = time + BESIDE_MS;
			vector ahead = (goal - me).Normalized() * SHOULDER_LOOK;
			bool leftFree = IsShoulderFree(self, me - right * SHOULDER, ahead);
			bool rightFree = IsShoulderFree(self, me + right * SHOULDER, ahead);
			m_iBeside = 0;
			if (leftFree && !rightFree)
				m_iBeside = -1;
			else if (rightFree && !leftFree)
				m_iBeside = 1;
		}

		if (m_iBeside == 0)
			return direction;

		if (m_iBeside < 0)
			return (direction * 0.6 - right).Normalized();

		return (direction * 0.6 + right).Normalized();
	}

	//------------------------------------------------------------------------------------------------
	protected static bool IsShoulderFree(notnull IEntity self, vector from, vector ahead)
	{
		return SLB_Utils.IsLineClear(from + "0 0.65 0", from + "0 0.65 0" + ahead, self) && SLB_Utils.IsLineClear(from + "0 1.35 0", from + "0 1.35 0" + ahead, self);
	}

	protected static const float SHOULDER = 0.28;
	protected static const float SHOULDER_LOOK = 0.6;

	//------------------------------------------------------------------------------------------------
	protected void Release()
	{
		AIAgent agent = m_Utility.GetAIAgent();
		if (agent && agent.GetActionManager())
		{
			agent.GetActionManager().SetActionValue("CharacterForward", 0);
			agent.GetActionManager().SetActionValue("CharacterRight", 0);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void EndCross()
	{
		if (!m_bCross)
			return;

		m_bCross = false;
		Release();
	}

	//------------------------------------------------------------------------------------------------
	//! He stands and does not get on: when it is a door leaf, open or not, he pushes past it like a player would
	protected void Squeeze(notnull IEntity self, vector me, vector goal)
	{
		vector direction = SLB_Utils.DirectionXZ(me, goal);
		vector right = SLB_Utils.RightOf(direction);
		string found;
		for (int side = -1; side <= 1; side++)
		{
			TraceSphere trace = new TraceSphere();
			trace.Radius = 0.12;
			trace.Start = me + right * (side * 0.25) + "0 1 0";
			trace.End = trace.Start + direction * 0.9;
			trace.LayerMask = -1;
			trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
			trace.Exclude = self;
			if (SLB_Utils.Trace(trace) >= 1)
				continue;

			IEntity hit = trace.TraceEnt;
			if (!hit)
			{
				found += " ground";
				continue;
			}

			AIAgent friend = GetMate(hit);
			if (friend)
			{
				// Head on in a doorway neither can step aside: each takes over where the other one was going
				SCR_AIUtilityComponent other = SCR_AIUtilityComponent.Cast(friend.FindComponent(SCR_AIUtilityComponent));
				bool comes = other && other.m_SLB_Body && other.m_SLB_Body.m_bCross && vector.Dot(other.m_SLB_Body.m_vSteer, direction) < -0.2;
				if (comes && SwapGoals(other))
					return;

				if (other && other.m_SLB_Body && other.m_SLB_Body.MakeWay(me, direction))
					return;

				if (!comes && SwapGoals(other))
					return;
			}

			found += " " + hit.ClassName();
			if (hit.GetPrefabData())
				found += " " + FilePath.StripPath(hit.GetPrefabData().GetPrefabName());

			if (hit.GetVObject())
				found += " " + FilePath.StripPath(hit.GetVObject().GetResourceName());

			if (!hit.FindComponent(BaseDoorComponent))
				continue;

			SLB_DoorLeaf.LetPass(hit);
			return;
		}

		// Pressed against the edge of the leaf nothing is in front of him any more
		if (SLB_DoorLeaf.LetPassNear(me))
			return;

		if (SLB_Perf.s_bLog)
			Print(string.Format("[SLB CROSS] stands at %1 on the way to %2, in front:%3", me, goal, found));
	}

	protected float m_fNextSqueeze_ms;
	protected float m_fLeast;			//!< So near he has been
	protected float m_fNearer_ms;
	protected static const float HANGS_MS = 1100;
	protected vector m_vSteer;			//!< Which way he walks by hand

	//------------------------------------------------------------------------------------------------
	protected bool IsMateAt(vector place)
	{
		SLB_Brain me = m_Utility.m_SLB_Brain;
		if (!me || !me.GetSquad())
			return false;

		foreach (SLB_Brain mate : me.GetSquad().GetSoldiers())
		{
			if (mate && mate != me && vector.Distance(mate.GetPosition(), place) < 0.75)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	protected bool SwapGoals(SCR_AIUtilityComponent other)
	{
		if (!other || !other.m_SLB_Brain || !m_Utility.m_SLB_Brain)
			return false;

		SLB_Squad squad = m_Utility.m_SLB_Brain.GetSquad();
		if (!squad || squad != other.m_SLB_Brain.GetSquad() || !squad.GetCloseCombat())
			return false;

		return squad.GetCloseCombat().SwapGoals(m_Utility.m_SLB_Brain, other.m_SLB_Brain);
	}

	//------------------------------------------------------------------------------------------------
	protected static AIAgent GetMate(notnull IEntity entity)
	{
		AIControlComponent control = AIControlComponent.Cast(entity.FindComponent(AIControlComponent));
		if (!control || !SLB_Utils.IsAlive(entity))
			return null;

		return control.GetControlAIAgent();
	}

	//------------------------------------------------------------------------------------------------
	//! A mate wants to get past: a step to the side where there is room, or on ahead of him
	//! \return false when he is hemmed in, too
	bool MakeWay(vector from, vector direction)
	{
		IEntity self = m_Utility.GetAIAgent().GetControlledEntity();
		float time = SLB_Utils.GetTime();
		if (!self || time < m_fBackEnd_ms || (m_bFire && m_bAim))
			return false;

		vector me = self.GetOrigin();
		vector right = SLB_Utils.RightOf(direction);
		if (vector.Dot(me - from, right) < 0)
			right = right * -1;

		array<vector> ways = {right, right * -1, (direction + right).Normalized(), direction};
		foreach (vector way : ways)
		{
			vector place = me + way * 0.8;
			if (!SLB_Utils.IsLineClear(me + "0 0.65 0", place + way * 0.3 + "0 0.65 0", self) || !SLB_Utils.IsLineClear(me + "0 1.35 0", place + way * 0.3 + "0 1.35 0", self))
				continue;

			// Not down the stairs or off a roof
			if (Math.AbsFloat(SLB_Utils.FindSurfaceBelow(place + "0 0.8 0", me[1] - 2) - me[1]) > 0.4)
				continue;

			m_vBack = me + way * 3;
			m_fBackEnd_ms = time + MAKE_WAY_MS;
			return true;
		}

		return false;
	}

	protected static const float MAKE_WAY_MS = 600;

	//------------------------------------------------------------------------------------------------
	void OpenDoor(vector place)
	{
		GetGame().GetWorld().QueryEntitiesBySphere(place, 1.2, OnDoor, null, EQueryEntitiesFlags.ALL);
	}

	//------------------------------------------------------------------------------------------------
	protected bool OnDoor(IEntity entity)
	{
		BaseDoorComponent door = BaseDoorComponent.Cast(entity.FindComponent(BaseDoorComponent));
		IEntity self = m_Utility.GetAIAgent().GetControlledEntity();
		if (!door || !self)
			return true;

		float time = SLB_Utils.GetTime();
		if (!door.IsOpen() && Math.AbsFloat(door.GetControlValue()) < 0.5)
		{
			// Like a player does it
			door.UseDoorAction(self);
			m_fDoor_ms = time;
			return true;
		}

		if (door.CanCharacterPass(0.6) || time - m_fDoor_ms < 700 || time < m_fBackEnd_ms)
			return true;

		// It swings towards him and he is in its way: a step back, and when that did not help the other way round
		vector normal = door.GetDoorNormal();
		vector me = self.GetOrigin();
		vector away = Vector(normal[0], 0, normal[2]);
		if (vector.Dot(away, me - door.GetDoorPivotPointWS()) < 0)
			away = away * -1;

		bool again = m_JammedDoor == entity && time - m_fDoor_ms < 5000;
		m_JammedDoor = entity;
		m_fDoor_ms = time;

		// Wedged between the leaf and the wall: a player would squeeze past it
		if (again || SLB_DoorLeaf.IsHardNear(entity.GetOrigin()))
		{
			SLB_DoorLeaf.LetPass(entity);
			return true;
		}

		m_fBackEnd_ms = time + STEP_BACK_MS;
		m_vBack = me + away * 3;
		if (SLB_Perf.s_bLog)
			Print(string.Format("[SLB DOOR] %1 is in the way of the door %2, state %3, steps back", me, entity.GetOrigin(), door.GetDoorState()));
		return true;
	}

	protected IEntity m_JammedDoor;
	protected vector m_vBack;
	protected float m_fBackEnd_ms;
	protected float m_fDoor_ms = -100000;
	protected bool m_bBack;
	protected static const float STEP_BACK_MS = 800;

	//------------------------------------------------------------------------------------------------
	//! The way he is on, as the base game has planned it
	void GetPath(notnull array<vector> points)
	{
		if (m_Movement)
			m_Movement.GetCurrentPath(points);
	}

	//------------------------------------------------------------------------------------------------
	ECharacterStance GetWantedStance()
	{
		if (m_bLow && m_eStance == ECharacterStance.STAND)
			return ECharacterStance.CROUCH;

		return m_eStance;
	}

	//------------------------------------------------------------------------------------------------
	bool IsStanceReached()
	{
		return m_Controller.GetStance() == GetWantedStance() && !m_Controller.IsChangingStance();
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		m_bMove = false;
	}

	//------------------------------------------------------------------------------------------------
	void AimAt(vector position)
	{
		m_bAim = true;
		m_vAim = position;
	}

	//------------------------------------------------------------------------------------------------
	//! Called by the tree on every tick
	bool ConsumeMove()
	{
		m_iTicks++;
		if (m_Movement)
		{
			EMovementType speed = m_eSpeed;
			if (m_bShift)
				speed = EMovementType.WALK;

			if (m_bLow && speed == EMovementType.SPRINT)
				speed = EMovementType.RUN;

			m_Movement.SetMovementTypeWanted(speed);
		}

		ECharacterStance stance = GetWantedStance();
		if (m_fHeight >= 0)
		{
			m_bHeightSet = true;
			if (Math.AbsFloat(m_Controller.GetDynamicStance() - m_fHeight) > 0.02 && !m_Controller.IsChangingStance())
				m_Controller.SetDynamicStance(m_fHeight);
		}
		else if (m_bHeightSet)
		{
			m_bHeightSet = false;
			if (stance == ECharacterStance.STAND)
				m_Controller.SetDynamicStance(1);
			else if (stance == ECharacterStance.CROUCH)
				m_Controller.SetDynamicStance(0.5);
		}
		else if (m_Controller.GetStance() != stance && !m_Controller.IsChangingStance())
			SCR_AIStanceHandling.SetStance(m_Controller, stance);

		if (m_Controller.IsWeaponRaised() != m_bAim)
			m_Controller.SetWeaponRaised(m_bAim);

		ApplyLean();
		m_Controller.SLB_SetArmPose(m_ePose);
		if (m_Controller.GetInputContext())
			m_Controller.GetInputContext().ToggleWeaponObstruction(m_ePose == SLB_EArmPose.NONE);

		if (UpdateRoute())
			return false;

		if (m_bRestartMove)
		{
			m_bRestartMove = false;
			return false;
		}

		return m_bMove;
	}

	//------------------------------------------------------------------------------------------------
	bool IsLeaning()
	{
		return m_Controller.IsLeaning();
	}

	//------------------------------------------------------------------------------------------------
	//! AI soldiers only lean through the input actions, like the guards of the base game
	protected void ApplyLean()
	{
		float current = m_Controller.GetWantedLeaning();
		if (m_fLean == 0)
		{
			if (current != 0 || m_Controller.IsLeaning())
				m_Controller.SetWantedLeaning(0);
			return;
		}

		AIAgent agent = m_Utility.GetAIAgent();
		if (current * m_fLean > 0 || !agent || !agent.GetActionManager())
			return;

		if (m_fLean > 0)
			agent.GetActionManager().SetActionValue("CharacterLeanToggleRight", 1);
		else
			agent.GetActionManager().SetActionValue("CharacterLeanToggleLeft", 1);
	}
}

//! A door which jams against a man does not touch anybody for a moment, so that it swings open
class SLB_DoorLeaf
{
	protected static const int OPEN_MS = 2500;
	protected static const int HARD_MAX = 60;
	protected static const float HARD_NEAR = 1.4;
	protected static ref array<vector> s_aHard = {};	//!< Doors which have held up somebody

	//------------------------------------------------------------------------------------------------
	static bool IsHardNear(vector place)
	{
		foreach (vector hard : s_aHard)
		{
			if (vector.Distance(hard, place) < HARD_NEAR)
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	static void LetPass(notnull IEntity door)
	{
		Physics physics = door.GetPhysics();
		if (!physics || physics.GetSimulationState() == SimulationState.NONE)
			return;

		// The hinge is up to a metre away from where they hang
		if (!s_aHard.Contains(door.GetOrigin()))
			s_aHard.Insert(door.GetOrigin());

		if (s_aHard.Count() > HARD_MAX)
			s_aHard.RemoveOrdered(0);

		GetGame().GetCallqueue().CallLater(Restore, OPEN_MS, false, door, physics.GetSimulationState());
		physics.ChangeSimulationState(SimulationState.NONE);
		if (SLB_Perf.s_bLog)
			Print(string.Format("[SLB DOOR] %1 lets him pass", door.GetOrigin()));
	}

	protected static ref array<IEntity> s_aFound = {};

	//------------------------------------------------------------------------------------------------
	protected static bool AddDoor(IEntity entity)
	{
		if (entity.FindComponent(BaseDoorComponent) && entity.GetPhysics() && entity.GetPhysics().GetSimulationState() != SimulationState.NONE)
			s_aFound.Insert(entity);

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when he touches a door leaf
	static bool LetPassNear(vector me)
	{
		s_aFound.Clear();
		GetGame().GetWorld().QueryEntitiesBySphere(me + "0 1 0", 0.55, AddDoor);
		foreach (IEntity door : s_aFound)
			LetPass(door);

		return !s_aFound.IsEmpty();
	}

	//------------------------------------------------------------------------------------------------
	protected static void Restore(IEntity door, SimulationState state)
	{
		if (door && door.GetPhysics())
			door.GetPhysics().ChangeSimulationState(state);
	}
}

//! The only behaviour of a soldier under control of his brain
class SLB_BrainBehavior : SCR_AIBehaviorBase
{
	//------------------------------------------------------------------------------------------------
	void SLB_BrainBehavior(SCR_AIUtilityComponent utility, SCR_AIActivityBase groupActivity)
	{
		m_sBehaviorTree = "{416CB427D450E3D1}AI/BehaviorTrees/SoldierBrain/SLB_Soldier.bt";
		m_bAllowLook = false;
		m_bUseCombatMove = false;
		SetPriority(PRIORITY_BEHAVIOR_IDLE);
	}

	//------------------------------------------------------------------------------------------------
	override int GetCause()
	{
		return SCR_EAIBehaviorCause.COMBAT;
	}
}

//! Hands the decisions of the brain to the native nodes which walk, aim and shoot
class SLB_ActTask : AITaskScripted
{
	protected static const string PORT_MOVE = "Move";
	protected static const string PORT_MOVE_POSITION = "MovePosition";
	protected static const string PORT_AUTO_ORIENTATION = "AutoOrientation";
	protected static const string PORT_AIM = "Aim";
	protected static const string PORT_AIM_POSITION = "AimPosition";
	protected static const string PORT_FIRE = "Fire";

	protected SCR_AIUtilityComponent m_Utility;

	//------------------------------------------------------------------------------------------------
	override void OnInit(AIAgent owner)
	{
		m_Utility = SCR_AIUtilityComponent.Cast(owner.FindComponent(SCR_AIUtilityComponent));
	}

	//------------------------------------------------------------------------------------------------
	override ENodeResult EOnTaskSimulate(AIAgent owner, float dt)
	{
		if (!m_Utility || !m_Utility.m_SLB_Body)
			return ENodeResult.FAIL;

		if (m_Utility.m_SLB_Brain && !SLB_Debug.s_bPaused)
			m_Utility.m_SLB_Brain.Update();

		SLB_Body body = m_Utility.m_SLB_Body;
		int measure = SLB_Perf.Start();
		bool move = body.ConsumeMove();
		SLB_Perf.Stop("body", measure);
		SetVariableOut(PORT_MOVE_POSITION, body.GetMoveTarget());
		SetVariableOut(PORT_AUTO_ORIENTATION, !body.m_bAim);
		SetVariableOut(PORT_MOVE, move);
		SetVariableOut(PORT_AIM_POSITION, body.m_vAim);
		SetVariableOut(PORT_AIM, body.m_bAim);
		SetVariableOut(PORT_FIRE, body.m_bFire && body.m_bAim);
		return ENodeResult.RUNNING;
	}

	//------------------------------------------------------------------------------------------------
	protected static ref TStringArray s_aVarsOut = {
		PORT_MOVE, PORT_MOVE_POSITION, PORT_AUTO_ORIENTATION, PORT_AIM, PORT_AIM_POSITION, PORT_FIRE
	};
	override TStringArray GetVariablesOut()
	{
		return s_aVarsOut;
	}

	//------------------------------------------------------------------------------------------------
	static override bool VisibleInPalette()
	{
		return true;
	}
}

modded class SCR_AIUtilityComponent
{
	ref SLB_Body m_SLB_Body;
	ref SLB_Brain m_SLB_Brain;
	protected ref SLB_BrainBehavior m_SLB_Behavior;
	int m_iSLB_BaseGameDecisions;	//!< Only for tests

	//------------------------------------------------------------------------------------------------
	//! From now on nothing of the base game decides for him
	bool SLB_TakeControl()
	{
		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(m_OwnerEntity);
		if (!character)
			return false;

		m_SLB_Body = new SLB_Body(this, SCR_CharacterControllerComponent.Cast(character.GetCharacterController()), AICharacterMovementComponent.Cast(GetAIAgent().GetMovementComponent()));
		m_SLB_Behavior = new SLB_BrainBehavior(this, null);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	bool SLB_GiveBrain()
	{
		if (!SLB_TakeControl())
			return false;

		SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(m_OwnerEntity);
		m_SLB_Brain = new SLB_Brain(this, SCR_CharacterControllerComponent.Cast(character.GetCharacterController()), AICharacterMovementComponent.Cast(GetAIAgent().GetMovementComponent()));
		m_SLB_Body = m_SLB_Brain.GetBody();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Replaces the whole choice of the base game. Its senses are kept up to date, its reactions are not asked.
	override SCR_AIBehaviorBase EvaluateBehavior(BaseTarget unknownTarget)
	{
		if (!m_SLB_Body || !m_OwnerEntity)
		{
			m_iSLB_BaseGameDecisions++;
			return super.EvaluateBehavior(unknownTarget);
		}

		// Nothing is happening: he follows his waypoints like anybody else, only his senses are ours already
		if (m_SLB_Brain && m_SLB_Brain.IsAsleep())
		{
			int measure = SLB_Perf.Start();
			m_SLB_Brain.UpdateAsleep();
			SLB_Perf.Stop("asleep", measure);
			if (m_SLB_Brain && m_SLB_Brain.IsAsleep())
				return super.EvaluateBehavior(unknownTarget);
		}

		float time = m_OwnerEntity.GetWorld().GetWorldTime();
		float deltaTime = time - m_fLastUpdateTime;
		m_fLastUpdateTime = time;
		m_Callqueue.Tick(0.001 * deltaTime);
		m_ThreatSystem.Update(this, deltaTime);
		if (!m_SLB_Brain)
			m_CombatComponent.UpdatePerceptionFactor(m_PerceptionComponent, m_ThreatSystem);

		// Orders of the base game's group logic end here
		while (m_Mailbox.ReadMessage(true))
		{
		}

		if (m_SLB_Brain && m_SLB_Brain.IsThrowing())
		{
			m_SLB_Brain.UpdateThrow();
			if (m_CurrentBehavior != m_SLB_Brain.GetThrow())
			{
				SetCurrentAction(m_SLB_Brain.GetThrow());
				m_CurrentBehavior = m_SLB_Brain.GetThrow();
			}

			return m_CurrentBehavior;
		}

		if (m_CurrentBehavior != m_SLB_Behavior)
		{
			SetCurrentAction(m_SLB_Behavior);
			m_CurrentBehavior = m_SLB_Behavior;
		}

		return m_SLB_Behavior;
	}
}
