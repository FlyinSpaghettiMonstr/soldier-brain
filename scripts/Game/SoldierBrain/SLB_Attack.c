enum SLB_EAttackPhase
{
	NONE,
	FIREFIGHT,	//!< Everybody returns fire from where he is
	BOUNDS		//!< One part moves, the others fire
}

//! How a group gets across open ground to an enemy it has met: return fire, win the firefight, then fire and movement.
//! It ends where the house begins, there SLB_CloseCombat takes over. It only knows what its men know.
class SLB_Attack : Managed
{
	protected SLB_Squad m_Squad;
	protected SLB_EAttackPhase m_ePhase;
	protected vector m_vEnemy;
	protected bool m_bIndoors;
	protected float m_fDistance;		//!< From the middle of the group
	protected float m_fPhase_ms;
	protected float m_fStep_ms;
	protected float m_fNextNavmesh_ms;
	protected bool m_bMoving;
	protected float m_fStopped_ms = -100000;
	protected int m_iLast = -1;
	protected int m_iElements;

	protected static const float START_MIN = 22;
	protected static const float CONTACT_AGE = 75;
	protected static const float FINAL_HOUSE = 24;		//!< From here the house is taken
	protected static const float FINAL_OPEN = 12;
	protected static const float SPLIT_DISTANCE = 75;	//!< Nearer than that only half a team moves
	protected static const float FIREFIGHT_MIN_MS = 12000;
	protected static const float FIREFIGHT_MAX_MS = 28000;
	protected static const float CALM = 0.45;
	protected static const float BOUND_MAX_MS = 13000;
	protected static const float TURN_JOIN_MS = 6000;	//!< Who fell behind his team goes again in the same turn
	protected static const float TEAM_GAP = 26;		//!< Between the middles of the teams [m]
	protected static const float PAUSE_MS = 3000;
	protected static const float PAUSE_MAX_MS = 12000;
	protected static const float NAVMESH_MS = 3000;

	static const float COVER_REACH = 38;
	static const float RUSH = 17;				//!< Four or five seconds
	protected static const float RUSH_CALM = 38;		//!< Far away and nobody shoots at them
	protected static const float CALM_RUSH = 0.08;
	protected static const float GAIN_MIN = 7;
	protected static const float LAG = 10;				//!< So far behind the others he does not wait for his turn [m]
	protected static const float LAG_S = 16;			//!< Nor when he has not moved for so long
	protected static const float MEMORY_S = 300;
	protected static const float CHECK_REACH = 7;

	protected float m_fNextLag_ms;
	protected float m_fNextMemory_ms;
	protected int m_iMovers;
	protected bool m_bClose;			//!< The first of them are taking the house

	//------------------------------------------------------------------------------------------------
	void SLB_Attack(SLB_Squad squad)
	{
		m_Squad = squad;
	}

	//------------------------------------------------------------------------------------------------
	bool IsActive() { return m_ePhase != SLB_EAttackPhase.NONE; }
	float GetDistance() { return m_fDistance; }

