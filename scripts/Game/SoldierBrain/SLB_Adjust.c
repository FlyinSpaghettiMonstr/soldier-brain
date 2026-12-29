//! One way to stand: how far from where he stands now, which side he leans to and how high he is
class SLB_Posture : Managed
{
	vector m_vPlace;
	int m_iLean;
	ECharacterStance m_eStance;
	int m_iSeen;		//!< So many points of the way to him he sees and can fire at
	float m_fScore;
	vector m_vWatch;	//!< The furthest of them, there they show up first
}

//! Small corrections. Whoever holds a place asks himself: on which way would they have to come to me, how much of it
//! do I see and can I fire at, and how much of me shows there? A lean, another height or a step of some centimetres is
//! taken when that is clearly better. He knows nothing about doors, stairs or rails, watching those follows from it.
class SLB_Adjust : Managed
{
	protected SLB_Brain m_Brain;

	protected ref array<vector> m_aWay = {};		//!< Points on the way to him, the nearest first
	protected ref array<vector> m_aPlaces = {};
	protected int m_iPlace = -1;					//!< The next place to look at, -1: not looking
	protected ref SLB_Posture m_Now;
	protected ref SLB_Posture m_Best;
	protected ref SLB_Posture m_Held;				//!< What he has chosen

	protected vector m_vThreat;
	protected vector m_vAnchor;						//!< Where his orders have put him
	protected vector m_vTask;
	protected float m_fStood_ms;
	protected float m_fNext_ms;
	protected float m_fBack_ms;						//!< Until then he is back behind the edge
	protected float m_fOut_ms;						//!< Until then he leans out
	protected vector m_vShotAt;						//!< Here they have him, not there again
	protected float m_fShotAt_ms = -100000;

	static int s_iSeen;
	static int s_iLooked;
	static int s_iShifts;
	protected static float s_fFrame_ms;
	protected static float s_fNextLog_ms;

	protected static const int WAY_POINTS = 8;
	protected static const float SETTLE_MS = 500;
	protected static const float AGAIN_MS = 2500;
	protected static const float AGE_MAX_S = 60;
	protected static const float REACH = 1;			//!< Never further from his place [m]
	protected static const float BODY_COST = 0.35;	//!< For every point from which more than his head shows
	protected static const float WAY_COST = 0.8;	//!< [1/m]
	protected static const float BETTER = 1;

	//------------------------------------------------------------------------------------------------
	void SLB_Adjust(notnull SLB_Brain brain)
	{
		m_Brain = brain;
	}

	//------------------------------------------------------------------------------------------------
	//! Some steps beside the place he was sent to still count as there
	bool IsSettled(vector goal)
	{
		return m_Held && vector.Distance(goal, m_vTask) < 0.1 && vector.Distance(goal, m_Brain.GetPosition()) < REACH + 0.4 && vector.DistanceXZ(m_Brain.GetPosition(), m_vAnchor) < REACH + 0.2;
	}

	//------------------------------------------------------------------------------------------------
	protected void Drop()
	{
		m_Held = null;
		m_iPlace = -1;
	}

	protected bool m_bAsked;
	protected bool m_bOnlyLeans;
	protected vector m_vAskedFor;
	protected float m_fAnswer_ms;
	protected ref SLB_Posture m_Answer;
	protected vector m_vAskedFrom;
	protected float m_fNextAsk_ms;
	protected static const float NO_WAY_MS = 250;
	protected static const float NOTHING_MS = 1000;		//!< Looked everywhere and saw nothing of the way

	//------------------------------------------------------------------------------------------------
	//! For those with a routine of their own at an edge: from where would he see most of the way somebody comes?
	//! He asks while he hides, the answer is there some frames later.
	void Ask(vector spot, vector threat, bool onlyLeans)
	{
		float time = SLB_Utils.GetTime();
		if (time < m_fNextAsk_ms && vector.Distance(threat, m_vAskedFor) < 1.5 && vector.Distance(m_vAskedFrom, m_Brain.GetPosition()) < 0.1)
			return;

		if (m_bAsked || m_Brain.GetBody().m_bMove || m_Brain.GetBody().IsShifting() || (m_Answer && SLB_Utils.GetTime() - m_fAnswer_ms < 1500 && vector.Distance(threat, m_vAskedFor) < 1.5))
			return;

		vector me = m_Brain.GetPosition();
		m_vAskedFrom = me;
		SLB_WalkMap walk = SLB_WalkMap.FindReady(me, threat);
		if (!walk || !walk.GetWayTo(me, threat, m_aWay, WAY_POINTS))
		{
			// No map or no way: that is not different in the next frame
			m_vAskedFor = threat;
			m_fNextAsk_ms = time + NO_WAY_MS;
			return;
		}

		Drop();
		m_vThreat = threat;
		m_vAskedFor = threat;
		m_vAnchor = spot;
		m_bOnlyLeans = onlyLeans;
		m_Answer = null;
		FindPlaces(me);
		m_bAsked = true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return null while there is no answer, or no better way to stand
	SLB_Posture TakeAnswer()
	{
		SLB_Posture answer = m_Answer;
		m_Answer = null;
		if (!answer || SLB_Utils.GetTime() - m_fAnswer_ms > 6000 || vector.DistanceXZ(answer.m_vPlace, m_Brain.GetPosition()) > REACH)
			return null;

		return answer;
	}

	array<vector> GetWay() { return m_aWay; }

	//------------------------------------------------------------------------------------------------
	//! They had him here a moment ago
	void OnShotAt()
	{
		m_vShotAt = m_Brain.GetPosition();
		m_fShotAt_ms = SLB_Utils.GetTime();
		m_Answer = null;
	}

	//------------------------------------------------------------------------------------------------
	//! After his decision and before the shot: he keeps what he is doing, only from a slightly better spot
	void Update(float time, bool holds)
	{
		SLB_Body body = m_Brain.GetBody();
		vector me = m_Brain.GetPosition();
		if (body.m_fLean != 0 || body.m_ePose != SLB_EArmPose.NONE)
			m_fEdge_ms = time;

		if (m_bAsked)
		{
			if (body.m_bMove || m_Brain.IsThrowing() || m_Brain.GetKnowledge().m_Grenade || m_iPlace < 0)
			{
				m_bAsked = false;
				Drop();
				return;
			}

			Look(time, m_Brain.GetMain());
			return;
		}

		if (!holds)
			TurnFromWall(time);

		if (!holds || body.m_bMove || m_Brain.IsThrowing() || m_Brain.GetKnowledge().m_Grenade || body.m_ePose != SLB_EArmPose.NONE)
		{
			Drop();
			m_fStood_ms = time;
			m_vAnchor = me;
			return;
		}

		if (time - m_fStood_ms < SETTLE_MS)
		{
			m_vAnchor = me;
			m_vTask = m_Brain.GetPostPosition();
			return;
		}

		// Another order
		if (vector.Distance(m_vTask, m_Brain.GetPostPosition()) > 0.1 || vector.DistanceXZ(me, m_vAnchor) > REACH + 0.3)
		{
			Drop();
			m_vTask = m_Brain.GetPostPosition();
			m_vAnchor = me;
		}

		if (m_Brain.IsReloading())
			return;

		SLB_Contact contact = m_Brain.GetMain();
		if (m_iPlace >= 0)
			Look(time, contact);
		else if (time > m_fNext_ms && !body.IsShifting())
			Begin(time, contact);

		vector unused;
		if (m_Held)
			Hold(time, contact);
		else if (GetWatched(unused))
			LookThere(contact);
		else
			TurnFromWall(time);
	}

	protected float m_fNextWall_ms;
	protected float m_fWallSince_ms;
	protected float m_fEdge_ms = -100000;			//!< The last time he leaned out somewhere
	protected static const float EDGE_MS = 4500;
	protected float m_fNextTurn_ms;
	protected bool m_bWall;
	protected static float s_fOpenings_ms;			//!< One search for openings in a frame is enough
	static int s_iWalls;
	protected static const float WALL = 1.6;		//!< Nearer than that there is nothing to see [m]
	protected static const float WALL_MS = 400;		//!< A glance does not count
	protected static const float WALL_AGAIN_MS = 3500;

	//------------------------------------------------------------------------------------------------
	//! Whatever he does: when he stands with the weapon up and what he wants to look at is behind the wall right in front
	//! of him, he looks after one of the ways in instead. Hiding or lined up, somebody has to see them come.
	protected void TurnFromWall(float time)
	{
		SLB_Body body = m_Brain.GetBody();
		SLB_Gun gun = m_Brain.GetGun();
		SLB_Contact contact = m_Brain.GetMain();

		// Only when his decision has just asked him to look somewhere, not while he fires, leans or reloads
		if (gun.m_fWanted_ms != time || body.m_bMove || !body.m_bAim || body.m_bFire || body.m_fLean != 0 || body.m_ePose != SLB_EArmPose.NONE || (contact && contact.m_bVisible)
			|| m_Brain.IsThrowing() || m_Brain.IsReloading() || m_Brain.IsBlindTask())
		{
			m_bWall = false;
			m_fWallSince_ms = 0;
			return;
		}

		vector me = m_Brain.GetPosition();
		if (time > m_fNextWall_ms)
		{
			m_fNextWall_ms = time + 300 + Math.RandomFloat(0, 100);
			vector eye = me + Vector(0, SLB_Utils.GetEyeHeight(body.GetWantedStance()), 0);
			bool wall = SLB_Utils.GetClearDistance(eye, vector.Direction(eye, gun.m_vWanted).Normalized(), 3, m_Brain.GetEntity()) < WALL;
			if (!wall)
			{
				m_bWall = false;
				m_fWallSince_ms = 0;
			}
			else if (m_fWallSince_ms == 0)
				m_fWallSince_ms = time;
			else if (time - m_fWallSince_ms > WALL_MS && !IsWallHisCover())
				m_bWall = true;
		}

		if (!m_bWall)
			return;

		if (time > m_fNextTurn_ms && s_fOpenings_ms != time)
		{
			s_fOpenings_ms = time;
			m_fNextTurn_ms = time + WALL_AGAIN_MS + Math.RandomFloat(0, 1000);
			s_iWalls++;
			vector enemy;
			if (contact && contact.GetAge() < AGE_MAX_S)
				enemy = contact.m_vPosition;

			SLB_WayIn opening = ChooseOpening(me, enemy);
			if (opening)
				m_vWatched = opening.m_vPlace;
			else
				m_vWatched = m_Brain.FindOpenView(gun.m_vWanted);

			m_vLookedFrom = me;
			if (SLB_Perf.s_bLog)
				m_Brain.Log(string.Format("TURNS FROM THE WALL at %1, looks at %2, way in %3: %4", gun.m_vWanted, m_vWatched, opening != null, m_Brain.GetReport()));
		}

		// Until the next choice, or a friend takes it from him
		m_fWatched_ms = time;
		LookThere(contact);
	}

	//------------------------------------------------------------------------------------------------
	//! Behind a wall or a sill outside, or below his window, he is up and firing over it again in a moment
	protected bool IsWallHisCover()
	{
		// Between two looks around an edge: he comes out there again, turning away would only cost him time
		if (SLB_Utils.GetTime() - m_fEdge_ms < EDGE_MS)
			return true;

		if (m_Brain.GetTask() != SLB_ETaskType.NONE)
			return false;

		if (!SLB_Utils.IsIndoors(m_Brain.GetPosition()))
			return true;

		return m_Brain.GetReport().StartsWith("WINDOW") || m_Brain.GetReport().StartsWith("ROOF");
	}

	//------------------------------------------------------------------------------------------------
	//! His place is fine as it is, only the eyes go where somebody could come from
	protected void LookThere(SLB_Contact contact)
	{
		vector place;
		if ((contact && contact.m_bVisible) || m_Brain.GetBody().m_bFire || m_Brain.GetGun().IsShooting() || !GetWatched(place))
			return;

		m_Brain.GetGun().WatchInstead(place);
	}

	//------------------------------------------------------------------------------------------------
	//! Out and back as long as they are near, out for good while he sees somebody
	protected void Hold(float time, SLB_Contact contact)
	{
		SLB_Body body = m_Brain.GetBody();
		if (body.IsShifting())
			body.m_eStance = m_Held.m_eStance;

		bool visible = contact && contact.m_bVisible;
		if (m_Held.m_iLean != 0)
		{
			bool hot = m_Brain.GetKnowledge().IsShotAt(0.4);
			if (time > m_fBack_ms && ((hot && time > m_fOut_ms - 1200) || (time > m_fOut_ms && !visible)))
			{
				m_fBack_ms = time + Math.RandomFloat(500, 1300);
				m_fOut_ms = m_fBack_ms + Math.RandomFloat(1800, 3600);
				if (hot)
				{
					m_vShotAt = m_Brain.GetPosition();
					m_fShotAt_ms = time;
					m_fNext_ms = Math.Min(m_fNext_ms, time + 300);
				}
			}
		}

		body.m_eStance = m_Held.m_eStance;
		body.m_fLean = 0;
		if (time > m_fBack_ms)
			body.m_fLean = m_Held.m_iLean;

		if (visible || body.m_bFire || m_Brain.GetGun().IsShooting())
			return;

		// Where they show up first
		if (body.m_fLean == 0 || !contact || contact.GetSeenAge() > 10 || !m_Brain.GetGun().PreFireAt(contact, m_Held.m_vWatch))
			m_Brain.GetGun().WatchInstead(m_Held.m_vWatch);
	}

	protected ref array<ref SLB_WayIn> m_aOpenings = {};
	protected vector m_vWatched;			//!< The opening he looks after
	protected float m_fWatched_ms = -100000;
	protected vector m_vLast;				//!< The one before, when nothing is known he looks at them in turns
	static int s_iOpenings;

	//------------------------------------------------------------------------------------------------
	//! Is this one looked after by him? Whoever points his weapon there does so, whatever the reason.
	bool Watches(vector place)
	{
		if (SLB_Utils.GetTime() - m_fWatched_ms < 6000 && vector.Distance(m_vWatched, place) < 1.8)
			return true;

		SLB_Body body = m_Brain.GetBody();
		if (!body.m_bAim || body.m_bMove)
			return false;

		vector eye = m_Brain.GetPosition() + Vector(0, SLB_Utils.GetEyeHeight(body.GetWantedStance()), 0);
		return vector.Dot(vector.Direction(eye, body.m_vAim).Normalized(), vector.Direction(eye, place).Normalized()) > AIMS_AT && SLB_Utils.IsLineClear(eye, vector.Lerp(eye, place, 0.95), m_Brain.GetEntity());
	}

	protected static const float AIMS_AT = 0.98;	//!< Cosine of 11 degrees

	//------------------------------------------------------------------------------------------------
	//! \return false when he has nothing better to look at than what his orders say
	bool GetWatched(out vector place)
	{
		place = m_vWatched;
		return m_vWatched != vector.Zero && SLB_Utils.GetTime() - m_fWatched_ms < 6000 && vector.Distance(m_vLookedFrom, m_Brain.GetPosition()) < 1.2;
	}

	protected vector m_vLookedFrom;
	protected SLB_WalkMap m_OpeningsMap;
	protected float m_fOpenings_ms;
	protected vector m_vOpeningsEye;
	protected vector m_vOpeningsEnemy;
	protected static const float OPENINGS_KEEP_MS = 6000;

	//------------------------------------------------------------------------------------------------
	//! From where could somebody come at him, how likely is it, and does a friend beside him look there already?
	protected SLB_WayIn ChooseOpening(vector me, vector enemy)
	{
		SLB_WalkMap walk;
		if (enemy != vector.Zero)
			walk = SLB_WalkMap.FindReady(me, enemy);

		if (!walk)
		{
			enemy = vector.Zero;
			walk = SLB_WalkMap.FindReady(me, me);
		}

		if (!walk)
			return null;

		vector eye = me + Vector(0, SLB_Utils.GetEyeHeight(m_Brain.GetBody().GetWantedStance()), 0);
		float time = SLB_Utils.GetTime();

		// From the same place they are the same, only which one counts most changes with his mates
		if (walk != m_OpeningsMap || time > m_fOpenings_ms || vector.Distance(eye, m_vOpeningsEye) > 0.05 || vector.Distance(enemy, m_vOpeningsEnemy) > 0.5)
		{
			m_OpeningsMap = walk;
			m_fOpenings_ms = time + OPENINGS_KEEP_MS;
			m_vOpeningsEye = eye;
			m_vOpeningsEnemy = enemy;
			walk.FindOpenings(me, eye, m_Brain.GetEntity(), enemy, m_aOpenings);
		}

		SLB_WayIn best;
		foreach (SLB_WayIn opening : m_aOpenings)
		{
			// Nearer ones leave him less time
			opening.m_fScore = 1.5 - 0.08 * opening.m_fWay;
			if (opening.m_fEnemyWay >= 0)
				opening.m_fScore += 6 / (1 + 0.25 * opening.m_fEnemyWay);

			foreach (SLB_Brain mate : m_Brain.GetSquad().GetSoldiers())
			{
				if (mate && mate != m_Brain && mate.IsFit() && !mate.GetBody().m_bMove && vector.Distance(mate.GetPosition(), me) < 8 && mate.GetAdjust().Watches(opening.m_vPlace))
					opening.m_fScore -= 2;
			}

			// A friend stands between him and it
			if (m_Brain.GetGun().IsFriendNear(eye, vector.Direction(eye, opening.m_vPlace).Normalized()))
				opening.m_fScore -= 1.5;

			if (enemy == vector.Zero && vector.Distance(opening.m_vPlace, m_vWatched) < 1.8)
				opening.m_fScore -= 1.5;
			else if (enemy != vector.Zero && vector.Distance(opening.m_vPlace, m_vWatched) < 1.8)
				opening.m_fScore += 0.7;

			if (!best || opening.m_fScore > best.m_fScore)
				best = opening;
		}

		return best;
	}

	//------------------------------------------------------------------------------------------------
	protected void Begin(float time, SLB_Contact contact)
	{
		m_fNext_ms = time + AGAIN_MS + Math.RandomFloat(0, 700);
		vector threat;
		bool sees = contact && contact.m_bVisible;
		if (contact && contact.GetAge() < AGE_MAX_S)
			threat = contact.m_vPosition;
		else if (m_Brain.GetTask() == SLB_ETaskType.HOLD)
			threat = m_Brain.GetTaskWatch();

		vector me = m_Brain.GetPosition();
		m_aWay.Clear();
		if (!sees)
		{
			int measure = SLB_Perf.Start();
			vector enemy;
			if (contact && contact.GetAge() < AGE_MAX_S)
				enemy = contact.m_vPosition;

			SLB_WayIn opening = ChooseOpening(me, enemy);
			SLB_Perf.Stop("  openings", measure);
			if (opening)
			{
				s_iOpenings++;
				if (vector.Distance(opening.m_vPlace, m_vWatched) > 1.8 && SLB_Perf.s_bLog)
					m_Brain.Log(string.Format("WATCHES the opening %1, one of %2, enemy %3 m behind it, from %4: %5", opening.m_vPlace, m_aOpenings.Count(), opening.m_fEnemyWay, me, m_Brain.GetReport()));

				m_vWatched = opening.m_vPlace;
				m_fWatched_ms = time;
				m_vLookedFrom = me;

				// Nobody known: a look at one after the other is enough, he need not move for it
				if (enemy == vector.Zero && m_Brain.GetTask() != SLB_ETaskType.HOLD)
				{
					m_fNext_ms = time + Math.RandomFloat(4000, 5500);
					Drop();
					return;
				}

				threat = opening.m_vBeyond;
			}
		}

		if (threat == vector.Zero)
		{
			Drop();
			return;
		}

		if (sees)
		{
			// He has him already: only something in front of the barrel is a reason to move
			vector eye = GetHead(me, m_Brain.GetBody().GetWantedStance(), SLB_Utils.DirectionXZ(me, threat), m_Brain.GetBody().m_fLean);
			if (IsBarrelFree(eye, contact.GetAimPoint()))
				return;

			m_aWay.Insert(contact.GetAimPoint());
		}
		else
		{
			// The same place, the same way in, nobody has shot at him: what he found out a moment ago still holds
			if (time - m_fDone_ms < DONE_MS && m_fShotAt_ms < m_fDone_ms && vector.Distance(threat, m_vDoneThreat) < 1 && vector.Distance(me, m_vDoneFrom) < 0.12)
				return;

			SLB_WalkMap walk = SLB_WalkMap.FindReady(me, threat);
			if (!walk || !walk.GetWayTo(me, threat, m_aWay, WAY_POINTS))
				return;
		}

		m_vThreat = threat;
		m_bOnlyLeans = false;
		FindPlaces(me);
	}

	protected static const float DONE_MS = 10000;
	protected float m_fDone_ms = -100000;		//!< He has looked at all places around him
	protected vector m_vDoneFrom;
	protected vector m_vDoneThreat;

	//------------------------------------------------------------------------------------------------
	protected void FindPlaces(vector me)
	{
		vector ahead = SLB_Utils.DirectionXZ(me, GetMiddle());
		vector right = SLB_Utils.RightOf(ahead);
		m_aPlaces.Clear();
		m_aPlaces.Insert(me);
		array<float> steps = {0.1, 0.2, 0.35, 0.55};
		foreach (float step : steps)
		{
			m_aPlaces.Insert(me + right * step);
			m_aPlaces.Insert(me - right * step);
			if (step > 0.15 && step < 0.5)
			{
				m_aPlaces.Insert(me + ahead * step);
				m_aPlaces.Insert(me - ahead * step);
			}
		}

		m_Now = null;
		m_Best = null;
		m_iPlace = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected vector GetMiddle()
	{
		return m_aWay[(m_aWay.Count() - 1) / 2];
	}

	//------------------------------------------------------------------------------------------------
	//! One place in a frame, and only one man in it
	protected void Look(float time, SLB_Contact contact)
	{
		if (time == s_fFrame_ms)
			return;

		s_fFrame_ms = time;
		int measure = SLB_Perf.Start();
		vector place = m_aPlaces[m_iPlace];
		if (m_iPlace == 0 || (CanWin(GetMost() - WAY_COST * vector.DistanceXZ(place, m_aPlaces[0])) && IsFree(place)))
		{
			for (int lean = -1; lean <= 1; lean++)
			{
				if (lean == 0 && m_bOnlyLeans)
					continue;

				LookFrom(place, lean, ECharacterStance.CROUCH);
				if (!m_Brain.GetBody().m_bLow)
					LookFrom(place, lean, ECharacterStance.STAND);
			}
		}

		// The way he is now is what the others have to beat
		if (m_iPlace == 0 && !m_bAsked)
			LookNow();

		// Nothing can be clearly better than this: the other places need no look
		if (m_Now && !CanWin(GetMost()))
			m_iPlace = m_aPlaces.Count();

		m_iPlace++;
		if (m_iPlace >= m_aPlaces.Count())
		{
			m_iPlace = -1;
			Choose(time);
		}

		SLB_Perf.Stop("  adjust", measure);
	}

	//------------------------------------------------------------------------------------------------
	protected void LookNow()
	{
		int lean;
		ECharacterStance stance = m_Brain.GetBody().GetWantedStance();
		if (m_Held)
		{
			lean = m_Held.m_iLean;
			stance = m_Held.m_eStance;
		}

		SLB_Posture best = m_Best;
		m_Best = null;
		LookFrom(m_aPlaces[0], lean, stance);
		m_Now = m_Best;
		m_Best = best;
	}

	//------------------------------------------------------------------------------------------------
	//! The score when he sees all of the way and nothing of him shows
	protected float GetMost()
	{
		return m_aWay.Count() * GetWorth();
	}

	//------------------------------------------------------------------------------------------------
	//! Of one point which he sees
	protected float GetWorth()
	{
		if (m_aWay.Count() == 1)
			return 3;

		return 1;
	}

	//------------------------------------------------------------------------------------------------
	//! Would a way to stand with this score be taken? If not, it need not be looked at any further.
	protected bool CanWin(float score)
	{
		if (m_Best && score <= m_Best.m_fScore)
			return false;

		return !m_Now || m_bAsked || score >= m_Now.m_fScore + BETTER;
	}

	//------------------------------------------------------------------------------------------------
	protected void LookFrom(vector place, int lean, ECharacterStance stance)
	{
		float cost = WAY_COST * vector.DistanceXZ(place, m_aPlaces[0]);
		if (lean != 0)
			cost += 0.15;

		// Where they just shot at him he does not show up again
		if (lean != 0 && SLB_Utils.GetTime() - m_fShotAt_ms < 8000 && vector.DistanceXZ(place, m_vShotAt) < 0.2)
			cost += 1;

		float worth = GetWorth();
		if (!CanWin(GetMost() - cost))
			return;

		IEntity self = m_Brain.GetEntity();
		vector ahead = SLB_Utils.DirectionXZ(place, GetMiddle());
		vector eye = GetHead(place, stance, ahead, lean);

		// Not with the head through the wall
		if (lean != 0 && !SLB_Utils.IsLineClear(place + Vector(0, SLB_Utils.GetEyeHeight(stance), 0), eye, self))
			return;

		SLB_Posture posture = new SLB_Posture();
		posture.m_vPlace = place;
		posture.m_iLean = lean;
		posture.m_eStance = stance;
		vector chest = place + Vector(0, SLB_Utils.GetEyeHeight(stance) - 0.4, 0);
		int shows;
		foreach (int i, vector point : m_aWay)
		{
			// Even with all that is left he would not get there
			if (!CanWin(worth * (posture.m_iSeen + m_aWay.Count() - i) - BODY_COST * shows - cost))
				return;

			if (!SLB_Utils.IsLineClear(eye, point, self))
				continue;

			if (SLB_Utils.IsLineClear(point, chest, self))
				shows++;

			if (!IsBarrelFree(eye, point))
				continue;

			posture.m_iSeen++;
			posture.m_vWatch = point;
		}

		posture.m_fScore = worth * posture.m_iSeen - BODY_COST * shows - cost;
		if (!m_Best || posture.m_fScore > m_Best.m_fScore)
			m_Best = posture;
	}

	//------------------------------------------------------------------------------------------------
	protected static vector GetHead(vector place, ECharacterStance stance, vector ahead, float lean)
	{
		vector eye = place + Vector(0, SLB_Utils.GetEyeHeight(stance), 0);
		if (lean == 0)
			return eye;

		return eye + SLB_Utils.RightOf(ahead) * (lean * SLB_Cover.LEAN_REACH) - "0 0.08 0";
	}

	//------------------------------------------------------------------------------------------------
	//! The eye looks between the bars of a rail, the barrel is thicker and lower
	protected bool IsBarrelFree(vector eye, vector target)
	{
		vector direction = vector.Direction(eye, target);
		float distance = direction.Length();
		if (distance < 0.5)
			return true;

		direction.Normalize();
		vector muzzle = eye - "0 0.13 0";
		TraceSphere trace = new TraceSphere();
		trace.Radius = 0.05;
		trace.Start = muzzle + direction * 0.2;
		trace.End = muzzle + direction * Math.Min(1.3, distance);
		trace.TargetLayers = EPhysicsLayerDefs.FireGeometry;
		trace.Flags = TraceFlags.ENTS | TraceFlags.WORLD;
		trace.Exclude = m_Brain.GetEntity();
		return SLB_Utils.Trace(trace) >= 1 || SLB_Utils.IsGlass(trace);
	}

	//------------------------------------------------------------------------------------------------
	//! Room for him, the same floor, no friend, no doorway, and nobody else gets to see him there
	protected bool IsFree(vector place)
	{
		vector me = m_aPlaces[0];
		IEntity self = m_Brain.GetEntity();
		if (vector.DistanceXZ(place, m_vAnchor) > REACH)
			return false;

		vector beyond = SLB_Utils.DirectionXZ(me, place) * 0.25;
		if (!SLB_Utils.IsLineClear(me + "0 0.4 0", place + beyond + "0 0.4 0", self) || !SLB_Utils.IsLineClear(me + "0 1.2 0", place + beyond + "0 1.2 0", self))
			return false;

		if (Math.AbsFloat(SLB_Utils.FindSurfaceBelow(place + "0 0.6 0", me[1] - 1) - me[1]) > 0.22 || Math.AbsFloat(SLB_Utils.FindSurfaceBelow(place + beyond + "0 0.6 0", me[1] - 1) - me[1]) > 0.42)
			return false;

		SLB_Squad squad = m_Brain.GetSquad();
		if (!squad || squad.IsMateWithin(m_Brain, place, 0.6) || (vector.DistanceXZ(me, place) > 0.3 && m_Brain.IsInDoorway(place) && !m_Brain.IsInDoorway(me)))
			return false;

		// Another enemy than the one he waits for
		int looked;
		foreach (SLB_Contact other : squad.GetContacts())
		{
			if (other.GetAge() > 20 || vector.Distance(other.m_vPosition, m_vThreat) < 2 || looked > 2)
				continue;

			looked++;
			if (SLB_Utils.IsLineClear(other.m_vPosition + "0 1.5 0", place + "0 1.1 0", self) && !SLB_Utils.IsLineClear(other.m_vPosition + "0 1.5 0", me + "0 1.1 0", self))
				return false;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void Choose(float time)
	{
		if (m_bAsked)
		{
			m_bAsked = false;
			if (m_Best && m_Best.m_iSeen > 0)
			{
				m_Answer = m_Best;
				m_fAnswer_ms = time;
			}
			else
				m_fNextAsk_ms = time + NOTHING_MS;

			return;
		}

		m_fDone_ms = time;
		m_vDoneFrom = m_Brain.GetPosition();
		m_vDoneThreat = m_vThreat;
		if (!m_Best || m_Best.m_iSeen == 0)
			return;

		s_iLooked++;
		if (m_Now && m_Now.m_iSeen > 0)
			s_iSeen++;

		if (m_Now && m_Best.m_fScore < m_Now.m_fScore + BETTER)
		{
			if (m_Held && m_Now.m_iSeen > 0)
				m_Held.m_vWatch = m_Now.m_vWatch;

			return;
		}

		float shift = vector.DistanceXZ(m_Best.m_vPlace, m_Brain.GetPosition());
		int before;
		if (m_Now)
			before = m_Now.m_iSeen;

		m_Held = m_Best;
		m_fOut_ms = time + Math.RandomFloat(2000, 3600);
		m_fBack_ms = 0;
		s_iShifts++;
		if (shift > 0.04)
			m_Brain.GetBody().Shift(m_Best.m_vPlace);

		m_Brain.Log(string.Format("ADJUSTS: sees %1 of %2 points of the way to him instead of %3, step %4 m, lean %5, stance %6, at %7: %8", m_Best.m_iSeen, m_aWay.Count(), before, shift, m_Best.m_iLean, m_Best.m_eStance, m_Brain.GetPosition(), m_Brain.GetReport()));
		if (time > s_fNextLog_ms)
		{
			s_fNextLog_ms = time + 15000;
			SLB_Debug.Say(string.Format("[SLB ADJUST] %1 looks, %2 of them saw the way at once, %3 adjustments", s_iLooked, s_iSeen, s_iShifts));
		}
	}
}