	//------------------------------------------------------------------------------------------------
	//! It is his turn to fire so that the others can move
	bool Covers(notnull SLB_Brain soldier)
	{
		return IsActive() && !m_bClose && !soldier.HasBound() && vector.Distance(soldier.GetPosition(), m_vEnemy) > START_MIN;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetPhase(SLB_EAttackPhase phase, string reason)
	{
		m_ePhase = phase;
		m_fPhase_ms = SLB_Utils.GetTime();
		m_Squad.Log(string.Format("ATTACK %1: %2, %3 m to the enemy at %4", typename.EnumToString(SLB_EAttackPhase, phase), reason, Math.Round(m_fDistance), m_vEnemy));
	}

	//------------------------------------------------------------------------------------------------
	void Stop(string reason)
	{
		if (!IsActive())
			return;

		foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
			soldier.EndBound();

		m_bMoving = false;
		m_fStopped_ms = SLB_Utils.GetTime();
		SetPhase(SLB_EAttackPhase.NONE, reason);
	}

	//------------------------------------------------------------------------------------------------
	//! The place most of them would point at: seen beats heard, near beats far
	protected bool FindEnemy(vector center)
	{
		SLB_Contact best;
		float bestScore = -float.MAX;
		foreach (SLB_Contact contact : m_Squad.GetContacts())
		{
			if (contact.GetAge() > CONTACT_AGE)
				continue;

			float score = -vector.Distance(center, contact.m_vPosition) - 0.5 * contact.GetAge() - 2 * contact.m_fRadius;
			if (contact.WasSeenWithin(30))
				score += 30;

			// Not another one every second
			if (IsActive() && vector.Distance(contact.m_vPosition, m_vEnemy) < 12)
				score += 25;

			if (score <= bestScore)
				continue;

			best = contact;
			bestScore = score;
		}

		if (!best)
			return false;

		m_vEnemy = best.m_vPosition;
		m_bIndoors = best.IsIndoors();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	void Update(float time, bool closeCombat)
	{
		vector center;
		int fit;
		foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
		{
			if (!soldier || !soldier.IsFit())
				continue;

			center += soldier.GetPosition();
			fit++;
		}

		if (fit == 0)
			return;

		center = center / fit;
		UpdateMemory(time, closeCombat);
		if (closeCombat != m_bClose)
		{
			m_bClose = closeCombat;
			m_bMoving = false;
			m_fStep_ms = time;
			if (IsActive() && m_bClose)
				m_Squad.Log(string.Format("ATTACK: the first ones take the house, the rest closes up, %1 m", Math.Round(m_fDistance)));
		}

		if (m_bClose && !IsActive())
			return;

		if (!FindEnemy(center))
		{
			Stop("nobody left to attack");
			return;
		}

		m_fDistance = vector.DistanceXZ(center, m_vEnemy);
		if (!IsActive())
		{
			if (m_fDistance < START_MIN + 8)
				return;

			AssignElements();
			if (time - m_fStopped_ms < 60000)
			{
				m_fStep_ms = time;
				m_bMoving = false;
				SetPhase(SLB_EAttackPhase.BOUNDS, "goes on");
				return;
			}

			SetPhase(SLB_EAttackPhase.FIREFIGHT, "contact, " + typename.EnumToString(SLB_EDoctrine, m_Squad.m_eDoctrine) + ", return fire");
			return;
		}

		if (time > m_fNextNavmesh_ms)
		{
			m_fNextNavmesh_ms = time + NAVMESH_MS;
			SLB_Navmesh.Load(m_Squad.FindPathfinding(), center + SLB_Utils.DirectionXZ(center, m_vEnemy) * 18, 40);
		}

		if (m_bClose)
		{
			UpdateLaggards(time);
			return;
		}

		// Ordered to hold: they fire from where they are until somebody else has come
		if (m_Squad.IsHolding())
		{
			if (m_ePhase == SLB_EAttackPhase.BOUNDS)
			{
				foreach (SLB_Brain runner : m_Squad.GetSoldiers())
					runner.EndBound();

				SetPhase(SLB_EAttackPhase.FIREFIGHT, "ordered to hold");
			}

			return;
		}

		if (m_ePhase == SLB_EAttackPhase.FIREFIGHT)
		{
			UpdateFirefight(time);
			return;
		}

		if (m_Squad.m_eDoctrine == SLB_EDoctrine.MILITIA)
			UpdateCrowd(time);
		else
			UpdateBounds(time);
	}

	//------------------------------------------------------------------------------------------------
	//! They were shot at from there and nobody saw him leave: he is there until somebody has looked
	protected void UpdateMemory(float time, bool closeCombat)
	{
		if (time < m_fNextMemory_ms)
			return;

		m_fNextMemory_ms = time + 1000;
		bool after = IsActive() || closeCombat;
		foreach (SLB_Contact known : m_Squad.GetContacts())
		{
			if (!known.WasSeenWithin(4) && known.GetTrueAge() > 4 && IsChecked(known.m_vPosition))
				known.m_vChecked = known.m_vPosition;

			// A look at the windows while the glass is still in them
			if (after && known.IsIndoors())
				SLB_Holes.Get(m_Squad.FindBuildingAt(known.m_vPosition));

			known.m_bHeld = after && known.GetTrueAge() < MEMORY_S && vector.Distance(known.m_vChecked, known.m_vPosition) > 2;
		}

		foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
		{
			foreach (SLB_Contact own : soldier.GetKnowledge().m_aContacts)
			{
				own.m_bHeld = false;
				foreach (SLB_Contact shared : m_Squad.GetContacts())
				{
					if (shared.m_Enemy == own.m_Enemy)
						own.m_bHeld = shared.m_bHeld;
				}
			}
		}
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsChecked(vector position)
	{
		foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
		{
			vector me = soldier.GetPosition();
			if (soldier.IsFit() && vector.Distance(me, position) < CHECK_REACH && Math.AbsFloat(me[1] - position[1]) < 1.5 && SLB_Utils.IsLineClear(me + "0 1.4 0", position + "0 1 0", soldier.GetEntity()))
				return true;
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Whoever is far behind, or has not moved for long, goes now, whoever's turn it is
	protected void UpdateLaggards(float time)
	{
		if (time < m_fNextLag_ms)
			return;

		m_fNextLag_ms = time + 1200;
		float sum;
		int fit;
		int running;
		foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
		{
			if (!soldier.IsFit())
				continue;

			// Something keeps him from getting there
			if (soldier.HasBound() && soldier.GetBoundAge() > 22)
				soldier.EndBound();

			if (soldier.HasBound())
				running++;

			sum += vector.DistanceXZ(soldier.GetPosition(), m_vEnemy);
			fit++;
		}

		if (fit < 2 || running > fit / 2)
			return;

		SLB_Brain last;
		float lastDistance;
		foreach (SLB_Brain man : m_Squad.GetSoldiers())
		{
			if (!man.IsFit() || man.HasBound() || man.IsReloading() || man.GetTask() != SLB_ETaskType.NONE || man.GetBoundAge() < 3.5 || man.GetKnowledge().m_fSuppression > 0.7)
				continue;

			float distance = vector.DistanceXZ(man.GetPosition(), m_vEnemy);
			// Outside the house only in the turn of his own team, or the others have no one who fires for them
			if (!m_bClose && m_Squad.m_eDoctrine != SLB_EDoctrine.MILITIA && !(m_bMoving && man.m_iElement == m_iLast && time - m_fStep_ms < TURN_JOIN_MS))
				continue;

			if (distance < GetFinal() + 4 || distance <= lastDistance || !(m_bClose || distance > sum / fit + LAG || man.GetBoundAge() > LAG_S))
				continue;

			last = man;
			lastDistance = distance;
		}

		if (!last)
			return;

		last.OrderBound(m_vEnemy, GetFinal());
		m_Squad.Log(string.Format("BOUND: %1 closes up, %2 m, the others %3 m", last.GetName(), Math.Round(lastDistance), Math.Round(sum / fit)));
	}

	//------------------------------------------------------------------------------------------------
	//! Short hops only make sense under fire
	bool IsCalmAdvance()
	{
		return m_fDistance > SPLIT_DISTANCE + 20 && GetPressure() < CALM_RUSH;
	}

	//------------------------------------------------------------------------------------------------
	protected float GetPressure()
	{
		float sum;
		int count;
		foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
		{
			sum += soldier.GetKnowledge().m_fSuppression;
			count++;
		}

		if (count == 0)
			return 0;

		return sum / count;
	}

	//------------------------------------------------------------------------------------------------
	//! Nobody crosses open ground before the others have the upper hand
	protected void UpdateFirefight(float time)
	{
		float elapsed = time - m_fPhase_ms;
		float least = FIREFIGHT_MIN_MS;
		if (m_Squad.m_eDoctrine == SLB_EDoctrine.SOVIET)
			least = 0.7 * FIREFIGHT_MIN_MS;
		else if (m_Squad.m_eDoctrine == SLB_EDoctrine.MILITIA)
			least = 0.35 * FIREFIGHT_MIN_MS;

		if (elapsed < least || (GetPressure() > CALM && elapsed < FIREFIGHT_MAX_MS))
			return;

		m_bMoving = false;
		m_fStep_ms = time;
		SetPhase(SLB_EAttackPhase.BOUNDS, string.Format("firefight won after %1 s, pressure %2", Math.Round(elapsed * 0.001), GetPressure()));
	}

	//------------------------------------------------------------------------------------------------
	//! NATO: two fire teams with a machine gun each. Soviet: threes, the machine gun goes last.
	protected void AssignElements()
	{
		array<SLB_Brain> gunners = {};
		array<SLB_Brain> others = {};
		vector center;
		foreach (SLB_Brain all : m_Squad.GetSoldiers())
			center += all.GetPosition();

		center = center / Math.Max(1, m_Squad.GetSoldiers().Count());
		m_vAxisFrom = center;
		m_vAxisRight = SLB_Utils.RightOf(SLB_Utils.DirectionXZ(center, m_vEnemy));

		// From left to right, so that no team has to cross the other one
		array<SLB_Brain> line = {};
		foreach (SLB_Brain man : m_Squad.GetSoldiers())
		{
			int at = 0;
			while (at < line.Count() && vector.Dot(line[at].GetPosition(), m_vAxisRight) < vector.Dot(man.GetPosition(), m_vAxisRight))
				at++;

			line.InsertAt(man, at);
		}

		foreach (SLB_Brain soldier : line)
		{
			if (soldier.GetGun().IsMachineGun())
				gunners.Insert(soldier);
			else
				others.Insert(soldier);
		}

		if (m_Squad.m_eDoctrine == SLB_EDoctrine.SOVIET)
		{
			m_iElements = Math.Max(1, Math.Ceil(others.Count() / 3.0));
			foreach (int i, SLB_Brain man : others)
				man.m_iElement = i * m_iElements / Math.Max(1, others.Count());

			if (gunners.IsEmpty())
				return;

			foreach (SLB_Brain gunner : gunners)
				gunner.m_iElement = m_iElements;

			m_iElements++;
			return;
		}

		m_iElements = 2;
		foreach (int g, SLB_Brain gunner : gunners)
			gunner.m_iElement = g - 2 * (g / 2);

		foreach (int k, SLB_Brain man : others)
			man.m_iElement = 2 * k / Math.Max(1, others.Count());
	}

	//------------------------------------------------------------------------------------------------
	protected float GetFinal()
	{
		if (m_bIndoors)
			return FINAL_HOUSE;

		return FINAL_OPEN;
	}

	//------------------------------------------------------------------------------------------------
	//! The part which is furthest behind moves next, so nobody runs in front of the rifles of the others for long
	protected int FindNextElement()
	{
		int best = -1;
		float bestScore = -float.MAX;
		for (int element = 0; element < m_iElements; element++)
		{
			float sum;
			int count;
			foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
			{
				if (soldier.m_iElement != element || !soldier.IsFit() || soldier.IsLame())
					continue;

				sum += vector.DistanceXZ(soldier.GetPosition(), m_vEnemy);
				count++;
			}

			if (count == 0 || sum / count < GetFinal() + 3)
				continue;

			float score = sum / count;
			if (element == m_iLast)
				score -= 15;

			if (score <= bestScore)
				continue;

			bestScore = score;
			best = element;
		}

		return best;
	}

	protected float m_fNextMeasure_ms;
	protected ref map<SLB_Brain, vector> m_mWas = new map<SLB_Brain, vector>();
	protected int m_iSeconds;
	protected int m_iBoth;

	//------------------------------------------------------------------------------------------------
	//! For tests: how often do two parts run at the same time
	protected void Measure(float time)
	{
		if (time < m_fNextMeasure_ms)
			return;

		m_fNextMeasure_ms = time + 1000;
		array<int> running = {};
		running.Resize(m_iElements);
		foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
		{
			vector was;
			if (m_mWas.Find(soldier, was) && soldier.m_iElement < m_iElements && vector.DistanceXZ(was, soldier.GetPosition()) > 1.5)
				running[soldier.m_iElement] = running[soldier.m_iElement] + 1;

			m_mWas.Set(soldier, soldier.GetPosition());
		}

		int parts;
		foreach (int count : running)
		{
			if (count > 0)
				parts++;
		}

		m_iSeconds++;
		if (parts > 1)
			m_iBoth++;

		if (m_iSeconds % 20 == 0)
			m_Squad.Log(string.Format("BOUND TURNS: more than one part was running in %1 of %2 seconds", m_iBoth, m_iSeconds));
	}

	//------------------------------------------------------------------------------------------------
	//! Every part has its own strip on the way to the enemy, side by side
	protected vector m_vAxisFrom;
	protected vector m_vAxisRight;
	float GetOffLane(notnull SLB_Brain soldier, vector place)
	{
		if (m_iElements < 2 || m_Squad.m_eDoctrine == SLB_EDoctrine.MILITIA)
			return 0;

		float wanted = (soldier.m_iElement - 0.5 * (m_iElements - 1)) * TEAM_GAP;

		// Closer together towards the end
		wanted *= Math.Clamp(m_fDistance / 90, 0.4, 1);
		return vector.Dot(place - m_vAxisFrom, m_vAxisRight) - wanted;
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateBounds(float time)
	{
		array<SLB_Brain> soldiers = m_Squad.GetSoldiers();
		UpdateLaggards(time);
		Measure(time);
		if (m_bMoving)
		{
			// Most of them are down again: nobody waits for the last one, he finishes his run
			int pending;
			foreach (SLB_Brain soldier : soldiers)
			{
				if (soldier.HasBound() && soldier.m_iElement == m_iLast)
					pending++;
			}

			// Down means down: the last one may still be a few steps from his place, not two or three of them
			if (pending > 1 && time - m_fStep_ms < BOUND_MAX_MS)
				return;

			if (pending > 0 && time - m_fStep_ms < BOUND_MAX_MS - 4000)
				return;

			// Whoever has not made it by now goes down where he is
			foreach (SLB_Brain late : soldiers)
			{
				if (late.HasBound())
					late.EndBound();
			}

			m_bMoving = false;
			m_fStep_ms = time;
			return;
		}

		// Those who just arrived have to fire first
		float waited = time - m_fStep_ms;
		float pause = PAUSE_MS;
		if (GetPressure() < 0.2)
			pause = 0.4 * PAUSE_MS;

		if (waited < pause || (GetPressure() > CALM + 0.15 && waited < PAUSE_MAX_MS))
			return;

		int element = FindNextElement();
		if (element < 0)
			return;

		array<SLB_Brain> movers = {};
		int ready;
		foreach (SLB_Brain soldier : soldiers)
		{
			if (soldier.m_iElement == element && !soldier.IsLame())
				movers.Insert(soldier);
			else if (soldier.IsReadyToCover())
				ready++;
		}

		// Near the enemy only half of them, the rear ones
		if (m_Squad.m_eDoctrine == SLB_EDoctrine.NATO && m_fDistance < SPLIT_DISTANCE && movers.Count() > 2)
		{
			int keep = (movers.Count() + 1) / 2;
			while (movers.Count() > keep)
			{
				int nearest;
				foreach (int i, SLB_Brain mover : movers)
				{
					if (vector.DistanceXZ(mover.GetPosition(), m_vEnemy) < vector.DistanceXZ(movers[nearest].GetPosition(), m_vEnemy))
						nearest = i;
				}

				movers.Remove(nearest);
			}
		}

		// Nobody gets up before most of the others lie there and can fire
		int covering = soldiers.Count() - movers.Count();
		if (covering > 0 && ready < Math.Ceil(0.6 * covering) && waited < PAUSE_MAX_MS)
			return;

		m_iLast = element;
		m_iMovers = movers.Count();
		m_bMoving = true;
		m_fStep_ms = time;
		string names;
		foreach (SLB_Brain mover : movers)
		{
			if (!mover.HasBound())
				mover.OrderBound(m_vEnemy, GetFinal());

			names += mover.GetName() + " ";
		}

		m_Squad.Log(string.Format("BOUND: part %1 moves (%2), %3 ready to cover, %4 m left, pressure %5", element, names, ready, Math.Round(m_fDistance), GetPressure()));
		if (!movers.IsEmpty())
			movers[0].Call(ECommunicationType.REPORT_MOVING);

		foreach (SLB_Brain other : soldiers)
		{
			if (movers.Contains(other))
				continue;

			other.Call(ECommunicationType.REPORT_COVERING);
			break;
		}
	}

	protected float m_fNextRunner_ms;

	//------------------------------------------------------------------------------------------------
	//! No plan: now this one runs a bit, now that one, and roughly in the same direction
	protected void UpdateCrowd(float time)
	{
		if (time < m_fNextRunner_ms)
			return;

		m_fNextRunner_ms = time + Math.RandomFloat(400, 1500);
		array<SLB_Brain> free = {};
		foreach (SLB_Brain soldier : m_Squad.GetSoldiers())
		{
			if (!soldier.HasBound() && soldier.GetBoundAge() > 4 && soldier.GetKnowledge().m_fSuppression < 0.7 && vector.DistanceXZ(soldier.GetPosition(), m_vEnemy) > GetFinal())
				free.Insert(soldier);
		}

		if (!free.IsEmpty())
			free[Math.Min(Math.RandomInt(0, free.Count()), free.Count() - 1)].OrderBound(m_vEnemy, GetFinal());
	}

	//------------------------------------------------------------------------------------------------
	//! The next place on the way to the enemy. Whatever stands on his way and hides him there will do: a wall, a rock,
	//! a tree, a wreck. Nothing there: a short rush, and down.
	static bool FindBound(notnull SLB_Brain soldier, vector enemy, float final, out SLB_Cover cover, out vector place)
	{
		vector me = soldier.GetPosition();
		vector forward = SLB_Utils.DirectionXZ(me, enemy);
		vector right = SLB_Utils.RightOf(forward);
		float distance = vector.DistanceXZ(me, enemy);
		float reach = Math.Min(COVER_REACH, distance - final);
		cover = null;
		if (reach < 3)
			return false;

		SLB_Attack attack = soldier.GetSquad().GetAttack();
		float hop = RUSH;
		float gainMin = GAIN_MIN;
		if (attack && attack.IsCalmAdvance())
		{
			hop = RUSH_CALM;
			gainMin = 2 * GAIN_MIN;
		}

		float bestScore = -float.MAX;
		for (int lane = 0; lane < 7; lane++)
		{
			// 0, 4, -4, 8, -8 ...
			float side = 4 * ((lane + 1) / 2);
			if (lane == 2 || lane == 4 || lane == 6)
				side = -side;

			int judged;
			vector from = SLB_Utils.SnapToGround(me + right * side + "0 1 0");
			for (float step = 1.6; step < reach && judged < 3; step += 1.6)
			{
				vector to = SLB_Utils.SnapToGround(me + right * side + forward * step + "0 1.5 0");
				vector start = from + "0 0.55 0";
				vector end = to + "0 0.55 0";
				from = to;
				if (step < gainMin)
					continue;

				TraceParam trace = new TraceParam();
				trace.Start = start;
				trace.End = end;
				trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
				trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
				trace.Exclude = soldier.GetEntity();
				float fraction = SLB_Utils.Trace(trace);
				if (fraction >= 1)
					continue;

				vector spot;
				if (!soldier.FindOnNavmesh(vector.Lerp(start, end, fraction) - forward * 0.5 - "0 0.55 0", 0.6, spot))
					continue;

				judged++;
				SLB_Cover found = SLB_Cover.JudgeEdge(spot, enemy, soldier.GetEntity());
				if (!found || !found.HasExit())
					continue;

				float offLane;
				if (attack)
					offLane = 0.14 * Math.AbsFloat(attack.GetOffLane(soldier, found.m_vPosition));

				float gain = distance - vector.DistanceXZ(found.m_vPosition, enemy);
				float score = found.m_fScore + 0.16 * gain - 0.05 * Math.AbsFloat(side) - offLane - soldier.GetSquad().GetCrowd(soldier, found.m_vPosition);
				if (gain < gainMin || score <= bestScore || (soldier.GetSquad().IsEnemyHouse(found.m_vPosition) && SLB_Utils.IsIndoors(found.m_vPosition)))
					continue;

				bestScore = score;
				cover = found;
			}
		}

		if (cover)
		{
			place = cover.m_vPosition;
			return true;
		}

		float rush = Math.Min(hop * Math.RandomFloat(0.85, 1.15), reach);
		float shift = Math.RandomFloat(-2, 2);
		if (attack)
			shift -= Math.Clamp(attack.GetOffLane(soldier, me), -7, 7);

		return soldier.FindOnNavmesh(SLB_Utils.SnapToGround(me + forward * rush + right * shift + "0 1.5 0"), 2, place);
	}
}

//! His turn to move: up, sprint, down behind something
class SLB_Bound : SLB_Decision
{
	override float GetHighest() { return 87; }

	protected ref SLB_Cover m_Next;
	protected vector m_vPlace;

	protected static const float FACE_TO_FACE = 15;

	override string GetName()
	{
		return "BOUND";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		if (!m_Brain.HasBound() || !m_Brain.FightsForHimself())
			return 0;

		// Somebody right in front of him matters more
		SLB_Contact contact = m_Brain.GetMain();
		if (contact && contact.m_bVisible && vector.Distance(contact.m_vPosition, m_Brain.GetPosition()) < FACE_TO_FACE)
		{
			m_Brain.EndBound();
			return 0;
		}

		if (active)
			return 87;

		if (m_Brain.IsLame())
		{
			m_Brain.Log("is hit in the legs and covers from here");
			m_Brain.EndBound();
			return 0;
		}

		// He fills up before he gets up
		if (m_Brain.IsReloading() || m_Gun.GetAmmoPart() < 0.15)
			return 0;

		if (!SLB_Attack.FindBound(m_Brain, m_Brain.GetBoundEnemy(), m_Brain.GetBoundFinal(), m_Next, m_vPlace))
		{
			m_Brain.Log("finds no way forward");
			m_Brain.EndBound();
			return 0;
		}

		m_sReason = "nothing to hide behind, short rush and down";
		if (m_Next)
			m_sReason = "sprints behind " + m_Next.m_sObject;

		m_sReason += string.Format(", %1 m", Math.Round(vector.Distance(m_vPlace, m_Brain.GetPosition())));
		return 87;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Brain.LeaveCover("bound");
		if (m_Next)
			m_Brain.TakeCover(m_Next);

		m_Body.m_fLean = 0;
		m_Body.m_ePose = SLB_EArmPose.NONE;
		m_Body.m_eStance = ECharacterStance.STAND;
		m_Body.MoveTo(m_vPlace, EMovementType.SPRINT);
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		m_Gun.Down();
		if (!m_Brain.HasArrived() && !m_Brain.IsMoveFailing() && GetDuration() < 15)
			return;

		if (!m_Brain.HasArrived())
			m_Brain.LeaveCover("cannot get there");

		m_Body.Stop();
		if (!m_Next)
			m_Body.m_eStance = ECharacterStance.PRONE;

		m_Brain.EndBound();
	}
}

//! Nothing to hide behind, but the others are moving: down, and fire at where the enemy is
class SLB_FireBase : SLB_Decision
{
	override float GetHighest() { return 65; }

	protected float m_fNextStance_ms;

	override string GetName()
	{
		return "FIRE BASE";
	}

	//------------------------------------------------------------------------------------------------
	override float Rate(bool active)
	{
		SLB_Squad squad = m_Brain.GetSquad();
		SLB_Contact contact = m_Brain.GetMain();
		if (!squad || !contact || contact.GetAge() > 60 || m_Brain.IsAtCover() || !squad.IsCovering(m_Brain) || !m_Brain.FightsForHimself())
			return 0;

		m_sReason = "fires so that the others can move";
		return 65;
	}

	//------------------------------------------------------------------------------------------------
	override void OnStart()
	{
		m_Body.Stop();
		m_Body.m_fLean = 0;
		m_fNextStance_ms = 0;
	}

	//------------------------------------------------------------------------------------------------
	override void OnUpdate(float time)
	{
		SLB_Contact contact = m_Brain.GetMain();
		if (!contact)
			return;

		if (time > m_fNextStance_ms)
		{
			m_fNextStance_ms = time + 5000;
			ECharacterStance stance = ECharacterStance.STAND;
			if (m_Brain.SeesFromHeight(contact.GetAimPoint(), 0.4))
				stance = ECharacterStance.PRONE;
			else if (m_Brain.SeesFromHeight(contact.GetAimPoint(), 1.1) || m_Knowledge.IsShotAt(3))
				stance = ECharacterStance.CROUCH;

			m_Body.m_eStance = stance;
		}

		m_sReason = "fires so that the others can move";
		if (m_Gun.GetAmmo() > 0 && !m_Gun.IsSlowEnough(contact) && (contact.m_bVisible || m_Gun.HasAmmoToSpare() || m_Gun.GetMagazines() > 1))
			m_Gun.Shoot(m_Gun.GetSpread(contact));
		else if (m_Gun.SlowFire(contact))
			m_sReason = "slow fire at the place they want to take";
		else
			m_Gun.Watch(contact.GetAimPoint());
	}
}
